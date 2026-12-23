# I2C2 and SPI1 on the Ox64 (v1.1.0)

v1.1.0 enables two peripheral buses on the 40-pin header, and both were tested on real hardware:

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
