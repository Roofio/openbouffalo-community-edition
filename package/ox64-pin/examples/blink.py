#!/usr/bin/env python3
"""Blink an LED on header pin 12 (GPIO20). Use a series resistor to pin 28 (GND)."""
import time
from ox64 import Pin

try:
    with Pin(12, Pin.OUT) as led:
        while True:
            led.toggle()
            time.sleep(0.5)
except KeyboardInterrupt:
    pass
