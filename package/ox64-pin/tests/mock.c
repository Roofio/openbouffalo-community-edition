/* Simulated GPIO, pin registers and PWM export/unexport for host tests. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <poll.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

uint32_t sim_regs[0x1000 / 4];
int sim_busy[46];
int sim_values[46];

#define MAX_FD 1024
static int chip_fd = -1, mem_fd = -1;
static int line_of[MAX_FD];
static int writer_of[46];
/* Kernel poll() keeps a reference to the open file. If userspace closes the
 * line fd while another thread is in poll(), the GPIO line stays requested
 * until that poll() returns. */
static pthread_mutex_t poll_lock = PTHREAD_MUTEX_INITIALIZER;
static int poll_refs[46];
static int closed_while_polled[46];
static int sim_i2c_fd = -1;
static int sim_i2c_peer = -1;
static FILE *pwm_file;
static int pwm_action;

int __real_open(const char *, int, ...);
int __real_close(int);
int __real_ioctl(int, unsigned long, ...);
void *__real_mmap(void *, size_t, int, int, int, off_t);
int __real_munmap(void *, size_t);
FILE *__real_fopen(const char *, const char *);
int __real_fclose(FILE *);

__attribute__((constructor)) static void init_mock(void)
{
	int i;
	for (i = 0; i < MAX_FD; i++)
		line_of[i] = -1;
	for (i = 0; i < 46; i++)
		writer_of[i] = -1;
}

int __wrap_open(const char *path, int flags, ...)
{
	if (!strncmp(path, "/dev/i2c-", 9)) {
		int sv[2];

		if (sim_i2c_peer >= 0) {
			__real_close(sim_i2c_peer);
			sim_i2c_peer = -1;
		}
		if (socketpair(AF_UNIX, SOCK_SEQPACKET, 0, sv) < 0)
			return -1;
		sim_i2c_fd = sv[0];
		sim_i2c_peer = sv[1];
		return sim_i2c_fd;
	}
	mode_t mode = 0;

	if (flags & O_CREAT) {
		va_list ap;
		va_start(ap, flags);
		mode = va_arg(ap, int);
		va_end(ap);
	}
	if (!strcmp(path, "/dev/gpiochip0")) {
		chip_fd = __real_open("/dev/null", O_RDWR);
		return chip_fd;
	}
	if (!strncmp(path, "/dev/gpiochip", 13)) {
		errno = ENOENT;
		return -1;
	}
	if (!strcmp(path, "/dev/mem")) {
		mem_fd = __real_open("/dev/null", O_RDWR);
		return mem_fd;
	}
	return __real_open(path, flags, mode);
}

void *__wrap_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
	if (fd >= 0 && fd == mem_fd)
		return sim_regs;
	return __real_mmap(addr, len, prot, flags, fd, off);
}

int __wrap_munmap(void *addr, size_t len)
{
	if (addr == (void *)sim_regs)
		return 0;
	return __real_munmap(addr, len);
}

int __wrap_ioctl(int fd, unsigned long req, ...)
{
	va_list ap;
	void *arg;

	va_start(ap, req);
	arg = va_arg(ap, void *);
	va_end(ap);

	if (fd >= 0 && fd == sim_i2c_fd)
		return 0;
	if (fd >= 0 && fd == chip_fd) {
		if (req == GPIO_GET_CHIPINFO_IOCTL) {
			((struct gpiochip_info *)arg)->lines = 46;
			return 0;
		}
		if (req == GPIO_V2_GET_LINE_IOCTL) {
			struct gpio_v2_line_request *r = arg;
			int g = (int)r->offsets[0];
			int p[2];

			if (sim_busy[g] || writer_of[g] >= 0) {
				errno = EBUSY;
				return -1;
			}
			if (pipe(p) < 0)
				return -1;
			if (p[0] >= MAX_FD)
				abort();
			line_of[p[0]] = g;
			writer_of[g] = p[1];
			sim_regs[0x8C4 / 4 + g] =
				(sim_regs[0x8C4 / 4 + g] & ~(0x1fU << 8)) | (11U << 8);
			if (r->config.flags & GPIO_V2_LINE_FLAG_OUTPUT) {
				sim_regs[0x8C4 / 4 + g] |= 1U << 6;
				sim_values[g] = 0;
			}
			r->fd = p[0];
			return 0;
		}
	}
	if (fd >= 0 && fd < MAX_FD && line_of[fd] >= 0) {
		struct gpio_v2_line_values *v = arg;
		int g = line_of[fd];

		if (req == GPIO_V2_LINE_SET_VALUES_IOCTL) {
			sim_values[g] = v->bits & 1;
			return 0;
		}
		if (req == GPIO_V2_LINE_GET_VALUES_IOCTL) {
			v->bits = sim_values[g];
			return 0;
		}
	}
	return __real_ioctl(fd, req, arg);
}

