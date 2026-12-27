# Ox64 Pin and Peripheral Developer Guide

This guide describes how to use the Pine64 Ox64 (BL808) peripherals from Linux.
All pin numbers are the **40-pin header numbers printed on the Ox64**. The
corresponding BL808 GPIO number is given with each one, because the C library
and some `ox64-pin` commands use GPIO numbers.

The GPIO pins use 3.3 V logic. Do not connect 5 V signals directly to them.
Run the commands on the Ox64 as `root`.

Hardware test results are collected in [Hardware verification](hardware-verification.md).

## 40-pin header

The signal carried by a pin depends on its GPIO number. The I2C column applies
to all four I2C controllers, and the SPI column applies to both SPI controllers.
The PWM column shows the channel number when the pin is set to `pwm0` / `pwm1`.

| Header pin | Signal | Boot default | I2C | SPI | PWM0 / PWM1 | Analog | I2S | PDM |
|---|---|---|---|---|---|---|---|---|
| 1 | GPIO14 | Flashing UART0 TX | SCL | MISO | 2 / 6 | — | DI | — |
| 2 | GPIO15 | Flashing UART0 RX | SDA | SCLK | 3 / 7 | — | DO | — |
| 3 | GND | — | — | — | — | — | — | — |
| 4 | GPIO12 | — | SCL | CS | 0 / 4 | ADC 6 | BCLK | — |
| 5 | GPIO13 | — | SDA | MOSI | 1 / 5 | ADC 7 | FS | — |
| 6 | GPIO41 | — | SDA | MOSI | 1 / 5 | — | FS | — |
| 7 | GPIO40 | — | SCL | CS | 0 / 4 | ADC 5 | BCLK | — |
| 8 | GND | — | — | — | — | — | — | — |
| 9 | GPIO33 | in | SDA | MOSI | 1 / 5 | — | FS | — |
| 10 | GPIO32 | in | SCL | CS | 0 / 4 | — | BCLK | — |
| 11 | GPIO21 | pwm0 | SDA | MOSI | 1 / 5 | — | FS | data 0 |
| 12 | GPIO20 | pwm0 | SCL | CS | 0 / 4 | — | BCLK | clock |
| 13 | GND | — | — | — | — | — | — | — |
| 14 | GPIO23 | pwm0 | SDA | SCLK | 3 / 7 | — | DO | — |
| 15 | GPIO22 | pwm0 | SCL | MISO | 2 / 6 | — | DI | — |
| 16 | GPIO25 | in | SDA | MOSI | 1 / 5 | — | FS | data 1 |
| 17 | GPIO24 | in | SCL | CS | 0 / 4 | — | BCLK | — |
| 18 | GND | — | — | — | — | — | — | — |
| 19 | GPIO27 | in | SDA | SCLK | 3 / 7 | — | DO | data 0 |
| 20 | GPIO26 | in | SCL | MISO | 2 / 6 | — | DI | clock |
| 21 | GPIO29 | spi1 | SDA | MOSI | 1 / 5 | — | FS | — |
| 22 | GPIO28 | spi1 | SCL | CS | 0 / 4 | — | BCLK | — |
| 23 | GND | — | — | — | — | — | — | — |
| 24 | GPIO31 | spi1 | SDA | SCLK | 3 / 7 | — | DO | — |
| 25 | GPIO30 | spi1 | SCL | MISO | 2 / 6 | — | DI | — |
| 26 | GPIO7 | i2c2 | SDA | SCLK | 3 / 7 | — | DO | — |
| 27 | GPIO6 | i2c2 | SCL | MISO | 2 / 6 | ADC 1 | DI | — |
| 28 | GND | — | — | — | — | — | — | — |
| 29 | GPIO11 | analog | SDA | SCLK | 3 / 7 | ADC 3, DAC | DO | — |
| 30 | PU_CHIP (reset) | — | — | — | — | — | — | — |
| 31 | GPIO17 | Console RX (protected) | SDA | MOSI | 1 / 5 | — | FS | clock |
| 32 | GPIO16 | Console TX (protected) | SCL | CS | 0 / 4 | — | BCLK | data 1 |
| 33 | GND | — | — | — | — | — | — | — |
| 34 | GPIO18 | analog | SCL | MISO | 2 / 6 | ADC 9 | DI | data 0 |
| 35 | VREF | — | — | — | — | — | — | — |
| 36 | 3V3 (OUT) | — | — | — | — | — | — | — |
| 37 | 3V3_EN | — | — | — | — | — | — | — |
| 38 | GND | — | — | — | — | — | — | — |
| 39 | VSYS | — | — | — | — | — | — | — |
| 40 | VBUS | — | — | — | — | — | — | — |

