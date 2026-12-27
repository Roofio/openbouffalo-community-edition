/* Command line front end for ox64_pin: show and select pin functions. */
#include "ox64_pin.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* GPIO number for header pins 1..40, -1 if the pin is not a GPIO */
static const int header[41] = { -1,
	14, 15, -1, 12, 13, 41, 40, -1, 33, 32, 21, 20, -1, 23, 22, 25, 24, -1,
	27, 26, 29, 28, -1, 31, 30, 7, 6, -1, 11, -1, 17, 16, -1, 18,
	-1, -1, -1, -1, -1, -1 };

static const struct { const char *name; int mode; } modes[] = {
	{ "in", INPUT }, { "in-pu", INPUT_PULLUP }, { "in-pd", INPUT_PULLDOWN },
	{ "out0", OUTPUT }, { "out1", OUTPUT }, { "analog", PIN_ANALOG },
	{ "i2c0", PIN_I2C0 }, { "i2c1", PIN_I2C1 },
	{ "i2c2", PIN_I2C2 }, { "i2c3", PIN_I2C3 },
	{ "spi0", PIN_SPI0 }, { "spi1", PIN_SPI1 }, { "emac", PIN_EMAC },
	{ "pwm0", PIN_PWM0 }, { "pwm1", PIN_PWM1 },
	{ "i2s", PIN_I2S }, { "pdm", PIN_PDM }, { "dac", PIN_DAC },
	{ "jtag", PIN_JTAG_M0 }, { "jtag-m0", PIN_JTAG_M0 },
	{ "jtag-d0", PIN_JTAG_D0 }, { "jtag-lp", PIN_JTAG_LP },
	{ "uart0-tx", PIN_UART0_TX }, { "uart0-rx", PIN_UART0_RX },
	{ "uart0-rts", PIN_UART0_RTS }, { "uart0-cts", PIN_UART0_CTS },
	{ "uart1-tx", PIN_UART1_TX }, { "uart1-rx", PIN_UART1_RX },
	{ "uart1-rts", PIN_UART1_RTS }, { "uart1-cts", PIN_UART1_CTS },
	{ "uart2-tx", PIN_UART2_TX }, { "uart2-rx", PIN_UART2_RX },
	{ "uart2-rts", PIN_UART2_RTS }, { "uart2-cts", PIN_UART2_CTS },
};

static int header_pin(int gpio)
{
	int p;

	for (p = 1; p <= 40; p++)
		if (header[p] == gpio)
			return p;
	return 0;
}

/* "12" is GPIO12; "pin4" is header pin 4 */
static int parse_pin(const char *s)
{
	int is_header = !strncasecmp(s, "pin", 3);
	char *end;
	long n;

	if (is_header)
		s += 3;
	n = strtol(s, &end, 10);
	if (end == s || *end || n < 0 || n > 45)
		return -1;
	if (is_header)
		return n <= 40 ? header[n] : -1;
	return (int)n;
}

static void describe(int gpio, char *out, size_t len)
{
	static const char *const spi[] = { "CS", "MOSI", "MISO", "SCLK" };
	static const char *const i2s[] = { "BCLK", "FS", "DI", "DO" };
	static const char *const uart[] = { "RTS", "CTS", "TX", "RX" };
	static const char *const jtag[] = { "TCK", "TDI", "TMS", "TDO" };
	int sig, func = ox64PinFunction(gpio, &sig);

	switch (func) {
	case 0: snprintf(out, len, "SD card"); break;
	case 1: snprintf(out, len, "SPI0 %s", spi[gpio % 4]); break;
	case 2: snprintf(out, len, "flash"); break;
	case 3: snprintf(out, len, "I2S %s", i2s[gpio % 4]); break;
	case 4: snprintf(out, len, "PDM"); break;
	case 5:
	case 6: snprintf(out, len, "I2C%d %s", func - 5, gpio % 2 ? "SDA" : "SCL"); break;
	case 7: snprintf(out, len, "UART%d %s", sig / 4, uart[sig % 4]); break;
	case 8: snprintf(out, len, "Ethernet RMII"); break;
	case 10: snprintf(out, len, "analog"); break;
	case 11: snprintf(out, len, "GPIO"); break;
	case 16:
	case 17: snprintf(out, len, "PWM channel %d", gpio % 4 + (func - 16) * 4); break;
	case 18: snprintf(out, len, "SPI1 %s", spi[gpio % 4]); break;
	case 19:
	case 20: snprintf(out, len, "I2C%d %s", func - 17, gpio % 2 ? "SDA" : "SCL"); break;
	case 21: snprintf(out, len, "console"); break;
	case 25: snprintf(out, len, "JTAG LP %s", jtag[gpio % 4]); break;
	case 26: snprintf(out, len, "JTAG M0 %s", jtag[gpio % 4]); break;
	case 27: snprintf(out, len, "JTAG D0 %s", jtag[gpio % 4]); break;
	default: snprintf(out, len, "function %d", func); break;
	}
}

