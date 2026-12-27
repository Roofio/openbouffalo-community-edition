#!/usr/bin/env python3
"""Fade an LED on header pin 12 (GPIO20) with PWM channel 0."""
import time
from ox64 import PWM

try:
    with PWM(12, freq=1000) as pwm:
        while True:
            for duty in list(range(0, 101, 5)) + list(range(95, -1, -5)):
                pwm.duty(duty)
                time.sleep(0.03)
except KeyboardInterrupt:
    pass
