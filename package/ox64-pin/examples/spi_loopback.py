#!/usr/bin/env python3
"""SPI1 loopback: connect header pin 21 (GPIO29, MOSI) to pin 25 (GPIO30, MISO)."""
from ox64 import SPI

message = b"OX64 SPI1 loopback"
with SPI(1, cs=22, mosi=21, miso=25, sclk=24, speed_hz=1_000_000) as spi:
    received = spi.transfer(message)

print("sent:    ", message)
print("received:", received)
if received != message:
    raise SystemExit("FAIL: check the wire between header pins 21 and 25")
print("PASS")
