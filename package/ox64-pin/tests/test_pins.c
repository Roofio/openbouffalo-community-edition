#include "ox64_pin.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

extern uint32_t sim_regs[0x1000 / 4];
extern int sim_busy[46];

static int fails, checks;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } else { printf("ok:   " __VA_ARGS__); printf("\n"); } } while (0)

static unsigned func(int g) { return (sim_regs[0x8C4 / 4 + g] >> 8) & 0x1f; }
static void setfunc(int g, unsigned f) { sim_regs[0x8C4 / 4 + g] = (sim_regs[0x8C4 / 4 + g] & ~(0x1fU << 8)) | (f << 8); }
static unsigned sig(int g)
{
	unsigned slot = g % 12, reg = slot < 8 ? 0x154 : 0x158;
	return (sim_regs[reg / 4] >> ((slot % 8) * 4)) & 0xf;
}
static void setsig(int g, unsigned s)
{
	unsigned slot = g % 12, reg = slot < 8 ? 0x154 : 0x158, sh = (slot % 8) * 4;
	sim_regs[reg / 4] = (sim_regs[reg / 4] & ~(0xfU << sh)) | (s << sh);
}

static int reserved_pin(int gpio)
{
	return gpio <= 5 || gpio == 9 || gpio == 10 || gpio == 16 ||
	       gpio == 17 || gpio == 19 || (gpio >= 34 && gpio <= 39);
}


#define DT OX64_SYSFS_ROOT "/console-pins"
static void dt_write(const char *data, size_t n)
{
	FILE *f = fopen(DT, "wb");
	if (!f) { perror(DT); exit(1); }
	fwrite(data, 1, n, f);
	fclose(f);
}
#define DT_SET(x) dt_write(x, sizeof(x) - 1)

