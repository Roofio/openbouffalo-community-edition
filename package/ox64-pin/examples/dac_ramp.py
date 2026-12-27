#!/usr/bin/env python3
"""Ramp the DAC on header pin 29 (GPIO11) from 0.2 V to 1.8 V."""
import time
from ox64 import DAC

try:
    with DAC(29) as dac:
        while True:
            for mv in range(200, 1801, 100):
                dac.write_mv(mv)
                print("DAC: %d mV" % mv)
                time.sleep(0.2)
except KeyboardInterrupt:
    pass
