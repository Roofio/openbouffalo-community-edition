#define _GNU_SOURCE
#include "ox64_pin.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#ifndef OX64_SYSFS_ROOT
#define OX64_SYSFS_ROOT ""
#endif
#define OX64_IIO_DIR OX64_SYSFS_ROOT "/sys/bus/iio/devices"

#define GPIO_COUNT 46
#define GLB_BASE 0x20000000UL
#define GLB_MAP_SIZE 0x1000UL
#define GPIO_CFG0 0x8C4
#define PARM_CFG0 0x510
#define UART_SWAP_SHIFT 2
#define UART_CFG1 0x154
#define UART_CFG2 0x158

#define CFG_IE    (1U << 0)
#define CFG_SMT   (1U << 1)
#define CFG_PU    (1U << 4)
#define CFG_PD    (1U << 5)
#define CFG_OE    (1U << 6)
#define CFG_FUNC  (0x1fU << 8)
#define CFG_MODE  (3U << 30)

#define FUNC_SPI0    1
#define FUNC_I2S     3
#define FUNC_PDM     4
#define FUNC_I2C0    5
#define FUNC_I2C1    6
#define FUNC_UART    7
#define FUNC_EMAC    8
#define FUNC_ANALOG  10
#define FUNC_GPIO    11
#define FUNC_PWM0    16
#define FUNC_PWM1    17
#define FUNC_SPI1    18
#define FUNC_I2C2    19
#define FUNC_I2C3    20
#define FUNC_JTAG_LP 25
#define FUNC_JTAG_M0 26
#define FUNC_JTAG_D0 27

#include "table.inc"

static int chip_fd = -1;
static int mem_fd = -1;
static volatile uint32_t *glb;
static int line_fd[GPIO_COUNT];

/* Interrupts (item I) */
struct irq_slot {
	int fd;
	int mode;
	void (*callback)(int gpio, int edge, void *arg);
	void *arg;
};
static struct irq_slot irq[GPIO_COUNT];
static pthread_mutex_t irq_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t irq_thread;
static int irq_thread_running;
static int irq_wake[2] = { -1, -1 };
static pthread_cond_t irq_done = PTHREAD_COND_INITIALIZER;
/* Set while the watcher thread may still be inside poll() or read() on a
 * line fd it copied earlier. */
static int irq_watching;
static unsigned irq_cycle;
static unsigned irq_completed;
static unsigned irq_close_gen;
static unsigned irq_snap_close_gen;

#ifndef CONSOLE_PINS_DT
#define CONSOLE_PINS_DT "/proc/device-tree/soc/pinctrl@0x200008C4/console-pins/pins"
#endif

/*
 * The device tree lists the console pins as NUL-terminated strings, e.g.
 * "GPIO16\0GPIO17\0". Fall back to the default console if it is unavailable.
 */