static void release_sim_line(int g)
{
	if (writer_of[g] >= 0) {
		__real_close(writer_of[g]);
		writer_of[g] = -1;
	}
	closed_while_polled[g] = 0;
}

int __real_poll(struct pollfd *, nfds_t, int);

int __wrap_poll(struct pollfd *fds, nfds_t nfds, int timeout)
{
	int watched[MAX_FD];
	int nwatch = 0;
	nfds_t i;
	int r;

	pthread_mutex_lock(&poll_lock);
	for (i = 0; i < nfds; i++) {
		int fd = fds[i].fd;
		if (fd >= 0 && fd < MAX_FD && line_of[fd] >= 0) {
			int g = line_of[fd];
			poll_refs[g]++;
			watched[nwatch++] = g;
		}
	}
	pthread_mutex_unlock(&poll_lock);

	r = __real_poll(fds, nfds, timeout);

	pthread_mutex_lock(&poll_lock);
	for (i = 0; i < (nfds_t)nwatch; i++) {
		int g = watched[i];
		poll_refs[g]--;
		if (poll_refs[g] == 0 && closed_while_polled[g])
			release_sim_line(g);
	}
	pthread_mutex_unlock(&poll_lock);
	return r;
}

int __wrap_close(int fd)
{
	if (fd >= 0 && fd < MAX_FD && line_of[fd] >= 0) {
		int g = line_of[fd];

		line_of[fd] = -1;
		pthread_mutex_lock(&poll_lock);
		if (poll_refs[g] > 0)
			closed_while_polled[g] = 1;
		else
			release_sim_line(g);
		pthread_mutex_unlock(&poll_lock);
	}
	if (fd == sim_i2c_fd)
		sim_i2c_fd = -1;
	if (fd == chip_fd)
		chip_fd = -1;
	if (fd == mem_fd)
		mem_fd = -1;
	return __real_close(fd);
}

int sim_edge(int gpio, int rising)
{
	struct gpio_v2_line_event ev;

	if (writer_of[gpio] < 0)
		return -1;
	memset(&ev, 0, sizeof(ev));
	ev.id = rising ? GPIO_V2_LINE_EVENT_RISING_EDGE :
			 GPIO_V2_LINE_EVENT_FALLING_EDGE;
	sim_values[gpio] = rising ? 1 : 0;
	return write(writer_of[gpio], &ev, sizeof(ev)) == sizeof(ev) ? 0 : -1;
}

FILE *__wrap_fopen(const char *path, const char *mode)
{
	FILE *f = __real_fopen(path, mode);

	if (f && !strcmp(path, OX64_SYSFS_ROOT "/sys/class/pwm/pwmchip0/export")) {
		pwm_file = f;
		pwm_action = 1;
	} else if (f && !strcmp(path, OX64_SYSFS_ROOT "/sys/class/pwm/pwmchip0/unexport")) {
		pwm_file = f;
		pwm_action = 2;
	}
	return f;
}

int __wrap_fclose(FILE *f)
{
	int action = f == pwm_file ? pwm_action : 0;
	int ret = __real_fclose(f);

	if (action) {
		const char *base = OX64_SYSFS_ROOT "/sys/class/pwm/pwmchip0";
		const char *attrs[] = {"period", "duty_cycle", "enable"};
		char path[512];
		int ch = -1, i;
		FILE *in;

		pwm_file = NULL;
		snprintf(path, sizeof(path), "%s/%s", base,
			 action == 1 ? "export" : "unexport");
		in = __real_fopen(path, "r");
		if (!in)
			return -1;
		if (fscanf(in, "%d", &ch) != 1)
			ch = -1;
		__real_fclose(in);
		if (ch < 0 || ch > 7)
			return -1;
		if (action == 1) {
			snprintf(path, sizeof(path), "%s/pwm%d", base, ch);
			mkdir(path, 0755);
		}
		for (i = 0; i < 3; i++) {
			snprintf(path, sizeof(path), "%s/pwm%d/%s", base, ch, attrs[i]);
			if (action == 1) {
				FILE *out = __real_fopen(path, "w");
				if (!out)
					return -1;
				fputs("0\n", out);
				__real_fclose(out);
			} else {
				unlink(path);
			}
		}
		if (action == 2) {
			snprintf(path, sizeof(path), "%s/pwm%d", base, ch);
			rmdir(path);
		}
	}
	return ret;
}

int sim_i2c_read(unsigned char *buf, int max)
{
	ssize_t n;

	if (sim_i2c_peer < 0)
		return -1;
	n = recv(sim_i2c_peer, buf, (size_t)max, MSG_DONTWAIT);
	if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
		return 0;
	return (int)n;
}