Header pins 31 and 32 show the functions supported by the BL808, but by default
they are protected as the Linux console and cannot be changed. See
[Moving the Linux console](#moving-the-linux-console).

GPIO40 and GPIO41 (header pins 7 and 6) are also the 32 kHz crystal pins.

### Protected pins

`ox64-pin` refuses to change these pins:

- **Console:** UART3, by default header pin 32 (GPIO16, TX) and header pin 31
  (GPIO17, RX), `/dev/ttyS0` at 2,000,000 baud. `ox64-pin` reads the active
  console pins from `/proc/device-tree`.
- **microSD:** GPIO0–GPIO5 and GPIO19 (card detect), on the board.
- **SPI NOR flash:** GPIO34–GPIO39, on the board.
- **Unbonded:** GPIO9 and GPIO10.

Header pin 1 (GPIO14) and header pin 2 (GPIO15) are the flashing UART0. The boot
ROM uses them when the board starts in flashing mode. After Linux boots they can
be reassigned, and `ox64-pin` prints a warning when driving them. Do not put them
in `/etc/ox64-pins.conf`.

## ox64-pin command

```sh
ox64-pin                         # show the current function of every pin
ox64-pin --help                  # list commands and modes
ox64-pin set pin4 i2c0           # header pin 4 -> I2C0 SCL
ox64-pin set 12 i2c0             # the same pin, named by GPIO number
ox64-pin set pin4 in             # release the pin to GPIO input
ox64-pin load /etc/ox64-pins.conf
ox64-pin wait pin5 falling 5000  # wait up to 5 seconds for a falling edge
```

A bare number is a **GPIO number**. Prefix a header number with `pin`:
`pin4` is header pin 4, which is GPIO12. The listing printed by `ox64-pin`
shows both numbers.

| Mode | Function |
|---|---|
| `in`, `in-pu`, `in-pd` | GPIO input without pull, with pull-up, or with pull-down |
| `out0`, `out1` | GPIO output, low or high |
| `analog` | ADC input |
| `dac` | DAC output, header pin 29 (GPIO11) only |
| `i2c0`, `i2c1`, `i2c2`, `i2c3` | I2C |
| `spi0`, `spi1` | SPI |
| `uart0-tx`, `uart0-rx`, `uart0-rts`, `uart0-cts` | UART0; replace `0` with `1` or `2` for UART1 or UART2 |
| `pwm0`, `pwm1` | PWM group 0 (channels 0–3) or group 1 (channels 4–7) |
| `i2s`, `pdm` | I2S audio, PDM microphone |
| `emac` | Ethernet RMII |
| `jtag`, `jtag-m0`, `jtag-d0`, `jtag-lp` | Debug interfaces for the M0, D0, or LP core |

`set` and `load` print nothing when they succeed. `wait` prints the GPIO number
and `rising` or `falling`; it exits with status 2 and prints `timeout` if no edge
arrives. The `wait` command switches the pin to an input.

Each pin can carry only one function. To move a signal to another pin, first set
the old pin to `in`. Changes take effect immediately and are not written to
flash. A reboot restores the settings in `/etc/ox64-pins.conf`.

Common errors:

| Error | Meaning |
|---|---|
| reserved pin | The pin is protected, as listed above |
| held by a Linux driver or another program | Another program has requested the GPIO line |
| signal in use on another pin | Another pin already carries that signal; set it to `in` first |
| no Linux driver for that controller | The kernel does not have that peripheral enabled |
| Operation not supported | The pin does not support the requested function |

## Boot configuration: /etc/ox64-pins.conf

`/etc/init.d/S02ox64-pins` applies `/etc/ox64-pins.conf` early during boot.
Each line contains a pin and a mode, using the same syntax as `ox64-pin set`.
Blank lines are ignored, and `#` starts a comment. Lines are applied from top to
bottom, so release a pin before assigning its signal to another pin.

```sh
# I2C2 on header pin 27 (GPIO6, SCL) and header pin 26 (GPIO7, SDA)
pin27 i2c2
pin26 i2c2

# PDM microphone: header pin 20 (GPIO26, clock), header pin 19 (GPIO27, data)
pin20 pdm
pin19 pdm
```

Apply an edited file without rebooting:

```sh
ox64-pin load /etc/ox64-pins.conf
```

Loading a file applies only the lines in it; it does not reset pins that were
removed. If a line fails, the remaining lines are still applied and the command
returns a nonzero status. The file shipped in the image is
[`package/ox64-pin/src/ox64-pins.conf`](../package/ox64-pin/src/ox64-pins.conf)
and contains commented examples for the optional peripherals.

## libox64pin C API

For Python and the additional C functions for PWM, ADC, and DAC, see the
[Python and C SDK](python-and-c-sdk.md).

The header is
[`package/ox64-pin/src/ox64_pin.h`](../package/ox64-pin/src/ox64_pin.h).
Buildroot installs it, `libox64pin.a`, `libox64pin.so`, and
`ox64-pin.pc` into the staging directory. The library requires root access.

**Every pin argument in the C API is a BL808 GPIO number.**

| Function | Description |
|---|---|
| `ox64PinBegin()` | Open the GPIO chip and map the pin control registers. Safe to call more than once; the other functions call it automatically. |
| `ox64PinEnd()` | Stop interrupts, release GPIO lines, and close the library. Pin functions remain as set. |
| `pinMode(gpio, mode)` | Set a pin mode. |
| `digitalWrite(gpio, value)` | Write 0 or nonzero to a pin that this program set to `OUTPUT`. |
| `digitalRead(gpio)` | Read 0 or 1 from a GPIO line held by this program. |
| `ox64PinFunction(gpio, &uart_sig)` | Return the hardware function number. If the function is 7 (UART), `uart_sig` receives the UART signal number; otherwise it receives -1. Pass `NULL` if not needed. |
| `attachInterrupt(gpio, callback, edge, arg)` | Make the pin an input and call `callback(gpio, edge, arg)` on each edge. |
| `detachInterrupt(gpio)` | Remove the interrupt from a pin. |
| `ox64WaitForEdge(gpio, edge, timeout_ms)` | Make the pin an input and wait for one edge. Returns `RISING` or `FALLING`, 0 on timeout, or -1. A negative timeout waits forever. |

Functions return 0 (or the value read) on success and -1 on failure, with
`errno` set: `EINVAL` for an invalid argument, `EPERM` for a protected pin,
`EBUSY` if the pin is held by something else, `ENOTSUP` if the pin lacks that
function, `ENODEV` if the controller is unavailable, and `EADDRINUSE` if another
pin already carries the signal.

Modes are `INPUT`, `OUTPUT`, `INPUT_PULLUP`, `INPUT_PULLDOWN`, `PIN_ANALOG`,
`PIN_DAC`, `PIN_I2C0`–`PIN_I2C3`, `PIN_SPI0`, `PIN_SPI1`, `PIN_PWM0`, `PIN_PWM1`,
`PIN_I2S`, `PIN_PDM`, `PIN_EMAC`, `PIN_JTAG_M0`, `PIN_JTAG_D0`, `PIN_JTAG_LP`,
and `PIN_UARTn_TX`, `PIN_UARTn_RX`, `PIN_UARTn_RTS`, `PIN_UARTn_CTS` for
`n` = 0, 1, 2. `PIN_SDH`, `PIN_FLASH`, `PIN_CAM`, and `PIN_MM_UART` exist in the
header but are not selectable.

Edges are `RISING`, `FALLING`, and `CHANGE`. Callbacks run in a library thread.
`pinMode()`, `digitalWrite()`, and `digitalRead()` are not safe to call from
several threads or processes at the same time. Changing a pin to another mode,
attaching an interrupt, or waiting for an edge on header pin 29 (GPIO11) turns
the DAC off.

Example: set header pin 5 (GPIO13) high and read it back.

```c
#include <stdio.h>
#include <ox64_pin.h>

int main(void)
{
	const int gpio = 13; /* header pin 5 */

	if (ox64PinBegin() < 0 ||
	    pinMode(gpio, OUTPUT) < 0 ||
	    digitalWrite(gpio, 1) < 0) {
		perror("ox64 pin");
		return 1;
	}
	printf("header pin 5 = %d\n", digitalRead(gpio));
	digitalWrite(gpio, 0);
	ox64PinEnd();
	return 0;
}
```

Build on the build machine, using the Buildroot output directory:

```sh
OUT=/path/to/buildroot/output
$OUT/host/bin/riscv64-unknown-linux-gnu-gcc example.c -o example -lox64pin -pthread
```

## I2C0–I2C3

All four controllers run at 100 kHz. Even GPIO numbers are SCL and odd GPIO
numbers are SDA. Selecting I2C enables the internal pull-ups; external pull-ups
to 3.3 V are still recommended for longer wires.

| Controller | Device | Example SCL | Example SDA |
|---|---|---|---|
| I2C0 | `/dev/i2c-0` | Header pin 4 (GPIO12) | Header pin 5 (GPIO13) |
| I2C1 | `/dev/i2c-1` | Header pin 17 (GPIO24) | Header pin 16 (GPIO25) |
| I2C2 (boot default) | `/dev/i2c-2` | Header pin 27 (GPIO6) | Header pin 26 (GPIO7) |
| I2C3 | `/dev/i2c-3` | Header pin 17 (GPIO24) | Header pin 16 (GPIO25) |

```sh
ox64-pin set pin4 i2c0
ox64-pin set pin5 i2c0
i2cdetect -y -r 0
```

Use `i2cdetect -r`, because these controllers do not support SMBus Quick Write.
Do not connect SCL and SDA together. See [I2C and SPI](i2c-and-spi.md) for an
OLED example.

## SPI0 and SPI1

Both controllers are exposed through spidev, with a maximum clock of 20 MHz.
The signal is determined by GPIO number modulo 4: 0 = CS, 1 = MOSI, 2 = MISO,
3 = SCLK.

| Signal | SPI1, `/dev/spidev1.0` (boot default) | SPI0, `/dev/spidev0.0` (example) |
|---|---|---|
| CS | Header pin 22 (GPIO28) | Header pin 17 (GPIO24) |
| MOSI | Header pin 21 (GPIO29) | Header pin 16 (GPIO25) |
| MISO | Header pin 25 (GPIO30) | Header pin 20 (GPIO26) |
| SCLK | Header pin 24 (GPIO31) | Header pin 19 (GPIO27) |

```sh
ox64-pin set pin17 spi0
ox64-pin set pin16 spi0
ox64-pin set pin20 spi0
ox64-pin set pin19 spi0
```

The chip selects are the controllers' hardware chip selects. If a message with
several transfers needs chip select held throughout, drive a separate GPIO as
chip select. A loopback test is in [I2C and SPI](i2c-and-spi.md); change
`/dev/spidev1.0` to `/dev/spidev0.0` to test SPI0.

## UART0, UART1 and UART2

UART signals can be routed to any available GPIO pin. Note that the Linux device
numbers differ from the BL808 UART numbers.

| BL808 UART | Linux device | Use |
|---|---|---|
| UART3 | `/dev/ttyS0` | Linux console, 2,000,000 baud, header pins 32 and 31 by default |
| UART2 | `/dev/ttyS1` | General purpose |
| UART1 | `/dev/ttyS2` | General purpose |
| UART0 | `/dev/ttyS3` | General purpose after boot; also boot ROM flashing and early M0 log on header pins 1 and 2 |

```sh
ox64-pin set pin17 uart1-tx    # header pin 17 (GPIO24)
ox64-pin set pin16 uart1-rx    # header pin 16 (GPIO25)
stty -F /dev/ttyS2 115200 cs8 -cstopb -parenb -crtscts

ox64-pin set pin4 uart2-tx     # header pin 4 (GPIO12)
ox64-pin set pin5 uart2-rx     # header pin 5 (GPIO13)
stty -F /dev/ttyS1 115200 cs8 -cstopb -parenb -crtscts
```

For hardware flow control, also route `uart1-rts` and `uart1-cts` (or the UART2
equivalents) and run `stty -F /dev/ttyS2 crtscts`. Connect the Ox64 TX to the
other device's RX, and the Ox64 RX to the other device's TX.

Two pins whose GPIO numbers differ by a multiple of 12 share one UART routing
slot and cannot both be UARTs at the same time. Header pin 20 (GPIO26) and
header pin 19 (GPIO27) share slots with the flashing pins, header pins 1 and 2.
Using either as a UART moves the corresponding flashing pin off UART0 until it is
routed again.

### UART0 (`/dev/ttyS3`)

UART0 has no pins assigned in the Linux device tree. The M0 bootloader prints its
boot log on header pin 1 (GPIO14, TX) and header pin 2 (GPIO15, RX), then releases
UART0 and leaves those two pins as inputs with pull-ups before starting D0.
Linux can then use UART0 on any free pins:

```sh
rmmod blwnet                  # free UART0 from the M0 Wi-Fi firmware (see below)
ox64-pin set pin1 in          # header pin 1 (GPIO14), left muxed to UART0 by blwnet
ox64-pin set pin2 in          # header pin 2 (GPIO15), left muxed to UART0 by blwnet
ox64-pin set pin4 in
ox64-pin set pin5 in
ox64-pin set pin4 uart0-tx     # header pin 4 (GPIO12)
ox64-pin set pin5 uart0-rx     # header pin 5 (GPIO13)
stty -F /dev/ttyS3 115200 cs8 -cstopb -parenb -crtscts
```

For hardware flow control, route `uart0-rts` and `uart0-cts` and run
`stty -F /dev/ttyS3 crtscts`. UART0 can also be routed back to header pins 1 and 2
after Linux has booted:

```sh
ox64-pin set pin1 uart0-tx     # header pin 1 (GPIO14)
ox64-pin set pin2 uart0-rx     # header pin 2 (GPIO15)
```

These changes only affect runtime registers. Holding **BOOT** while powering on
still starts the boot ROM, which always uses header pins 1 and 2 for
[serial flashing](flashing.md). Remove any loopback wire or other device from
those pins before connecting a flashing adapter.

To keep the M0 debug log running after boot, enable
`BR2_OX64_KEEP_M0_UART0_LOG` in Buildroot and reflash
`m0_lowload_bl808_m0.bin`. Do not use `/dev/ttyS3` with that option enabled.

The `blwnet` Wi-Fi driver auto-loads at boot and replaces the M0 bootloader with
the closed-source Wi-Fi firmware (`bl808-m0-fh.bin`), which reclaims UART0
(`0x2000a000`, IRQ 28) and header pins 1 and 2 (GPIO14/15). Run `rmmod blwnet`
to halt the M0 Wi-Fi firmware before using `/dev/ttyS3` (and `modprobe blwnet`
to restore Wi-Fi). `blwnet` leaves header pins 1 and 2 muxed to UART0, so after
`rmmod blwnet` release them with `ox64-pin set pin1 in && ox64-pin set pin2 in`
before routing `uart0-tx`/`uart0-rx` to other header pins. If you need a serial
port while Wi-Fi is loaded, use UART1
(`/dev/ttyS2`) or UART2 (`/dev/ttyS1`).

## Moving the Linux console

The Linux console is always `/dev/ttyS0` (BL808 UART3) at 2,000,000 baud, 8N1.
By default it uses header pin 32 (GPIO16, TX) and header pin 31 (GPIO17, RX).
UART3 uses function 21: TX pins have GPIO % 4 == 0 and RX pins have
GPIO % 4 == 1. Any TX pin below can be combined with any RX pin.

| TX header pin | TX GPIO | RX header pin | RX GPIO |
|---|---|---|---|
| 4 | 12 | 5 | 13 |
| 32 (default) | 16 | 31 (default) | 17 |
| 12 | 20 | 11 | 21 |
| 17 | 24 | 16 | 25 |
| 22 | 28 | 21 | 29 |
| 10 | 32 | 9 | 33 |
| 7 | 40 | 6 | 41 |

Header pins 1 and 2 (GPIO14/15) cannot be UART3 TX/RX. Header pins 7 and 6 are
also the 32 kHz crystal pins.

Set the GPIO numbers in the Buildroot `.config`, for example to use header pins
4 and 5:

```
BR2_OX64_CONSOLE_TX=12
BR2_OX64_CONSOLE_RX=13
```

The same options are in `make menuconfig`. Then rebuild the affected stages:

```sh
make linux-rebuild uboot-rebuild oblfr-rebuild
make
```

The build updates the D0 bootloader, the U-Boot device tree, the Linux device
tree, and the optional U-Boot debug UART. OpenSBI uses the device tree supplied
with U-Boot and does not change pins. M0 uses UART0 and is not affected.

Flash both `d0_lowload_bl808_d0.bin` (MCU tab, `0x58100000`) and
`bl808-firmware.bin` (IOT tab, `0x800000`), and write the new SD card image.
See [Flashing](flashing.md). Power off the board before moving the console
adapter to the new pins.

The new console pins are reserved in the Linux device tree and protected by
`ox64-pin`. The build comments out any lines for those pins in the installed
`/etc/ox64-pins.conf`, marking them `# Console:`. If the console is no longer on
header pins 32 and 31, those pins become ordinary pins that `ox64-pin` can use.
To return to the default, set the options back to 16 and 17 and repeat the build
and flashing steps.

## GPADC analog input

The GPADC is a 12-bit ADC with a nominal input range of 0–3.2 V. Find its IIO
directory by name, because device numbers can change:

```sh
for d in /sys/bus/iio/devices/iio:device*; do echo "$d $(cat $d/name)"; done
```

| Header pin | GPIO | ADC channel |
|---|---|---|
| 4 | GPIO12 | 6 |
| 5 | GPIO13 | 7 |
| 7 | GPIO40 | 5 |
| 27 | GPIO6 | 1 |
| 29 | GPIO11 | 3 (shared with GPDAC) |
| 34 | GPIO18 | 9 (boot default) |

```sh
ox64-pin set pin34 analog
for d in /sys/bus/iio/devices/iio:device*; do
  [ "$(cat $d/name)" = bl808-gpadc ] && ADC=$d
done
cat $ADC/in_voltage9_raw
awk -v r="$(cat $ADC/in_voltage9_raw)" -v s="$(cat $ADC/in_voltage_scale)" \
  'BEGIN { printf "%.1f mV\n", r * s }'
```

The voltage in millivolts is `raw * 3200 / 4096`.

## GPDAC analog output

The BL808 has a 10-bit GPDAC. Only channel A, on **header pin 29 (GPIO11)**, is
available on the Ox64. Channel B is on GPIO4, which the microSD card uses.

The output range is 0.2 V to 1.8 V:

```text
voltage (mV) = 200 + raw * 1600 / 1023
```

The DAC is off after boot. Header pin 29 starts as an analog input, and the first
write to the DAC turns the output on.

```sh
ox64-pin set pin29 dac
for d in /sys/bus/iio/devices/iio:device*; do
  [ "$(cat $d/name)" = bl808-gpdac ] && DAC=$d
done
echo 512 > $DAC/out_voltage0_raw     # about 1.0 V
cat $DAC/out_voltage0_raw
echo 1 > $DAC/out_voltage0_powerdown # turn the output off
ox64-pin set pin29 analog            # use header pin 29 as ADC input again
```

| Attribute | Meaning |
|---|---|
| `out_voltage0_raw` | Output code, 0–1023. Writing a value enables the output. |
| `out_voltage0_scale`, `out_voltage0_offset` | Conversion to millivolts: `(raw + offset) * scale` |
| `out_voltage0_powerdown` | 1 when the output is off, 0 when it is on |

Writing to the DAC fails with `Device or resource busy` if header pin 29 is not
in analog mode. Both `dac` and `analog` select the same hardware pin function,
so `ox64-pin` lists the pin as `analog` in either case. The DAC is intended for
high-impedance loads; use a buffer amplifier to drive a heavier load.

### GPDAC to GPADC loopback

Connect one jumper wire from **header pin 29 (GPIO11, DAC)** to
**header pin 34 (GPIO18, ADC channel 9)**, then run:

```sh
ox64-pin set pin29 dac
ox64-pin set pin34 analog
python3 - <<'EOF'
import glob, os, time

dev = {}
for d in glob.glob('/sys/bus/iio/devices/iio:device*'):
    with open(os.path.join(d, 'name')) as f:
        dev[f.read().strip()] = d
dac, adc = dev['bl808-gpdac'], dev['bl808-gpadc']

def write(path, value):
    with open(path, 'w') as f:
        f.write(str(value))

ok = True
try:
    for code in (0, 256, 512, 768, 1023):
        write(os.path.join(dac, 'out_voltage0_raw'), code)
        time.sleep(0.1)
        with open(os.path.join(adc, 'in_voltage9_raw')) as f:
            mv = int(f.read()) * 3200 / 4096
        expected = 200 + code * 1600 / 1023
        good = abs(mv - expected) <= 150
        ok = ok and good
        print(f'code {code:4d}: expected {expected:6.1f} mV, read {mv:6.1f} mV',
              'OK' if good else 'FAIL')
finally:
    write(os.path.join(dac, 'out_voltage0_powerdown'), 1)
print('PASS' if ok else 'FAIL')
EOF
```

## PWM

The PWM controller has eight channels in two groups. Channels 0–3 belong to
`pwm0`, and channels 4–7 belong to `pwm1`. All channels in one group run at the
same period. Header pins 12, 11, 15, and 14 (GPIO20–GPIO23) are PWM channels
0–3 by default.

```sh
ox64-pin set pin12 pwm0
P=/sys/class/pwm/pwmchip0
echo 0 > $P/export
echo 1000000 > $P/pwm0/period       # 1 ms, 1 kHz
echo 250000 > $P/pwm0/duty_cycle    # 25%
echo 1 > $P/pwm0/enable
echo 0 > $P/pwm0/enable             # stop
echo 0 > $P/unexport
```

Period and duty cycle are in nanoseconds. If the chip is not `pwmchip0`, check
`ls /sys/class/pwm`. To change the period of a group, disable the other channels
in that group first.

## I2S audio

The Ox64 is the I2S controller: it generates the bit clock and frame sync. The
driver uses standard I2S with 16-bit samples and interrupt-driven transfers.
Playback and capture support mono and stereo at 8000, 16000, 32000, 48000, and
96000 Hz. Simultaneous playback and capture must use the same sample rate.
The driver does not output a separate master clock (MCLK), so use a device that
works without MCLK or generates its own.

| Signal | GPIO rule | Example header pin | Connect to |
|---|---|---|---|
| BCLK | GPIO % 4 = 0 | 17 (GPIO24) | BCLK / SCK of the audio device |
| FS | GPIO % 4 = 1 | 16 (GPIO25) | WS / LRCLK / LRC |
| DI (into Ox64) | GPIO % 4 = 2 | 20 (GPIO26) | Data output of a microphone or ADC |
| DO (from Ox64) | GPIO % 4 = 3 | 19 (GPIO27) | Data input of an amplifier or DAC |

```sh
ox64-pin set pin17 i2s
ox64-pin set pin16 i2s
ox64-pin set pin20 i2s
ox64-pin set pin19 i2s

aplay -l
arecord -l
speaker-test -D hw:CARD=Ox64I2S,DEV=0 -c 2 -r 48000 -F S16_LE -t sine -l 1
arecord -D hw:CARD=Ox64I2S,DEV=0 -f S16_LE -c 2 -r 48000 -d 3 /tmp/i2s.wav
aplay -D hw:CARD=Ox64I2S,DEV=0 /tmp/i2s.wav
```

Route only the data pins you need. Use the card names `Ox64I2S` and `Ox64PDM`
rather than card numbers, since numbering depends on probe order. For other
sample formats or rates, use `plughw:CARD=Ox64I2S,DEV=0`, which lets ALSA
convert the audio.

To test without an audio device, connect **header pin 19 (GPIO27, DO)** to
**header pin 20 (GPIO26, DI)** with one jumper wire:

```sh
arecord -D hw:CARD=Ox64I2S,DEV=0 -f S16_LE -c 2 -r 48000 -d 3 /tmp/loop.wav &
speaker-test -D hw:CARD=Ox64I2S,DEV=0 -c 2 -r 48000 -F S16_LE -t sine -l 1
wait
```

The recording should contain the tone. Remove the wire before connecting an
external device to those pins.

## PDM microphone

The PDM controller records from digital PDM microphones. It supports mono and
stereo 16-bit capture at 8000, 16000, 32000, and 48000 Hz. Mono uses the PDM_0
data input. Two microphones can share one PDM_0 data line, one driving each
clock edge; set one microphone's L/R select pin to ground and the other to
3.3 V, then record in stereo.

| Header pin | GPIO | PDM signal |
|---|---|---|
| 11 | GPIO21 | PDM_0 data |
| 12 | GPIO20 | PDM clock |
| 16 | GPIO25 | PDM_1 data (not used by the driver) |
| 19 | GPIO27 | PDM_0 data |
| 20 | GPIO26 | PDM clock |
| 34 | GPIO18 | PDM_0 data |

```sh
ox64-pin set pin20 pdm
ox64-pin set pin19 pdm
arecord -D hw:CARD=Ox64PDM,DEV=0 -f S16_LE -c 1 -r 16000 -d 3 /tmp/pdm.wav
aplay -D hw:CARD=Ox64I2S,DEV=0 /tmp/pdm.wav
```

Only one pin can be selected for each PDM data input at a time.

The ALSA tools are included by both `pine64_ox64_defconfig` and
`pine64_ox64_full_defconfig`.

## Ethernet (EMAC)

The 10/100 Ethernet controller (`eth0`) needs an external RMII PHY, such as a
LAN8720, that supplies the 50 MHz reference clock. Ethernet uses GPIO24–GPIO33,
which overlap SPI1. `eth0` stays down at boot and no pins are assigned to it.

| Header pin | GPIO | RMII signal | LAN8720 |
|---|---|---|---|
| 17 | GPIO24 | REF_CLK | nINT/RETCLK |
| 16 | GPIO25 | TXD0 | TX0 |
| 20 | GPIO26 | TXD1 | TX1 |
| 19 | GPIO27 | RXD0 | RX0 |
| 22 | GPIO28 | RXD1 | RX1 |
| 21 | GPIO29 | RXERR | — |
| 25 | GPIO30 | TX_EN | TX-EN |
| 24 | GPIO31 | RX_DV | CRS |
| 10 | GPIO32 | MDC | MDC |
| 9 | GPIO33 | MDIO | MDIO |

```sh
for p in 17 16 20 19 22 21 25 24 10 9; do ox64-pin set pin$p emac; done
ip link set eth0 up
udhcpc -i eth0
```

To enable Ethernet at every boot, uncomment the Ethernet block in
`/etc/ox64-pins.conf` and comment out the default lines that use the same pins.
Ethernet has not yet been tested with a PHY on hardware.

## USB

The USB-C port operates as a USB device and provides a serial login console on
`/dev/ttyGS0`. Connect it to a computer with a USB-C data cable and open the
resulting serial port at 115200 baud. The micro-USB port is for power only.
USB uses dedicated pins and does not need `ox64-pin`. USB host mode is not
enabled in this image.

## Adding or changing a driver

Kernel changes are stored as numbered patches in
`board/pine64/ox64/patches/linux/`. The Ox64 device tree is
`arch/riscv/boot/dts/bouffalolab/bl808-pine64-ox64.dts` in the patched kernel.
Kernel options are in `board/pine64/ox64/linux_defconfig`, and user-space
packages are in `configs/pine64_ox64_defconfig` and
`configs/pine64_ox64_full_defconfig`.

Runtime-selectable peripherals should not have a fixed `pinctrl-0` in the
device tree; leave pin selection to `ox64-pin`. Buildroot applies kernel patches
only when it extracts the kernel, so after changing a patch run
`make linux-dirclean` and rebuild. See the [README](../README.md) for build
instructions. Test changes on an Ox64 before merging them.
