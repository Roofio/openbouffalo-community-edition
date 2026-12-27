#define _GNU_SOURCE
#include "ox64_ssd1306.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "ox64_ssd1306_font.inc"

static int valid(const ox64_ssd1306_t *oled)
{
	if (!oled || oled->fd < 0) {
		errno = EINVAL;
		return -1;
	}
	return 0;
}

static int write_bytes(ox64_ssd1306_t *oled, const uint8_t *data, size_t len)
{
	ssize_t n;

	do {
		n = write(oled->fd, data, len);
	} while (n < 0 && errno == EINTR);
	if (n < 0)
		return -1;
	if ((size_t)n != len) {
		errno = EIO;
		return -1;
	}
	return 0;
}

static int command(ox64_ssd1306_t *oled, const uint8_t *commands, size_t len)
{
	uint8_t buf[32];

	if (len + 1 > sizeof(buf)) {
		errno = EINVAL;
		return -1;
	}
	buf[0] = 0x00;
	memcpy(buf + 1, commands, len);
	return write_bytes(oled, buf, len + 1);
}

int ox64Ssd1306Init(ox64_ssd1306_t *oled, int i2c_bus, int addr,
		    int width, int height)
{
	char path[32];
	uint8_t init[] = {
		0xAE,
		0xD5, 0x80,
		0xA8, 0x00,
		0xD3, 0x00,
		0x40,
		0x8D, 0x14,
		0x20, 0x00,
		0xA1,
		0xC8,
		0xDA, 0x12,
		0x81, 0xCF,
		0xD9, 0xF1,
		0xDB, 0x40,
		0xA4,
		0xA6,
		0x2E,
	};
	int fd;

	if (!oled || i2c_bus < 0 || i2c_bus > 3 || addr < 0 || addr > 0x7f ||
	    (width != 64 && width != 96 && width != 128) ||
	    (height != 16 && height != 32 && height != 48 && height != 64)) {
		errno = EINVAL;
		return -1;
	}

	snprintf(path, sizeof(path), "/dev/i2c-%d", i2c_bus);
	fd = open(path, O_RDWR | O_CLOEXEC);
	if (fd < 0)
		return -1;
	if (ioctl(fd, I2C_SLAVE, addr) < 0) {
		int saved = errno;

		close(fd);
		errno = saved;
		return -1;
	}

	memset(oled, 0, sizeof(*oled));
	oled->fd = fd;
	oled->bus = i2c_bus;
	oled->addr = addr;
	oled->width = width;
	oled->height = height;
	oled->col_offset = 0;

	init[3] = (uint8_t)(height - 1);
	init[12] = height == 32 ? 0x02 : 0x12;
	if (command(oled, init, sizeof(init)) < 0 ||
	    ox64Ssd1306Show(oled) < 0 ||
	    ox64Ssd1306Power(oled, 1) < 0) {
		int saved = errno;

		close(fd);
		oled->fd = -1;
		errno = saved;
		return -1;
	}
	return 0;
}

int ox64Ssd1306Close(ox64_ssd1306_t *oled)
{
	if (!oled || oled->fd < 0)
		return 0;
	if (close(oled->fd) < 0) {
		oled->fd = -1;
		return -1;
	}
	oled->fd = -1;
	return 0;
}

int ox64Ssd1306SetColumnOffset(ox64_ssd1306_t *oled, int offset)
{
	if (valid(oled) < 0)
		return -1;
	if (offset < 0 || offset + oled->width > 128) {
		errno = EINVAL;
		return -1;
	}
	oled->col_offset = offset;
	return 0;
}

void ox64Ssd1306Fill(ox64_ssd1306_t *oled, int value)
{
	size_t len;

	if (!oled)
		return;
	len = (size_t)oled->width * (size_t)oled->height / 8;
	memset(oled->buffer, value ? 0xff : 0x00, len);
}

void ox64Ssd1306Pixel(ox64_ssd1306_t *oled, int x, int y, int value)
{
	size_t index;
	uint8_t mask;

	if (!oled || x < 0 || y < 0 || x >= oled->width || y >= oled->height)
		return;
	index = (size_t)(y / 8) * (size_t)oled->width + (size_t)x;
	mask = (uint8_t)(1u << (y % 8));
	if (value)
		oled->buffer[index] |= mask;
	else
		oled->buffer[index] &= (uint8_t)~mask;
}

void ox64Ssd1306Text(ox64_ssd1306_t *oled, const char *text,
		     int x, int y, int scale, int color)
{
	int start_x = x;

	if (!oled || !text)
		return;
	if (scale < 1)
		scale = 1;
	if (scale > 16)
		scale = 16;

	for (; *text; text++) {
		unsigned char ch = (unsigned char)*text;
		const uint8_t *glyph;
		int row, col, dy, dx;

		if (ch == '\n') {
			x = start_x;
			y += 8 * scale;
			continue;
		}
		if (ch < 32 || ch > 126)
			ch = '?';
		glyph = font5x7[ch - 32];
		for (row = 0; row < 7; row++) {
			for (col = 0; col < 5; col++) {
				if (!(glyph[row] & (1 << (4 - col))))
					continue;
				for (dy = 0; dy < scale; dy++) {
					for (dx = 0; dx < scale; dx++) {
						ox64Ssd1306Pixel(oled,
							x + col * scale + dx,
							y + row * scale + dy,
							color);
					}
				}
			}
		}
		x += 6 * scale;
	}
}

int ox64Ssd1306Show(ox64_ssd1306_t *oled)
{
	uint8_t window[7];
	uint8_t chunk[129];
	size_t len, start;

	if (valid(oled) < 0)
		return -1;
	window[0] = 0x21;
	window[1] = (uint8_t)oled->col_offset;
	window[2] = (uint8_t)(oled->col_offset + oled->width - 1);
	window[3] = 0x22;
	window[4] = 0;
	window[5] = (uint8_t)(oled->height / 8 - 1);
	if (command(oled, window, 6) < 0)
		return -1;

	len = (size_t)oled->width * (size_t)oled->height / 8;
	/* Keep each write within the BL808 256-byte limit, including 0x40. */
	for (start = 0; start < len; start += 128) {
		size_t n = len - start;

		if (n > 128)
			n = 128;
		chunk[0] = 0x40;
		memcpy(chunk + 1, oled->buffer + start, n);
		if (write_bytes(oled, chunk, n + 1) < 0)
			return -1;
	}
	return 0;
}

int ox64Ssd1306Clear(ox64_ssd1306_t *oled)
{
	if (valid(oled) < 0)
		return -1;
	ox64Ssd1306Fill(oled, 0);
	return ox64Ssd1306Show(oled);
}

int ox64Ssd1306Power(ox64_ssd1306_t *oled, int on)
{
	uint8_t cmd = on ? 0xAF : 0xAE;

	if (valid(oled) < 0)
		return -1;
	return command(oled, &cmd, 1);
}
