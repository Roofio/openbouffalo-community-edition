#!/usr/bin/env python3
"""Scan I2C2: header pin 27 (GPIO6, SCL) and pin 26 (GPIO7, SDA)."""
from ox64 import I2C

with I2C(2, scl=27, sda=26) as i2c:
    found = i2c.scan()
    for addr in found:
        print("Found device at 0x%02x" % addr)
    print("%d device(s) found" % len(found))
