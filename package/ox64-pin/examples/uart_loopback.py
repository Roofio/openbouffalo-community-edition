#!/usr/bin/env python3
"""UART2 loopback: connect header pin 4 (GPIO12, TX) to pin 5 (GPIO13, RX)."""
from ox64 import Pin, UART

message = b"OX64 UART2 loopback\n"
try:
    with UART(2, tx=4, rx=5, baudrate=115200, timeout=1.0) as uart:
        uart.write(message)
        received = uart.read(len(message))
finally:
    for header in (4, 5):
        Pin(header, Pin.IN).deinit()

print("sent:    ", message)
print("received:", received)
if received != message:
    raise SystemExit("FAIL: check the wire between header pins 4 and 5")
print("PASS")