int main(void)
{
	int r, e, g;

	/* Boot-like state: M0 log UART0 on GPIO14 (TX, sig 2) and GPIO15 (RX, sig 3) */
	setfunc(14, 7); setsig(14, 2);
	setfunc(15, 7); setsig(15, 3);
	setfunc(16, 21); setfunc(17, 21);

	CHECK(ox64PinBegin() == 0, "ox64PinBegin");

	/* reserved() protection */
	int res[] = { 0, 1, 2, 3, 4, 5, 9, 10, 16, 17, 19, 34, 35, 36, 37, 38, 39 };
	for (unsigned i = 0; i < sizeof(res) / sizeof(res[0]); i++) {
		errno = 0;
		r = pinMode(res[i], OUTPUT);
		CHECK(r == -1 && errno == EPERM, "GPIO%d reserved -> EPERM (r=%d errno=%d)", res[i], r, errno);
	}
	CHECK(func(16) == 21 && func(17) == 21, "console pins untouched");

	/* GPIO14/15 selectable after boot */
	r = pinMode(14, INPUT);
	CHECK(r == 0 && func(14) == 11, "GPIO14 input allowed (r=%d func=%u)", r, func(14));
	r = pinMode(15, OUTPUT);
	CHECK(r == 0, "GPIO15 output allowed, expect warning above (r=%d)", r);
	r = pinMode(14, PIN_PWM0);
	CHECK(r == 0 && func(14) == 16, "GPIO14 pwm0 (r=%d func=%u)", r, func(14));

	/* pin mux math */
	r = pinMode(6, PIN_I2C2);
	CHECK(r == 0 && func(6) == 19 && (sim_regs[0x8C4 / 4 + 6] & 0x13) == 0x13, "GPIO6 i2c2 func 19 with PU|IE|SMT (r=%d func=%u cfg=%08x)", r, func(6), sim_regs[0x8C4 / 4 + 6]);
	r = pinMode(7, PIN_I2C2);
	CHECK(r == 0 && func(7) == 19, "GPIO7 i2c2 (r=%d)", r);
	errno = 0;
	r = pinMode(12, PIN_I2C2);
	CHECK(r == -1 && errno == EADDRINUSE, "second I2C2 SCL refused (r=%d errno=%d)", r, errno);
	r = pinMode(12, PIN_I2C3);
	CHECK(r == 0 && func(12) == 20, "GPIO12 i2c3 func 20 (r=%d)", r);
	r = pinMode(13, PIN_I2C0);
	CHECK(r == 0 && func(13) == 5, "GPIO13 i2c0 func 5 (r=%d)", r);
	r = pinMode(29, PIN_SPI1);
	CHECK(r == 0 && func(29) == 18, "GPIO29 spi1 func 18 (r=%d)", r);
	r = pinMode(30, PIN_SPI1);
	CHECK(r == 0 && func(30) == 18 && (sim_regs[0x8C4 / 4 + 30] & (1 << 4)), "GPIO30 spi1 MISO pull-up (r=%d)", r);
	errno = 0;
	r = pinMode(22, PIN_SPI1);
	CHECK(r == -1 && errno == EADDRINUSE, "second SPI1 MISO refused (r=%d errno=%d)", r, errno);
	r = pinMode(31, PIN_SPI0);
	CHECK(r == 0 && func(31) == 1, "GPIO31 spi0 func 1 (r=%d)", r);
	r = pinMode(20, PIN_PWM0);
	CHECK(r == 0 && func(20) == 16, "GPIO20 pwm0 (r=%d)", r);
	r = pinMode(21, PIN_PWM1);
	CHECK(r == 0 && func(21) == 17, "GPIO21 pwm1 func 17 (r=%d)", r);
	r = pinMode(11, PIN_ANALOG);
	CHECK(r == 0 && func(11) == 10, "GPIO11 analog (r=%d)", r);
	errno = 0;
	r = pinMode(20, PIN_ANALOG);
	CHECK(r == -1 && errno == ENOTSUP, "GPIO20 analog refused, not an ADC pin (r=%d errno=%d)", r, errno);
	r = pinMode(24, PIN_I2S);
	CHECK(r == 0 && func(24) == 3, "GPIO24 i2s func 3 (r=%d)", r);
	r = pinMode(25, PIN_PDM);
	CHECK(r == 0 && func(25) == 4, "GPIO25 pdm func 4 (r=%d)", r);
	r = pinMode(32, PIN_JTAG_M0);
	CHECK(r == 0 && func(32) == 26, "GPIO32 jtag-m0 func 26 (r=%d)", r);
	r = pinMode(33, PIN_JTAG_D0);
	CHECK(r == 0 && func(33) == 27, "GPIO33 jtag-d0 func 27 (r=%d)", r);
	errno = 0;
	r = pinMode(40, PIN_JTAG_LP);
	CHECK(r == -1 && errno == ENOTSUP, "jtag-lp (func 25) not in pin table -> ENOTSUP (r=%d errno=%d)", r, errno);
	errno = 0;
	r = pinMode(11, PIN_DAC);
	CHECK(r == 0 && func(11) == 10, "dac -> GPIO11 analog (r=%d errno=%d)", r, errno);

	/* UART2 on GPIO12/13: slots 0 and 1, free */
	r = pinMode(12, PIN_UART2_TX);
	CHECK(r == 0 && func(12) == 7 && sig(12) == 10, "GPIO12 uart2-tx sig 10 (r=%d sig=%u)", r, sig(12));
	r = pinMode(13, PIN_UART2_RX);
	CHECK(r == 0 && func(13) == 7 && sig(13) == 11, "GPIO13 uart2-rx sig 11 (r=%d sig=%u)", r, sig(13));
	errno = 0;
	r = pinMode(24, PIN_UART2_TX);
	CHECK(r == -1 && errno == EADDRINUSE, "GPIO24 uart2-tx refused: slot 0 / same signal used by GPIO12 (r=%d errno=%d)", r, errno);

	pinMode(12, INPUT);
	pinMode(13, INPUT);

	/* UART slots 2 and 3 handoff: put GPIO14/15 back to UART0 first */
	setfunc(14, 7); setsig(14, 2);
	setfunc(15, 7); setsig(15, 3);
	r = pinMode(26, PIN_UART2_TX);
	CHECK(r == 0 && func(26) == 7 && sig(26) == 10 && func(14) == 11,
	      "GPIO26 uart2-tx allowed, GPIO14 moved off UART0 (r=%d func26=%u sig=%u func14=%u)", r, func(26), sig(26), func(14));
	r = pinMode(27, PIN_UART1_RX);
	CHECK(r == 0 && func(27) == 7 && sig(27) == 7 && func(15) == 11,
	      "GPIO27 uart1-rx allowed, GPIO15 moved off UART0 (r=%d sig=%u func15=%u)", r, sig(27), func(15));
	errno = 0;
	r = pinMode(26, PIN_UART2_RX);
	CHECK(r == 0, "GPIO26 can change its own UART signal (r=%d sig=%u)", r, sig(26));

	/* a slot conflict not involving 14/15 is still refused */
	r = pinMode(12, INPUT);
	r = pinMode(24, PIN_UART0_TX);
	CHECK(r == 0 && sig(24) == 2, "GPIO24 uart0-tx (r=%d)", r);
	errno = 0;
	r = pinMode(12, PIN_UART1_TX);
	CHECK(r == -1 && errno == EADDRINUSE, "GPIO12 refused: slot 0 held by GPIO24 (r=%d errno=%d)", r, errno);

	/* emac (function 8): datasheet RMII pins GPIO24-33 (34-38 are SPI NOR, reserved) */
	for (g = 24; g <= 33; g++) {
		pinMode(g, INPUT);
		r = pinMode(g, PIN_EMAC);
		CHECK(r == 0 && func(g) == 8 && (sim_regs[0x8C4 / 4 + g] & 1),
		      "GPIO%d emac func 8 with input enable (r=%d func=%u)", g, r, func(g));
	}
	for (g = 6; g <= 23; g++) {
		if (reserved_pin(g))
			continue;
		errno = 0;
		r = pinMode(g, PIN_EMAC);
		CHECK(r == -1 && errno == ENOTSUP, "GPIO%d emac refused, no function 8 (r=%d errno=%d)", g, r, errno);
	}
	for (g = 40; g <= 41; g++) {
		errno = 0;
		r = pinMode(g, PIN_EMAC);
		CHECK(r == -1 && errno == ENOTSUP, "GPIO%d emac refused, no function 8 (r=%d errno=%d)", g, r, errno);
	}
	errno = 0;
	r = pinMode(34, PIN_EMAC);
	CHECK(r == -1 && errno == EPERM, "GPIO34 emac refused, SPI NOR reserved (r=%d errno=%d)", r, errno);
	r = pinMode(29, PIN_SPI1);
	CHECK(r == 0 && func(29) == 18, "GPIO29 back from emac to spi1 (r=%d func=%u)", r, func(29));

	/* driver-held pin */
	sim_busy[23] = 1;
	errno = 0;
	r = pinMode(23, PIN_PWM0);
	CHECK(r == -1 && errno == EBUSY, "pin held by a driver -> EBUSY (r=%d errno=%d)", r, errno);
	sim_busy[23] = 0;

	/* back to GPIO */
	r = pinMode(20, OUTPUT);
	CHECK(r == 0 && func(20) == 11, "GPIO20 out0 returns to GPIO (r=%d func=%u)", r, func(20));
	r = pinMode(20, PIN_PWM0);
	CHECK(r == 0 && func(20) == 16, "GPIO20 pwm0 again (r=%d func=%u)", r, func(20));

	/* interrupts: argument checks (no edge events on host) */
	errno = 0;
	r = attachInterrupt(16, NULL, RISING, NULL);
	CHECK(r == -1 && errno == EINVAL, "attachInterrupt NULL callback -> EINVAL");
	errno = 0;
	e = ox64WaitForEdge(17, RISING, 10);
	CHECK(e == -1 && errno == EPERM, "wait on console GPIO17 -> EPERM (errno=%d)", errno);
	errno = 0;
	e = ox64WaitForEdge(12, 7, 10);
	CHECK(e == -1 && errno == EINVAL, "bad edge mode -> EINVAL (errno=%d)", errno);
	e = ox64WaitForEdge(12, CHANGE, 50);
	CHECK(e == 0, "wait on GPIO12 times out on host (r=%d errno=%d)", e, errno);
	CHECK(detachInterrupt(12) == 0, "detachInterrupt on idle pin");

	/* GPDAC and PDM */
	errno = 0;
	r = pinMode(17, PIN_DAC);
	CHECK(r == -1 && errno == EPERM, "dac on console GPIO17 refused");
	errno = 0;
	r = pinMode(4, PIN_DAC);
	CHECK(r == -1 && errno == EPERM, "dac on microSD GPIO4 refused");
	errno = 0;
	r = pinMode(18, PIN_DAC);
	CHECK(r == -1 && errno == ENOTSUP, "dac on GPIO18 refused");
	r = pinMode(11, PIN_ANALOG);
	CHECK(r == 0 && func(11) == 10, "GPIO11 back to analog");
	pinMode(18, INPUT); pinMode(21, INPUT); pinMode(25, INPUT);
	pinMode(26, INPUT); pinMode(27, INPUT);
	CHECK(pinMode(26, PIN_PDM) == 0 && func(26) == 4, "GPIO26 PDM clock");
	CHECK(pinMode(27, PIN_PDM) == 0 && func(27) == 4, "GPIO27 PDM data");
	errno = 0;
	r = pinMode(18, PIN_PDM);
	CHECK(r == -1 && errno == EADDRINUSE, "second PDM data input refused");

	/* Dynamic console protection from the device tree */
	int tx[] = {12, 16, 20, 24, 28, 32, 40};
	int rx[] = {13, 17, 21, 25, 29, 33, 41};
	for (unsigned i = 0; i < sizeof(tx) / sizeof(tx[0]); i++) {
		char dt[64];
		int n = snprintf(dt, sizeof(dt), "GPIO%d%cGPIO%d%c", tx[i], 0, rx[i], 0);
		dt_write(dt, n);
		int pair[] = {tx[i], rx[i]};
		for (int j = 0; j < 2; j++) {
			int p = pair[j];
			unsigned before = func(p);
			errno = 0;
			r = pinMode(p, INPUT);
			CHECK(r == -1 && errno == EPERM && func(p) == before,
			      "DT console GPIO%d protected", p);
			errno = 0;
			r = pinMode(p, PIN_UART0_TX);
			CHECK(r == -1 && errno == EPERM, "DT console GPIO%d UART refused", p);
			errno = 0;
			r = ox64WaitForEdge(p, RISING, 1);
			CHECK(r == -1 && errno == EPERM, "DT console GPIO%d interrupt refused", p);
		}
		if (tx[i] != 16) {
			CHECK(pinMode(16, INPUT) == 0 && func(16) == 11, "GPIO16 available when console moved");
			CHECK(pinMode(17, INPUT) == 0 && func(17) == 11, "GPIO17 available when console moved");
		}
	}

	DT_SET("GPIO16\0GPIO17\0");
	errno = 0;
	CHECK(pinMode(16, INPUT) == -1 && errno == EPERM, "default DT protects GPIO16");
	CHECK(pinMode(12, INPUT) == 0, "default DT leaves GPIO12 available");

	const char *bad[] = {"", "GPIO12", "GPIO99\0", "bad\0", "GPIO\0", "GPIO12x\0"};
	for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
		size_t n = strlen(bad[i]);
		if (i >= 2 && i <= 5)
			n++;
		dt_write(bad[i], n);
		errno = 0;
		CHECK(pinMode(16, INPUT) == -1 && errno == EPERM, "invalid DT %u falls back to GPIO16", i);
		errno = 0;
		CHECK(pinMode(17, INPUT) == -1 && errno == EPERM, "invalid DT %u falls back to GPIO17", i);
	}
	unlink(DT);
	errno = 0;
	CHECK(pinMode(16, INPUT) == -1 && errno == EPERM, "missing DT falls back to GPIO16");
	errno = 0;
	CHECK(pinMode(17, INPUT) == -1 && errno == EPERM, "missing DT falls back to GPIO17");

	/* UART0 on the released flashing pins */
	for (g = 6; g <= 41; g++) {
		if (g != 9 && g != 10 && g != 16 && g != 17 && g != 19 &&
		    !(g >= 34 && g <= 39))
			pinMode(g, INPUT);
	}
	CHECK(pinMode(14, PIN_UART0_TX) == 0 && func(14) == 7 && sig(14) == 2, "GPIO14 uart0-tx");
	CHECK(pinMode(15, PIN_UART0_RX) == 0 && func(15) == 7 && sig(15) == 3, "GPIO15 uart0-rx");
	CHECK(pinMode(18, PIN_UART0_RTS) == 0 && func(18) == 7 && sig(18) == 0, "GPIO18 uart0-rts");
	CHECK(pinMode(22, PIN_UART0_CTS) == 0 && func(22) == 7 && sig(22) == 1, "GPIO22 uart0-cts");

	printf("%d checks, %d failures\n", checks, fails);
	return fails ? 1 : 0;
}