static uint64_t console_pins(void)
{
	const uint64_t defaults = (1ULL << 16) | (1ULL << 17);
	char buf[256];
	uint64_t mask = 0;
	ssize_t n;
	int fd, i = 0;

	fd = open(CONSOLE_PINS_DT, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return defaults;
	do {
		n = read(fd, buf, sizeof(buf));
	} while (n < 0 && errno == EINTR);
	close(fd);
	if (n <= 0 || n == sizeof(buf))
		return defaults;

	while (i < n) {
		int gpio = 0, digits = 0;

		if (n - i < 5 || memcmp(buf + i, "GPIO", 4))
			return defaults;
		i += 4;
		while (i < n && buf[i] >= '0' && buf[i] <= '9') {
			gpio = gpio * 10 + (buf[i++] - '0');
			if (++digits > 2 || gpio >= GPIO_COUNT)
				return defaults;
		}
		if (!digits || i >= n || buf[i] != '\0')
			return defaults;
		mask |= 1ULL << gpio;
		i++;
	}
	return mask ? mask : defaults;
}

/*
 * Never touched: SD card (0-5), unbonded (9-10), the console pins from the
 * device tree, card detect (19), SPI NOR (34-39). GPIO14/15 (header pins 1/2)
 * are only used for flashing at boot and can be selected afterwards.
 */
static int reserved(int gpio)
{
	if (gpio <= 5 || gpio == 9 || gpio == 10 || gpio == 19 ||
	    (gpio >= 34 && gpio <= 39))
		return 1;
	return (console_pins() >> gpio) & 1;
}

static int has_adc(int gpio)
{
	return gpio == 6 || gpio == 11 || gpio == 12 || gpio == 13 ||
	       gpio == 18 || gpio == 40;
}

static int find_chip(void)
{
	char path[32];
	int i;

	for (i = 0; i < 16; i++) {
		struct gpiochip_info info;
		int fd;

		snprintf(path, sizeof(path), "/dev/gpiochip%d", i);
		fd = open(path, O_RDWR | O_CLOEXEC);
		if (fd < 0)
			continue;
		memset(&info, 0, sizeof(info));
		if (ioctl(fd, GPIO_GET_CHIPINFO_IOCTL, &info) == 0 &&
		    info.lines == GPIO_COUNT)
			return fd;
		close(fd);
	}
	errno = ENODEV;
	return -1;
}

int ox64PinBegin(void)
{
	void *map;
	int i;

	if (glb)
		return 0;

	for (i = 0; i < GPIO_COUNT; i++) {
		line_fd[i] = -1;
		irq[i].fd = -1;
	}

	chip_fd = find_chip();
	if (chip_fd < 0)
		return -1;

	mem_fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
	if (mem_fd < 0)
		goto fail;

	map = mmap(NULL, GLB_MAP_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED,
		   mem_fd, GLB_BASE);
	if (map == MAP_FAILED)
		goto fail;
	glb = map;
	return 0;

fail:
	if (mem_fd >= 0)
		close(mem_fd);
	close(chip_fd);
	mem_fd = chip_fd = -1;
	return -1;
}

static void release_line(int gpio)
{
	if (line_fd[gpio] >= 0) {
		close(line_fd[gpio]);
		line_fd[gpio] = -1;
	}
}

void ox64PinEnd(void)
{
	int i;

	if (!glb)
		return;
	for (i = 0; i < GPIO_COUNT; i++) {
		detachInterrupt(i);
		release_line(i);
	}
	munmap((void *)glb, GLB_MAP_SIZE);
	close(mem_fd);
	close(chip_fd);
	glb = NULL;
	mem_fd = chip_fd = -1;
}

#define PIN_CFG(gpio) glb[GPIO_CFG0 / 4 + (gpio)]

static unsigned pin_func(int gpio)
{
	return (PIN_CFG(gpio) & CFG_FUNC) >> 8;
}

/*
 * Each GPIO maps to UART signal slot gpio % 12, unless its 12-pin group bit in
 * GLB_PARM_CFG0[5:2] (uart_swap_set) is set, which rotates that group by 6.
 */
static unsigned uart_slot(int gpio)
{
	unsigned slot = (unsigned)(gpio % 12);
	unsigned swap = (glb[PARM_CFG0 / 4] >> UART_SWAP_SHIFT) & 0xfU;

	if (swap & (1U << (gpio / 12)))
		slot = (slot + 6) % 12;
	return slot;
}

static unsigned uart_reg_for_slot(unsigned slot)
{
	return (slot < 8 ? UART_CFG1 : UART_CFG2) / 4;
}

static unsigned uart_shift_for_slot(unsigned slot)
{
	return (slot % 8) * 4;
}

static int uart_sig_of(int gpio)
{
	unsigned slot = uart_slot(gpio);

	return (int)((glb[uart_reg_for_slot(slot)] >> uart_shift_for_slot(slot)) & 0xf);
}

int ox64PinFunction(int gpio, int *uart_sig)
{
	int func;

	if (gpio < 0 || gpio >= GPIO_COUNT) {
		errno = EINVAL;
		return -1;
	}
	if (ox64PinBegin() < 0)
		return -1;
	func = (int)pin_func(gpio);
	if (uart_sig)
		*uart_sig = func == FUNC_UART ? uart_sig_of(gpio) : -1;
	return func;
}

/*
 * The request is also the kernel's ownership check: it fails with EBUSY if a
 * driver or another program holds the pin.
 */
static int request_line(int gpio, uint64_t flags)
{
	struct gpio_v2_line_request req;

	memset(&req, 0, sizeof(req));
	req.offsets[0] = (uint32_t)gpio;
	req.num_lines = 1;
	snprintf(req.consumer, sizeof(req.consumer), "ox64-pin");
	req.config.flags = flags;
	if (ioctl(chip_fd, GPIO_V2_GET_LINE_IOCTL, &req) < 0)
		return -1;
	return req.fd;
}

static int mode_function(int mode, unsigned *func, int *sig)
{
	*sig = -1;
	switch (mode) {
	case PIN_SPI0: *func = FUNC_SPI0; return 0;
	case PIN_I2S: *func = FUNC_I2S; return 0;
	case PIN_PDM: *func = FUNC_PDM; return 0;
	case PIN_EMAC: *func = FUNC_EMAC; return 0;
	case PIN_ANALOG: *func = FUNC_ANALOG; return 0;
	case PIN_PWM0: *func = FUNC_PWM0; return 0;
	case PIN_PWM1: *func = FUNC_PWM1; return 0;
	case PIN_SPI1: *func = FUNC_SPI1; return 0;
	case PIN_I2C0: *func = FUNC_I2C0; return 0;
	case PIN_I2C1: *func = FUNC_I2C1; return 0;
	case PIN_I2C2: *func = FUNC_I2C2; return 0;
	case PIN_I2C3: *func = FUNC_I2C3; return 0;
	case PIN_JTAG_LP: *func = FUNC_JTAG_LP; return 0;
	case PIN_JTAG_M0: *func = FUNC_JTAG_M0; return 0;
	case PIN_JTAG_D0: *func = FUNC_JTAG_D0; return 0;
	case PIN_UART0_RTS: case PIN_UART0_CTS:
	case PIN_UART0_TX: case PIN_UART0_RX:
	case PIN_UART1_RTS: case PIN_UART1_CTS:
	case PIN_UART1_TX: case PIN_UART1_RX:
	case PIN_UART2_RTS: case PIN_UART2_CTS:
	case PIN_UART2_TX: case PIN_UART2_RX:
		*func = FUNC_UART;
		*sig = mode - PIN_UART0_RTS;
		return 0;
	case PIN_DAC:
		*func = FUNC_ANALOG;
		return 0;
	case PIN_SDH: case PIN_FLASH:
	case PIN_CAM: case PIN_MM_UART:
		errno = ENODEV;
		return -1;
	default:
		errno = EINVAL;
		return -1;
	}
}

static int is_i2c(unsigned func)
{
	return func == FUNC_I2C0 || func == FUNC_I2C1 ||
	       func == FUNC_I2C2 || func == FUNC_I2C3;
}

static int is_jtag(unsigned func)
{
	return func >= FUNC_JTAG_LP && func <= FUNC_JTAG_D0;
}

/*
 * UART slots 2 and 3: GPIO14/15 (header pins 1/2) share uart_sig slots with
 * GPIO26/27. Older M0 firmware, or a build that keeps the M0 log, leaves
 * GPIO14/15 routed to UART0. Take GPIO14 or GPIO15 off function 7 when it
 * is the only thing in the way.
 */
static int flash_uart_partner(int gpio)
{
	unsigned slot = uart_slot(gpio);

	if (gpio == 14 || gpio == 15)
		return -1;
	if (pin_func(14) == FUNC_UART && uart_slot(14) == slot)
		return 14;
	if (pin_func(15) == FUNC_UART && uart_slot(15) == slot)
		return 15;
	return -1;
}

/* Would selecting this collide with what another pin is already doing? */
static int conflicts(int gpio, unsigned func, int sig, int ignore)
{
	int other;

	for (other = 0; other < GPIO_COUNT; other++) {
		unsigned other_func = pin_func(other);
		int other_sig;

		if (other == gpio || other == ignore)
			continue;
		/* Even GPIO is SCL, odd is SDA */
		if (is_i2c(func) && other_func == func && other % 2 == gpio % 2)
			return 1;
		/* GPIO % 4 == 2 is MISO, the only SPI input */
		if ((func == FUNC_SPI0 || func == FUNC_SPI1) &&
		    other_func == func && gpio % 4 == 2 && other % 4 == 2)
			return 1;
		/* PDM data inputs: GPIO % 3 == 0 is PDM_0, == 1 is PDM_1 */
		if (func == FUNC_PDM && other_func == FUNC_PDM &&
		    gpio % 3 != 2 && other % 3 == gpio % 3)
			return 1;
		/* Shared uart_sig slot, or the same signal on two pins */
		if (func == FUNC_UART && other_func == FUNC_UART) {
			other_sig = uart_sig_of(other);
			if (uart_slot(other) == uart_slot(gpio) || other_sig == sig)
				return 1;
		}
	}
	return 0;
}

static void warn_flash_pins(int gpio, int driving)
{
	if ((gpio == 14 || gpio == 15) && driving)
		fprintf(stderr,
			"ox64-pin: warning: GPIO%d is header pin %d, used for flashing; "
			"a serial adapter on header pins 1/2 may be driving the same wire\n",
			gpio, gpio == 14 ? 1 : 2);
}

/* Does this peripheral mode drive the pin? */
static int peripheral_drives(unsigned func, int gpio, int sig)
{
	if (func == FUNC_ANALOG)
		return 0;
	if (func == FUNC_EMAC)
		/* RMII outputs: TXD0, TXD1, TX_EN, MDC. REF_CLK comes from the PHY. */
		return gpio == 25 || gpio == 26 || gpio == 30 || gpio == 32;
	if (func == FUNC_UART)
		return sig % 4 == 0 || sig % 4 == 2;	/* RTS, TX */
	if (func == FUNC_SPI0 || func == FUNC_SPI1)
		return gpio % 4 != 2;			/* not MISO */
	if (func == FUNC_I2S)
		return gpio % 4 != 2;			/* not DI */
	if (func == FUNC_PDM)
		return gpio % 3 == 2;			/* PDM clock */
	if (is_jtag(func))
		return gpio % 4 == 3;			/* TDO */
	return 1;	/* I2C, PWM, PDM: may drive */
}

/*
 * GPIO11 (header pin 29) is both GPDAC channel A and an ADC input.
 * Turn the DAC off before using the pin for anything else.
 */
static int dac_powerdown(int gpio)
{
	DIR *dir;
	struct dirent *ent;
	int ret = 0, saved = 0;

	if (gpio != 11)
		return 0;
	dir = opendir(OX64_IIO_DIR);
	if (!dir)
		return errno == ENOENT ? 0 : -1;

	while ((ent = readdir(dir)) != NULL) {
		char path[320], name[64];
		FILE *f;

		if (strncmp(ent->d_name, "iio:device", 10))
			continue;
		snprintf(path, sizeof(path), OX64_IIO_DIR "/%.32s/name",
			 ent->d_name);
		f = fopen(path, "r");
		if (!f)
			continue;
		if (!fgets(name, sizeof(name), f))
			name[0] = 0;
		fclose(f);
		name[strcspn(name, "\n")] = 0;
		if (strcmp(name, "bl808-gpdac"))
			continue;

		snprintf(path, sizeof(path),
			 OX64_IIO_DIR "/%.32s/out_voltage0_powerdown",
			 ent->d_name);
		f = fopen(path, "w");
		if (!f) {
			ret = -1;
			saved = errno;
			break;
		}
		if (fputs("1\n", f) < 0) {
			ret = -1;
			saved = errno;
		}
		if (fclose(f) < 0 && !ret) {
			ret = -1;
			saved = errno;
		}
		break;
	}
	closedir(dir);
	if (ret)
		errno = saved;
	return ret;
}

int pinMode(int gpio, int mode)
{
	uint32_t cfg, flags = 0;
	unsigned func;
	int sig, fd, partner = -1;

	if (gpio < 0 || gpio >= GPIO_COUNT || supported[gpio] == 0) {
		errno = EINVAL;
		return -1;
	}
	if (reserved(gpio)) {
		errno = EPERM;
		return -1;
	}
	if (ox64PinBegin() < 0)
		return -1;

	if (mode >= INPUT && mode <= INPUT_PULLDOWN) {
		uint64_t f = GPIO_V2_LINE_FLAG_INPUT;

		if (mode == OUTPUT)
			f = GPIO_V2_LINE_FLAG_OUTPUT;
		else if (mode == INPUT_PULLUP)
			f |= GPIO_V2_LINE_FLAG_BIAS_PULL_UP;
		else if (mode == INPUT_PULLDOWN)
			f |= GPIO_V2_LINE_FLAG_BIAS_PULL_DOWN;
		else
			f |= GPIO_V2_LINE_FLAG_BIAS_DISABLED;

		if (dac_powerdown(gpio) < 0)
			return -1;
		detachInterrupt(gpio);
		release_line(gpio);
		line_fd[gpio] = request_line(gpio, f);
		if (line_fd[gpio] < 0)
			return -1;
		warn_flash_pins(gpio, mode == OUTPUT);
		return 0;
	}

	if (mode == PIN_DAC && gpio != 11) {
		errno = ENOTSUP;
		return -1;
	}
	if (mode_function(mode, &func, &sig) < 0)
		return -1;
	if (!(supported[gpio] & (1U << func)) ||
	    (func == FUNC_ANALOG && !has_adc(gpio))) {
		errno = ENOTSUP;
		return -1;
	}
	if (func == FUNC_UART)
		partner = flash_uart_partner(gpio);
	if (conflicts(gpio, func, sig, partner)) {
		errno = EADDRINUSE;
		return -1;
	}

	/* Hold the line while writing, so nobody else can take it meanwhile */
	if (mode != PIN_DAC && dac_powerdown(gpio) < 0)
		return -1;
	detachInterrupt(gpio);
	release_line(gpio);
	fd = request_line(gpio, GPIO_V2_LINE_FLAG_INPUT);
	if (fd < 0)
		return -1;

	if (partner >= 0) {
		cfg = PIN_CFG(partner);
		cfg &= ~(CFG_FUNC | CFG_OE);
		PIN_CFG(partner) = cfg | (FUNC_GPIO << 8);
		fprintf(stderr,
			"ox64-pin: note: GPIO%d (header pin %d) was using a shared UART slot; "
			"moved it to GPIO so GPIO%d can use UART slot %d. "
			"Any UART use of header pin %d stops until it is routed again.\n",
			partner, partner == 14 ? 1 : 2, gpio, uart_slot(gpio),
			partner == 14 ? 1 : 2);
	}

	if (is_i2c(func))
		flags = CFG_PU | CFG_IE | CFG_SMT;
	else if (func == FUNC_SPI0 || func == FUNC_SPI1)
		flags = CFG_IE | CFG_SMT | (gpio % 4 == 2 ? CFG_PU : 0);
	else if (func == FUNC_UART)
		flags = CFG_IE | CFG_SMT | ((sig & 1) ? CFG_PU : 0); /* CTS, RX */
	else if (func == FUNC_I2S || func == FUNC_PDM || is_jtag(func) ||
		 func == FUNC_EMAC)
		flags = CFG_IE;	/* as the emac-pins group in bl808.dtsi */

	if (sig >= 0) {
		unsigned slot = uart_slot(gpio);
		unsigned i;

		/*
		 * Clear any other slot still holding the same signal to 0xf,
		 * matching Bouffalo bflb_gpio_uart_init(): BL808 checks all 12
		 * UART_CFG1/CFG2 slots for RX signal matches.
		 */
		for (i = 0; i < 12; i++) {
			unsigned reg = uart_reg_for_slot(i);
			unsigned shift = uart_shift_for_slot(i);
			uint32_t val = glb[reg];

			if (i == slot) {
				val &= ~(0xfU << shift);
				val |= (uint32_t)sig << shift;
				glb[reg] = val;
			} else if (((val >> shift) & 0xfU) == (uint32_t)sig) {
				val |= 0xfU << shift;
				glb[reg] = val;
			}
		}
	}

	cfg = PIN_CFG(gpio);
	cfg &= ~(CFG_FUNC | CFG_IE | CFG_SMT | CFG_PU | CFG_PD | CFG_OE | CFG_MODE);
	PIN_CFG(gpio) = cfg | flags | (func << 8);

	close(fd);
	warn_flash_pins(gpio, peripheral_drives(func, gpio, sig));
	return 0;
}

int digitalWrite(int gpio, int value)
{
	struct gpio_v2_line_values vals;

	if (!glb || gpio < 0 || gpio >= GPIO_COUNT || line_fd[gpio] < 0) {
		errno = EINVAL;
		return -1;
	}
	memset(&vals, 0, sizeof(vals));
	vals.mask = 1;
	vals.bits = value ? 1 : 0;
	return ioctl(line_fd[gpio], GPIO_V2_LINE_SET_VALUES_IOCTL, &vals);
}

int digitalRead(int gpio)
{
	struct gpio_v2_line_values vals;

	if (!glb || gpio < 0 || gpio >= GPIO_COUNT || line_fd[gpio] < 0) {
		errno = EINVAL;
		return -1;
	}
	memset(&vals, 0, sizeof(vals));
	vals.mask = 1;
	if (ioctl(line_fd[gpio], GPIO_V2_LINE_GET_VALUES_IOCTL, &vals) < 0)
		return -1;
	return (vals.bits & 1) ? 1 : 0;
}

/* ---- Pin interrupts (item I), GPIO character device v2 edge events ---- */

static uint64_t edge_flags(int mode)
{
	uint64_t f = GPIO_V2_LINE_FLAG_INPUT;

	if (mode & RISING)
		f |= GPIO_V2_LINE_FLAG_EDGE_RISING;
	if (mode & FALLING)
		f |= GPIO_V2_LINE_FLAG_EDGE_FALLING;
	return f;
}

static int edge_of(const struct gpio_v2_line_event *ev)
{
	return ev->id == GPIO_V2_LINE_EVENT_RISING_EDGE ? RISING : FALLING;
}

static void irq_wake_thread(void)
{
	if (irq_wake[1] >= 0) {
		char c = 1;

		ssize_t ignored = write(irq_wake[1], &c, 1);

		(void)ignored;	/* thread also wakes on the next event */
	}
}

static void *irq_watcher(void *unused)
{
	(void)unused;
	for (;;) {
		struct pollfd pfd[GPIO_COUNT + 1];
		int map[GPIO_COUNT];
		int n = 0, i, r;

		pthread_mutex_lock(&irq_lock);
		for (i = 0; i < GPIO_COUNT; i++) {
			if (irq[i].fd < 0)
				continue;
			pfd[n].fd = irq[i].fd;
			pfd[n].events = POLLIN;
			map[n++] = i;
		}
		irq_watching = 1;
		irq_cycle++;
		irq_snap_close_gen = irq_close_gen;
		pthread_mutex_unlock(&irq_lock);

		pfd[n].fd = irq_wake[0];
		pfd[n].events = POLLIN;

		r = poll(pfd, n + 1, -1);
		if (r < 0 && errno == EINTR) {
			pthread_mutex_lock(&irq_lock);
			irq_watching = 0;
			irq_completed = irq_cycle;
			pthread_cond_broadcast(&irq_done);
			pthread_mutex_unlock(&irq_lock);
			continue;
		}
		if (r >= 0 && (pfd[n].revents & POLLIN)) {
			char buf[16];

			while (read(irq_wake[0], buf, sizeof(buf)) > 0)
				;
		}
		for (i = 0; r >= 0 && i < n; i++) {
			struct gpio_v2_line_event ev;
			void (*cb)(int, int, void *);
			void *arg;
			int edge;

			if (!(pfd[i].revents & POLLIN))
				continue;
			if (read(pfd[i].fd, &ev, sizeof(ev)) != (ssize_t)sizeof(ev))
				continue;
			edge = edge_of(&ev);
			pthread_mutex_lock(&irq_lock);
			cb = irq[map[i]].fd == pfd[i].fd ? irq[map[i]].callback : NULL;
			arg = irq[map[i]].arg;
			pthread_mutex_unlock(&irq_lock);
			if (cb)
				cb(map[i], edge, arg);
		}

		pthread_mutex_lock(&irq_lock);
		irq_watching = 0;
		irq_completed = irq_cycle;
		pthread_cond_broadcast(&irq_done);
		pthread_mutex_unlock(&irq_lock);
		if (r < 0)
			break;
	}
	return NULL;
}

/*
 * close() releases our fd number, but if the watcher thread is blocked in
 * poll() on that fd, the kernel keeps the GPIO line requested until poll()
 * returns. pinMode() right after detachInterrupt() would then fail with
 * EBUSY. Wake the watcher and wait until it has finished using the fd.
 *
 * A callback runs on the watcher thread after poll() has returned, so a
 * handler that detaches its own interrupt must not wait, and close()
 * releases the line immediately.
 *
 * Caller holds irq_lock.
 */
static void irq_close_locked(int gpio)
{
	if (irq[gpio].fd < 0)
		return;
	close(irq[gpio].fd);
	irq[gpio].fd = -1;
	irq[gpio].callback = NULL;
	irq_close_gen++;
	irq_wake_thread();
	/*
	 * Wait only for a watcher cycle that copied the fd before this close.
	 * A later cycle cannot hold it, and waiting for that later cycle can
	 * hang because the wake-up was already consumed.
	 */
	if (irq_thread_running && irq_watching &&
	    irq_snap_close_gen < irq_close_gen &&
	    !pthread_equal(pthread_self(), irq_thread)) {
		unsigned target = irq_cycle;

		while (irq_completed < target)
			pthread_cond_wait(&irq_done, &irq_lock);
	}
}

static int check_irq_args(int gpio, int mode)
{
	if (gpio < 0 || gpio >= GPIO_COUNT || supported[gpio] == 0 ||
	    mode < RISING || mode > CHANGE) {
		errno = EINVAL;
		return -1;
	}
	if (reserved(gpio)) {
		errno = EPERM;
		return -1;
	}
	return ox64PinBegin();
}

int attachInterrupt(int gpio, void (*callback)(int gpio, int edge, void *arg),
		    int mode, void *arg)
{
	int fd, ret = 0;

	if (!callback) {
		errno = EINVAL;
		return -1;
	}
	if (check_irq_args(gpio, mode) < 0 || dac_powerdown(gpio) < 0)
		return -1;

	pthread_mutex_lock(&irq_lock);
	irq_close_locked(gpio);
	release_line(gpio);
	fd = request_line(gpio, edge_flags(mode));
	if (fd < 0) {
		ret = -1;
		goto out;
	}
	irq[gpio].fd = fd;
	irq[gpio].mode = mode;
	irq[gpio].callback = callback;
	irq[gpio].arg = arg;

	if (irq_wake[0] < 0 && pipe2(irq_wake, O_NONBLOCK | O_CLOEXEC) < 0) {
		ret = -1;
		goto fail;
	}
	if (!irq_thread_running) {
		if (pthread_create(&irq_thread, NULL, irq_watcher, NULL) != 0) {
			errno = EAGAIN;
			ret = -1;
			goto fail;
		}
		pthread_detach(irq_thread);
		irq_thread_running = 1;
	}
	irq_wake_thread();
	goto out;

fail:
	irq_close_locked(gpio);
out:
	pthread_mutex_unlock(&irq_lock);
	return ret;
}

int detachInterrupt(int gpio)
{
	if (gpio < 0 || gpio >= GPIO_COUNT) {
		errno = EINVAL;
		return -1;
	}
	pthread_mutex_lock(&irq_lock);
	irq_close_locked(gpio);
	pthread_mutex_unlock(&irq_lock);
	return 0;
}

int ox64WaitForEdge(int gpio, int mode, int timeout_ms)
{
	struct pollfd pfd;
	struct gpio_v2_line_event ev;
	int fd, r, ret;

	if (check_irq_args(gpio, mode) < 0 || dac_powerdown(gpio) < 0)
		return -1;

	pthread_mutex_lock(&irq_lock);
	if (irq[gpio].fd >= 0) {
		pthread_mutex_unlock(&irq_lock);
		errno = EBUSY;	/* pin has an attached interrupt */
		return -1;
	}
	release_line(gpio);
	fd = request_line(gpio, edge_flags(mode));
	pthread_mutex_unlock(&irq_lock);
	if (fd < 0)
		return -1;

	pfd.fd = fd;
	pfd.events = POLLIN;
	do {
		r = poll(&pfd, 1, timeout_ms);
	} while (r < 0 && errno == EINTR);

	if (r == 0)
		ret = 0;
	else if (r < 0)
		ret = -1;
	else if (read(fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev))
		ret = edge_of(&ev);
	else {
		errno = EIO;
		ret = -1;
	}
	close(fd);
	return ret;
}

#include "ox64_analog.inc"
