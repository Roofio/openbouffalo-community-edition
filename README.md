# OpenBouffalo Community Edition (BL808 / Pine64 Ox64)

> **Note:** This repository is a community-maintained fork of [openbouffalo/buildroot_bouffalo](https://github.com/openbouffalo/buildroot_bouffalo), which has not merged updates since November 2023. Our goal is to keep the Buildroot overlay working, test and merge community fixes (SD card stability, Wi-Fi, I2C/SPI, and clearer flashing docs), and provide tested, beginner-friendly instructions for BL808 boards like the Pine64 Ox64.

---

## Hardware & Requirements (Pine64 Ox64)

Before flashing, note a few hardware quirks that trip up most first-time setups:

- **Neither USB port provides serial or flashing.** The micro-USB port is power-only (5V), and the USB-C port is power + OTG (disabled by default in Linux). You need a **3.3V USB-to-UART adapter**.
- **2,000,000 baud serial console:** The default Linux console runs at `2000000` baud (8N1, no flow control). Many cheap adapters fail or garble output at this speed:
  - **Known working:** Raspberry Pi Pico / Waveshare RP2040-Zero running UART bridge firmware (e.g. `picoprobe`), or an STM32 Bluepill Serial Monster.
  - **Known problematic:** FT232RL (often fails to flash) and CP2102 (garbles output at 2,000,000 baud).
- **Power:** Use a solid 5V power supply (wall charger or powered hub) when booting from microSD.

### Pinout Quick Reference (Ox64)

Always cross **TX <-> RX** and connect **GND** between your 3.3V UART adapter and the Ox64:

| Mode | Ox64 Pin | Function | Connect to UART Adapter |
|---|---|---|---|
| **Flashing** (hold `BOOT` on power-up) | Pin 1 (`GPIO14`) | `UART0_TX` | Adapter **RX** |
| **Flashing** | Pin 2 (`GPIO15`) | `UART0_RX` | Adapter **TX** |
| **Flashing** | Pin 3 | `GND` | Adapter **GND** |
| **Linux Console** (`2000000` baud) | Pin 32 (`GPIO16`) | `TXD` | Adapter **RX** |
| **Linux Console** | Pin 31 (`GPIO17`) | `RXD` | Adapter **TX** |
| **Linux Console** | Pin 33 | `GND` | Adapter **GND** |

---

## Flashing Instructions

### 1. Download DevCube 1.8.3

You **must** use **Bouffalo Lab DevCube 1.8.3** (versions 1.8.4 and newer fail on BL808):

- Working mirror: [BouffaloLabDevCube-v1.8.3.zip](https://pub.rwx.im/~mk/bouffalolab/BouffaloLabDevCube-v1.8.3.zip)

### 2. Download an Image

Grab the release archive for your board (`bl808-linux-pine64_ox64_full_defconfig.tar.gz` for the full image, or `bl808-linux-pine64_ox64_defconfig.tar.gz` for minimal). Inside `firmware/` you will find:

- `m0_lowload_bl808_m0.bin` — M0 core firmware (forwards peripheral interrupts to D0)
- `d0_lowload_bl808_d0.bin` — D0 stage bootloader
- `bl808-firmware.bin` — OpenSBI + U-Boot + U-Boot DTB
- `sdcard-pine64_ox64_*.img.xz` — Compressed microSD card image (1 GB swap partition + rootfs that auto-resizes on first boot)

### 3. Flash SPI NOR Flash (M0, D0, and U-Boot)

1. Wire your 3.3V UART adapter to the **Flashing** pins (Pins 1, 2, 3).
2. Hold the **BOOT** button on the Ox64 while plugging in USB power, then release **BOOT**.
3. Open **DevCube 1.8.3**, select **BL808**, and open the **MCU** tab:
   - Select your COM/serial port and set baud rate to `2000000` (or `230400` if your adapter drops frames).
   - Set **Boot Source** to **`Flash`** (leaving it on `UART/USB` will cause `FL0211` errors).
   - **M0** (`Group0`), Image Addr **`0x58000000`**: select `m0_lowload_bl808_m0.bin`.
   - **D0** (`Group0`), Image Addr **`0x58100000`**: select `d0_lowload_bl808_d0.bin`.
   - Click **Create & Download** and wait for `[All Success]`.
4. Switch to the **IOT** tab (still in BOOT mode—if it times out, power-cycle while holding BOOT again):
   - Enable **Single Download**, set Address to **`0x800000`**, and select `bl808-firmware.bin`.
   - Click **Create & Download** and wait for `[All Success]`.

### 4. Flash the microSD Card & Boot

1. Flash `sdcard-pine64_ox64_*.img.xz` to a microSD card using [balenaEtcher](https://etcher.balena.io/), Rufus, or `xzcat sdcard-*.img.xz | sudo dd of=/dev/sdX bs=4M status=progress conv=fsync`.
2. Insert the microSD card into the Ox64.
3. Move your UART wires to the **Linux Console** pins (Pins 31, 32, 33).
4. Open a serial terminal at **`2000000` baud, 8N1, Flow control: None** (e.g., PuTTY set to **Serial**, `picocom -b 2000000 /dev/ttyACM0`, or `screen`).
5. Power on the Ox64 (without holding BOOT). Log in as `root` (no password).

---

## Building from Source

> **Important:** Buildroot **must** be pinned to **`2022.11.1`** (latest Buildroot `master` will not build this overlay). On Windows, build inside WSL2 (e.g., `Ubuntu-24.04`) on the Linux filesystem (`~/...`), not `/mnt/c/`.

```bash
mkdir -p ~/ox64 && cd ~/ox64
git clone -b 2022.11.1 --depth 1 https://github.com/buildroot/buildroot.git
git clone https://github.com/Roofio/openbouffalo-community-edition.git
export BR_BOUFFALO_OVERLAY_PATH=$(pwd)/openbouffalo-community-edition
cd buildroot
make BR2_EXTERNAL=$BR_BOUFFALO_OVERLAY_PATH pine64_ox64_full_defconfig
make -j$(nproc)
```

For the minimal image, use `pine64_ox64_defconfig` instead of `pine64_ox64_full_defconfig`.

---

## Compiling Applications for BL808

Buildroot generates an SDK tarball containing the cross-compiler and sysroot for the target board. See the [Buildroot external toolchain documentation](https://buildroot.org/downloads/manual/using-buildroot-toolchain.txt) for details on building standalone applications.

## Issues & Contributions

Please open an issue or pull request on [Roofio/openbouffalo-community-edition](https://github.com/Roofio/openbouffalo-community-edition) for bug reports, board test results, or patches.
