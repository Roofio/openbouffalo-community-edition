/* Show text on a 128x64 SSD1306 OLED.
 * Wiring: VCC -> pin 36 (3.3 V), GND -> pin 28,
 *         SCL -> pin 27 (GPIO6), SDA -> pin 26 (GPIO7).
 */
#include <ox64_pin.h>
#include <ox64_ssd1306.h>
#include <stdio.h>

int main(void)
{
	ox64_ssd1306_t oled;
	int scl = ox64HeaderPinToGpio(27);
	int sda = ox64HeaderPinToGpio(26);

	if (pinMode(scl, PIN_I2C2) < 0 || pinMode(sda, PIN_I2C2) < 0) {
		perror("I2C2 pins");
		return 1;
	}
	if (ox64Ssd1306Init(&oled, 2, 0x3c, 128, 64) < 0) {
		perror("SSD1306");
		ox64PinEnd();
		return 1;
	}
	ox64Ssd1306Clear(&oled);
	ox64Ssd1306Text(&oled, "Hello Ox64!", 0, 0, 1, 1);
	ox64Ssd1306Text(&oled, "C SDK", 0, 16, 2, 1);
	ox64Ssd1306Text(&oled, "I2C2  SCL 27  SDA 26", 0, 48, 1, 1);
	if (ox64Ssd1306Show(&oled) < 0) {
		perror("SSD1306 show");
		ox64Ssd1306Close(&oled);
		ox64PinEnd();
		return 1;
	}
	printf("Displayed text on SSD1306 at 0x%02x\n", oled.addr);
	ox64Ssd1306Close(&oled);
	ox64PinEnd();
	return 0;
}
