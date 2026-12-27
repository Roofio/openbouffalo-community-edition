#!/usr/bin/env python3
"""Read the ADC on header pin 34 (GPIO18). Input range: 0 to 3.2 V."""
import time
from ox64 import ADC

adc = ADC(34)
try:
    while True:
        print("raw=%4d  voltage=%.3f V" % (adc.read_raw(), adc.read_volts()))
        time.sleep(0.5)
except KeyboardInterrupt:
    adc.deinit()
