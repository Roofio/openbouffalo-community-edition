# Flashing the Ox64 (v1.1.0)

You flash two things:

1. The **SPI NOR flash** on the board (boot firmware), using Bouffalo Lab DevCube over the flashing UART (Pin 1, Pin 2, Pin 3).
2. The **microSD card** (Linux kernel and root filesystem).

If you have not wired your UART adapter yet, start with [Getting Started](getting-started.md).

## 1. Download DevCube 1.8.3

You **must** use **Bouffalo Lab DevCube 1.8.3**. Versions 1.8.4 and newer fail on the BL808.

- Mirror: [BouffaloLabDevCube-v1.8.3.zip](https://pub.rwx.im/~mk/bouffalolab/BouffaloLabDevCube-v1.8.3.zip)

Unzip it and run `BLDevCube.exe` (Windows).

## 2. Download the v1.1.0 release files

From the [v1.1.0 release](https://github.com/Roofio/openbouffalo-community-edition/releases/tag/v1.1.0):

| File | What it is | Where it goes |
|---|---|---|
| `m0_lowload_bl808_m0.bin` | M0 core firmware | SPI NOR flash, MCU tab |
| `d0_lowload_bl808_d0.bin` | D0 bootloader | SPI NOR flash, MCU tab |
| `bl808-firmware.bin` | OpenSBI + U-Boot | SPI NOR flash, IOT tab |
| `sdcard-ox64-128m.img.xz` | Compressed microSD image | microSD card |
| `ox64-picoprobe.uf2` | UART adapter firmware for Pico / RP2040 | Pico `RPI-RP2` drive |
| `SHA256SUMS.txt` | Checksums | Verify your downloads |

## 3. Flash the SPI NOR flash

1. Wire the adapter to the **flashing** pins: Pin 1, Pin 2, Pin 3.
2. Hold the **BOOT** button on the Ox64 while plugging in USB power, then release **BOOT**.
3. In DevCube, select chip type **BL808** and open the **MCU** tab:
   - Select your COM port and set the baud rate to `2000000` (use `230400` if your adapter drops data).
   - Set **Boot Source** to **`Flash`**. If it stays on `UART/USB`, you will get `FL0211` errors.
   - **M0** (`Group0`), Image Addr **`0x58000000`**: select `m0_lowload_bl808_m0.bin`.
   - **D0** (`Group0`), Image Addr **`0x58100000`**: select `d0_lowload_bl808_d0.bin`.
   - Click **Create & Download** and wait for `[All Success]`.
4. Switch to the **IOT** tab. The board must still be in BOOT mode; if it times out, unplug power and plug it back in while holding BOOT.
   - Enable **Single Download**, set Address to **`0x800000`**, and select `bl808-firmware.bin`.
   - Click **Create & Download** and wait for `[All Success]`.

You only need to flash the SPI NOR once. Later updates usually only replace files on the microSD card.

## 4. Write the microSD card

Write `sdcard-ox64-128m.img.xz` to the microSD card with [balenaEtcher](https://etcher.balena.io/) or [Rufus](https://rufus.ie/). Both accept `.xz` files directly.

On Linux or macOS:

```sh
xzcat sdcard-ox64-128m.img.xz | sudo dd of=/dev/sdX bs=4M status=progress conv=fsync
```

Replace `/dev/sdX` with your microSD card. **Double-check the device name**, because `dd` overwrites whatever you point it at.

## 5. First boot

1. Insert the microSD card into the Ox64.
2. Move the UART wires to the **Linux console** pins: Pin 32 (TX) to adapter RX, Pin 31 (RX) to adapter TX, Pin 33 to GND.
3. Open a serial terminal at **2,000,000 baud, 8N1, flow control none**:
   - Windows: PuTTY, Connection type **Serial**, Speed `2000000`.
   - Linux: `picocom -b 2000000 /dev/ttyACM0`
4. Power on the Ox64 **without** holding BOOT.

### First boot checklist

- [ ] Boot messages scroll by (U-Boot, then Linux).
- [ ] A login prompt appears. The first boot grows the root filesystem, so it can take a little longer.
- [ ] Log in as `root` (no password).
- [ ] `uname -r` prints `6.5.11`.
- [ ] `ls /dev/i2c-2 /dev/spidev1.0` lists both devices.

If you see nothing at all, check that TX and RX are crossed and that the terminal is set to 2,000,000 baud.

Next: [Connect to Wi-Fi](wifi.md).
