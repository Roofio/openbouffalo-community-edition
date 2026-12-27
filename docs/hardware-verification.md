# Ox64 Hardware Verification

Results of the hardware checks for the Ox64 pin and peripheral work, run on a
real Pine64 128Mb Ox64 (BL808). A row is marked **PASS** only if it was run on
the board. Pin numbers are the 40-pin header numbers printed on the Ox64, with
the BL808 GPIO number in parentheses where it helps.

## Test setup

| Item | Details |
|---|---|
| Board | Pine64 128Mb Ox64 (BL808), 40-pin header |
| Image | OpenBouffalo Community Edition, Linux 6.18.71, Buildroot 2025.02 |
| Software | `main` through PR #62 (`7a5ab4c`), with `ox64-pin` and `libox64pin` |
| Console | UART3, `/dev/ttyS0`, header pin 32 (GPIO16, TX) and header pin 31 (GPIO17, RX), 2,000,000 baud |
| I2C device | 4-pin SSD1306 OLED: VCC to header pin 36 (3V3), GND to header pin 28, SCL to header pin 27 (GPIO6), SDA to header pin 26 (GPIO7) |
| Loopback wire | Header pin 4 (GPIO12) to header pin 5 (GPIO13) for UART tests; header pin 21 (GPIO29) to header pin 25 (GPIO30) for SPI1 |

## Results

| Test | Result | Details |
|---|---|---|
| Boot (console, SD card, SPI NOR flash, Wi-Fi `blwnet`, USB-C gadget serial `/dev/ttyGS0`) | PASS | Board boots to the console; SD card, flash and Wi-Fi work as before |
| Reserved console pins: header pin 32 (GPIO16) and header pin 31 (GPIO17) | PASS | `ox64-pin set pin31 in` and `ox64-pin set pin32 in` are refused with `reserved pin`; the console stays up |
| `ox64-pin` boot defaults | PASS | Header pins 27/26 I2C2, 22/21/25/24 SPI1, 12/11/15/14 PWM0, 29/34 ADC, 32/31 console |
| Runtime pin switching | PASS | A pin switched `pwm0` -> `out1` -> `pwm0`, and header pins 27/26 switched `i2c2` -> `i2c3` / `i2c0` / `i2c1` -> `i2c2`; each change took effect |
| I2C2, `/dev/i2c-2`, header pin 27 (GPIO6, SCL) / header pin 26 (GPIO7, SDA) | PASS | SSD1306 detected at `0x3c`, `i2cget` returned `0x47`; text rendered on the OLED over `/dev/i2c-2` |
| I2C3, `/dev/i2c-3`, header pin 27 (GPIO6, SCL) / header pin 26 (GPIO7, SDA) | PASS | SSD1306 detected at `0x3c`, `i2cget` returned `0x47` |
| I2C0, `/dev/i2c-0`, header pin 27 (GPIO6, SCL) / header pin 26 (GPIO7, SDA) | PASS | SSD1306 detected at `0x3c`, `i2cget` returned `0x47` |
| I2C1, `/dev/i2c-1`, header pin 27 (GPIO6, SCL) / header pin 26 (GPIO7, SDA) | PASS | SSD1306 detected at `0x3c`, `i2cget` returned `0x47` |
| SPI1 loopback, `/dev/spidev1.0`, header pin 21 (GPIO29, MOSI) to header pin 25 (GPIO30, MISO) | PASS | Loopback data matched |
| SPI0 loopback, `/dev/spidev0.0` | Not recorded | `/dev/spidev0.0` was present on the board in the PR #56 check; a saved SPI0 loopback result was not found |
| UART2 loopback, `/dev/ttyS1`, header pin 4 (GPIO12) to header pin 5 (GPIO13) | PASS | `b'OX64 UART2'` returned (`tx:10 rx:10`, IRQ 30); no sleeping-function warnings |
| UART1 loopback, `/dev/ttyS2`, header pin 4 (GPIO12) to header pin 5 (GPIO13), `blwnet` loaded | PASS | `b'OX64 UART1'` returned (`tx:10 rx:10`, IRQ 29) |
| UART0 loopback, `/dev/ttyS3`, header pin 4 (GPIO12) to header pin 5 (GPIO13), after `rmmod blwnet` | PASS | After releasing header pins 1 and 2 (`ox64-pin set pin1 in && ox64-pin set pin2 in`), `b'OX64 UART0'` returned, and again after 12 seconds (`b'OX64 UART0 12S'`, IRQ 28), with no M0 interference. `modprobe blwnet` restored `bleth0`/`bleth1` |
| Reboot | PASS | SD card, console and boot defaults return cleanly |
| All 8 PWM outputs (pin, duty and frequency) | Pending | PWM channel 0 on header pin 12 (GPIO20) was checked with an LED in PR #42. The full 8-channel duty and frequency check is still to do |
| ADC on each analog pin at 0 V and 3.0 V | Pending | Header pin 29 (GPIO11) was checked in PR #42. The full 0 V / 3.0 V check on header pin 29 (GPIO11), header pin 34 (GPIO18) and the other analog pins is still to do |
| Optional: GPDAC meter check on header pin 29 (GPIO11) | Pending | Needs a meter on the pin |
| Optional: I2S/PDM with a codec or microphone | Pending | Waiting on audio hardware |
| Optional: moved console on header pins 17 (GPIO24) and 16 (GPIO25) | Not tested | The alternate build was compiled only |

## Kernel log

`dmesg` showed 0 kernel errors (matching `oops`, `bug:`, `watchdog`,
`panic`, `null pointer` or `sleeping`) across these runs.

## Notes

- All four I2C buses were tested on the same header pins 27 and 26, because
  those are the only header pins with onboard 2.2 kOhm pull-ups. Each bus was
  routed there with `ox64-pin`, then header pins 27 and 26 were restored to
  `i2c2`.
- UART0 is used by the `blwnet` Wi-Fi firmware. Before using `/dev/ttyS3`,
  run `rmmod blwnet`, then release header pins 1 and 2 with
  `ox64-pin set pin1 in && ox64-pin set pin2 in`. See
  [Pins and peripherals](pins-and-peripherals.md#uart0-devttys3).

See [Pins and peripherals](pins-and-peripherals.md) for the pin table and
[I2C and SPI](i2c-and-spi.md) for the OLED and SPI loopback examples.
