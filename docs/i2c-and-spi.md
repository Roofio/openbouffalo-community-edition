# I2C and SPI on the Ox64

All four I2C controllers and both SPI controllers are enabled on the 40-pin
header. Pins are selected at runtime with `ox64-pin` or at boot in
`/etc/ox64-pins.conf`.

| Controller | Device | Default pins |
|---|---|---|
| I2C0 | `/dev/i2c-0` | None; select at runtime |
| I2C1 | `/dev/i2c-1` | None; select at runtime |
| I2C2 | `/dev/i2c-2` | Header pin 27 (GPIO6, SCL), header pin 26 (GPIO7, SDA) |
| I2C3 | `/dev/i2c-3` | None; select at runtime |
| SPI0 | `/dev/spidev0.0` | None; select at runtime |
| SPI1 | `/dev/spidev1.0` | Header pins 22 (GPIO28, CS), 21 (GPIO29, MOSI), 25 (GPIO30, MISO), 24 (GPIO31, SCLK) |

All I2C buses run at 100 kHz. Even GPIO numbers are SCL and odd GPIO numbers are
SDA. For SPI, GPIO % 4 determines the signal: 0 = CS, 1 = MOSI, 2 = MISO,
3 = SCLK.

```sh
# I2C0: header pin 4 (GPIO12, SCL), header pin 5 (GPIO13, SDA)
ox64-pin set pin4 i2c0
ox64-pin set pin5 i2c0
i2cdetect -y -r 0

# I2C1: header pin 17 (GPIO24, SCL), header pin 16 (GPIO25, SDA)
ox64-pin set pin17 i2c1
ox64-pin set pin16 i2c1
i2cdetect -y -r 1
```

To use I2C3, release the pins first and use `i2c3` instead. For SPI0, release
header pins 17, 16, 20 and 19 if they are in use, then set them to `spi0`:
header pin 17 (GPIO24, CS), 16 (GPIO25, MOSI), 20 (GPIO26, MISO) and
19 (GPIO27, SCLK). See [Pins and peripherals](pins-and-peripherals.md) for the
full pin table.

The default I2C2 and SPI1 buses were tested on real hardware:

- **I2C2** as `/dev/i2c-2`, tested with an SSD1306 OLED display at address `0x3c`.
- **SPI1** as `/dev/spidev1.0`, tested with a loopback wire between Pin 21 and Pin 25.

Pin numbers are the Ox64 40-pin header pin numbers. Power off the Ox64 before changing wiring.

The image includes `i2c-tools` (`i2cdetect`, `i2cget`, `i2cset`, `i2cdump`, `i2ctransfer`), `spi-tools`, and `python3`.

---

## I2C2 (`/dev/i2c-2`)

| Ox64 pin | Signal | Connect to I2C device |
|---|---|---|
| Pin 27 | `GPIO6` (SCL) | SCL |
| Pin 26 | `GPIO7` (SDA) | SDA |
| Pin 36 | 3V3 OUT | VCC (3.3V devices only) |
| Pin 28 | GND | GND |

Bus speed is 100 kHz.

### Scan the bus

```sh
ls -l /dev/i2c-2
i2cdetect -y -r 2
```

> Use the `-r` option. The BL808 I2C controller does not support the SMBus Quick Write that `i2cdetect` uses by default.

A device shows up as its address in the grid. An SSD1306 OLED usually appears at `3c`.

### Quick SSD1306 OLED test

This turns the display on and lights every pixel, which confirms the OLED responds:

```sh
i2cset -y 2 0x3c 0x00 0xAE 0x8D 0x14 0xA4 0xA6 0xAF 0xA5 i
```

To go back to showing display memory (and clear the all-pixels-on mode):

```sh
i2cset -y 2 0x3c 0x00 0xA4 i
```

If the screen stays dark, check the wiring (SCL and SDA swapped is a common mistake), make sure VCC is on Pin 36 and GND on Pin 28, and run `i2cdetect -y -r 2` again.

---

## SPI1 (`/dev/spidev1.0`)

| Ox64 pin | Signal | Connect to SPI device |
|---|---|---|
| Pin 24 | `GPIO31` (SCLK) | SCLK / CLK |
| Pin 21 | `GPIO29` (MOSI) | MOSI / DIN |
| Pin 25 | `GPIO30` (MISO) | MISO / DOUT |
| Pin 22 | `GPIO28` (CS) | CS |
| Pin 23 | GND | GND |

Power the SPI device from a 3.3V pin such as Pin 36.

Check the device exists:

```sh
ls -l /dev/spidev1.0
```

### Loopback test

1. Connect **Pin 21 (MOSI)** directly to **Pin 25 (MISO)** with one jumper wire.
2. Paste this into the console:

```sh
python3 - <<'EOF'
import ctypes, fcntl, struct
dev = '/dev/spidev1.0'
msg = b'HELLO OX64 SPI1!'
tx = ctypes.create_string_buffer(msg, len(msg))
rx = ctypes.create_string_buffer(len(msg))
xfer = struct.pack('=QQIIHBBBBBB', ctypes.addressof(tx), ctypes.addressof(rx), len(msg), 1000000, 0, 8, 0, 0, 0, 0, 0)
with open(dev, 'wb+', buffering=0) as f:
    fcntl.ioctl(f, 0x40206b00, xfer)
print('DEV:', dev)
print('TX :', msg)
print('RX :', rx.raw)
print('PASS!' if rx.raw == msg else 'FAIL')
EOF
```

3. With the wire in place, `RX` matches `TX` and it prints `PASS!`.
4. Remove the wire and run it again. `RX` becomes all `\xff` bytes, which proves the data really traveled over the wire.

The OLED on I2C2 can stay connected during this test, because the I2C2 and SPI1 pins do not overlap.

To test SPI0, use the SPI0 pins listed above, connect header pin 16 (GPIO25, MOSI) to header pin 20 (GPIO26, MISO), and change `/dev/spidev1.0` to `/dev/spidev0.0` in the script.
