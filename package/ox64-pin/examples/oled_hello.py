#!/usr/bin/env python3
"""Show text on a 128x64 SSD1306 OLED.

Wiring: VCC -> pin 36 (3.3 V), GND -> pin 28,
        SCL -> pin 27 (GPIO6), SDA -> pin 26 (GPIO7).
"""
from ox64 import I2C
from ox64.ssd1306 import SSD1306

with I2C(2, scl=27, sda=26) as i2c:
    found = i2c.scan()
    addresses = [a for a in (0x3C, 0x3D) if a in found]
    if not addresses:
        raise SystemExit("No SSD1306 found at 0x3c or 0x3d on I2C2")
    oled = SSD1306(i2c, addr=addresses[0])
    oled.text("Hello Ox64!", 0, 0, scale=1)
    oled.text("Python SDK", 0, 16, scale=2)
    oled.text("I2C2  SCL 27  SDA 26", 0, 48)
    oled.show()
    print("Displayed text on SSD1306 at 0x%02x" % addresses[0])
