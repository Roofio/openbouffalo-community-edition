#ifndef OX64_SSD1306_H
#define OX64_SSD1306_H

#include <stdint.h>

/*
 * SSD1306 monochrome OLED over I2C, matching Python ox64.ssd1306.SSD1306.
 * Functions return 0 on success, or -1 with errno set.
 */

typedef struct {
	int fd;
	int bus;
	int addr;
	int width;
	int height;
	int col_offset;
	uint8_t buffer[128 * 64 / 8];
} ox64_ssd1306_t;

/*
 * Open /dev/i2c-<i2c_bus>, initialize the display, and turn it on.
 * Example: ox64Ssd1306Init(&oled, 2, 0x3c, 128, 64);
 * Width is 64, 96, or 128. Height is 16, 32, 48, or 64.
 * The column offset starts at 0.
 */
int ox64Ssd1306Init(ox64_ssd1306_t *oled, int i2c_bus, int addr,
		    int width, int height);
int ox64Ssd1306Close(ox64_ssd1306_t *oled);

/* Optional column offset for smaller panels. Default is 0. */
int ox64Ssd1306SetColumnOffset(ox64_ssd1306_t *oled, int offset);

void ox64Ssd1306Fill(ox64_ssd1306_t *oled, int value);
void ox64Ssd1306Pixel(ox64_ssd1306_t *oled, int x, int y, int value);
/* Draw text with the 5x7 font. scale is 1..16. color is 0 or 1. */
void ox64Ssd1306Text(ox64_ssd1306_t *oled, const char *text,
		     int x, int y, int scale, int color);
/* Send the buffer. Each I2C write carries at most 128 data bytes. */
int ox64Ssd1306Show(ox64_ssd1306_t *oled);
int ox64Ssd1306Clear(ox64_ssd1306_t *oled);
/* on != 0 turns the display on; on == 0 turns it off. */
int ox64Ssd1306Power(ox64_ssd1306_t *oled, int on);

#endif