static const char *error_text(int gpio)
{
	switch (errno) {
	case EADDRINUSE:
		return "signal in use on another pin; set that one to 'in' first";
	case EPERM:
		return "reserved pin (SD card, card detect, SPI NOR, console or unbonded)";
	case EBUSY:
		return gpio == 28 ?
			"held by a driver (GPIO28 is the SPI1 chip select unless cs-gpios is moved)" :
			"held by a Linux driver or another program";
	case ENODEV:
		return "no Linux driver for that controller in this image";
	default:
		return strerror(errno);
	}
}

static int set(const char *pin, const char *name)
{
	int gpio = parse_pin(pin);
	size_t i;

	if (gpio < 0) {
		fprintf(stderr, "ox64-pin: %s is not a GPIO\n", pin);
		return -1;
	}
	for (i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
		if (strcmp(modes[i].name, name))
			continue;
		if (pinMode(gpio, modes[i].mode) < 0 ||
		    (modes[i].mode == OUTPUT &&
		     digitalWrite(gpio, name[3] == '1') < 0)) {
			fprintf(stderr, "ox64-pin: GPIO%d %s: %s\n", gpio, name,
				error_text(gpio));
			return -1;
		}
		return 0;
	}
	fprintf(stderr, "ox64-pin: unknown mode %s\n", name);
	return -1;
}

static int load(const char *path)
{
	char line[128], pin[16], mode[16];
	int failed = 0;
	FILE *f = fopen(path, "r");

	if (!f) {
		perror(path);
		return -1;
	}
	while (fgets(line, sizeof(line), f)) {
		line[strcspn(line, "#")] = 0;
		if (sscanf(line, "%15s %15s", pin, mode) == 2 && set(pin, mode) < 0)
			failed = -1;
	}
	fclose(f);
	return failed;
}

static int edge_mode(const char *s)
{
	if (!strcmp(s, "rising"))
		return RISING;
	if (!strcmp(s, "falling"))
		return FALLING;
	if (!strcmp(s, "change"))
		return CHANGE;
	return -1;
}

/* ox64-pin wait PIN rising|falling|change [TIMEOUT_MS] */
static int wait_edge(const char *pin, const char *edge, const char *timeout)
{
	int gpio = parse_pin(pin), mode = edge_mode(edge), r;
	long ms = timeout ? strtol(timeout, NULL, 10) : -1;

	if (gpio < 0 || mode < 0) {
		fprintf(stderr, "ox64-pin: usage: ox64-pin wait PIN rising|falling|change [TIMEOUT_MS]\n");
		return 1;
	}
	r = ox64WaitForEdge(gpio, mode, (int)ms);
	if (r < 0) {
		fprintf(stderr, "ox64-pin: GPIO%d wait: %s\n", gpio, error_text(gpio));
		return 1;
	}
	if (r == 0) {
		printf("GPIO%d timeout\n", gpio);
		return 2;
	}
	printf("GPIO%d %s\n", gpio, r == RISING ? "rising" : "falling");
	return 0;
}

static void usage(void)
{
	size_t i;

	fprintf(stderr,
		"usage: ox64-pin                    show all pins\n"
		"       ox64-pin set PIN MODE       PIN: 12 (GPIO) or pin4 (header)\n"
		"       ox64-pin load FILE          lines of: PIN MODE\n"
		"       ox64-pin wait PIN EDGE [MS] EDGE: rising, falling or change\n"
		"modes:");
	for (i = 0; i < sizeof(modes) / sizeof(modes[0]); i++)
		fprintf(stderr, " %s", modes[i].name);
	fprintf(stderr, "\n");
}

int main(int argc, char **argv)
{
	char what[32];
	int g;

	if (argc == 1) {
		if (ox64PinBegin() < 0) {
			perror("ox64-pin (are you root?)");
			return 1;
		}
		printf("GPIO  header  now\n");
		for (g = 0; g <= 43; g++) {
			describe(g, what, sizeof(what));
			if (header_pin(g))
				printf("%-5d %-7d %s\n", g, header_pin(g), what);
			else
				printf("%-5d %-7s %s\n", g, "-", what);
		}
		return 0;
	}
	if (argc == 4 && !strcmp(argv[1], "set"))
		return set(argv[2], argv[3]) ? 1 : 0;
	if (argc == 3 && !strcmp(argv[1], "load"))
		return load(argv[2]) ? 1 : 0;
	if ((argc == 4 || argc == 5) && !strcmp(argv[1], "wait"))
		return wait_edge(argv[2], argv[3], argc == 5 ? argv[4] : NULL);

	usage();
	return 1;
}
