/* Host tests for the SSD1306 buffer, text and I2C chunking. */
#define _GNU_SOURCE
#include "ox64_ssd1306.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>


int sim_i2c_read(unsigned char *buf, int max);

static int checks, failures;

#define CHECK(cond) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "FAIL %s:%d: %s (errno=%d)\n", \
			__FILE__, __LINE__, #cond, errno); \
	} \
} while (0)

static int count_set(const ox64_ssd1306_t *oled)
{
	int n = 0, i, b;
	int len = oled->width * oled->height / 8;

	for (i = 0; i < len; i++) {
		for (b = 0; b < 8; b++) {
			if (oled->buffer[i] & (1 << b))
				n++;
		}
	}
	return n;
}

int main(void)
{
	ox64_ssd1306_t oled;
	unsigned char buf[256];
	int n, writes = 0, data_bytes = 0, max_payload = 0;

	CHECK(ox64Ssd1306Init(NULL, 2, 0x3c, 128, 64) == -1 && errno == EINVAL);
	CHECK(ox64Ssd1306Init(&oled, 2, 0x3c, 80, 64) == -1 && errno == EINVAL);
	CHECK(ox64Ssd1306Init(&oled, 2, 0x3c, 128, 24) == -1 && errno == EINVAL);
	CHECK(ox64Ssd1306Init(&oled, 2, 0x3c, 128, 64) == 0);
	CHECK(oled.width == 128 && oled.height == 64 && oled.col_offset == 0);

	/* Drain initialization writes. */
	while ((n = sim_i2c_read(buf, sizeof(buf))) > 0)
		;

	ox64Ssd1306Fill(&oled, 1);
	CHECK(count_set(&oled) == 128 * 64);
	ox64Ssd1306Fill(&oled, 0);
	CHECK(count_set(&oled) == 0);

	ox64Ssd1306Pixel(&oled, 0, 0, 1);
	CHECK(oled.buffer[0] == 0x01);
	ox64Ssd1306Pixel(&oled, 0, 0, 0);
	CHECK(oled.buffer[0] == 0x00);
	ox64Ssd1306Pixel(&oled, -1, 0, 1);
	ox64Ssd1306Pixel(&oled, 128, 0, 1);
	CHECK(count_set(&oled) == 0);

	ox64Ssd1306Text(&oled, "A", 0, 0, 1, 1);
	CHECK(count_set(&oled) > 0);
	ox64Ssd1306Clear(&oled);
	CHECK(count_set(&oled) == 0);
	while ((n = sim_i2c_read(buf, sizeof(buf))) > 0)
		;

	ox64Ssd1306Fill(&oled, 1);
	CHECK(ox64Ssd1306Show(&oled) == 0);
	while ((n = sim_i2c_read(buf, sizeof(buf))) > 0) {
		writes++;
		if (buf[0] == 0x40) {
			int payload = n - 1;
			data_bytes += payload;
			if (payload > max_payload)
				max_payload = payload;
			CHECK(payload <= 128);
			CHECK(n <= 129);
		}
	}
	CHECK(data_bytes == 128 * 64 / 8);
	CHECK(max_payload == 128);
	CHECK(writes >= 1 + 8); /* window command plus 8 data chunks */

	CHECK(ox64Ssd1306SetColumnOffset(&oled, 0) == 0);
	CHECK(oled.col_offset == 0);
	CHECK(ox64Ssd1306SetColumnOffset(&oled, 1) == -1 && errno == EINVAL);
	CHECK(ox64Ssd1306Power(&oled, 0) == 0);
	CHECK(ox64Ssd1306Power(&oled, 1) == 0);
	CHECK(ox64Ssd1306Close(&oled) == 0);

	CHECK(ox64Ssd1306Init(&oled, 2, 0x3c, 64, 32) == 0);
	CHECK(oled.width == 64 && oled.height == 32);
	CHECK(ox64Ssd1306Close(&oled) == 0);

	printf("ssd1306 tests: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
