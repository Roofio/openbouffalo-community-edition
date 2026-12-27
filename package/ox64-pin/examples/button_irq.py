#!/usr/bin/env python3
"""Count presses of a button between header pin 5 (GPIO13) and pin 28 (GND)."""
import time
from ox64 import Pin

last = 0.0
count = 0


def pressed(pin):
    global last, count
    now = time.monotonic()
    if now - last >= 0.2:  # ignore switch bounce
        last = now
        count += 1
        print("Button on header pin %d pressed (%d)" % (pin.pin, count))


try:
    with Pin(5, Pin.IN, Pin.PULL_UP) as button:
        button.irq(pressed, Pin.IRQ_FALLING)
        print("Waiting for button presses; press Ctrl+C to stop.")
        while True:
            time.sleep(1)
except KeyboardInterrupt:
    pass
