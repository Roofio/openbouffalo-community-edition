# OpenBouffalo Community Edition (BL808 / Pine64 Ox64)

> **Note:** This repository is a community-maintained fork of [openbouffalo/buildroot_bouffalo](https://github.com/openbouffalo/buildroot_bouffalo), which has not merged updates since November 2023. Our goal is to keep the Buildroot overlay working, test and merge community fixes (SD card stability, Wi-Fi, I2C/SPI, and clearer flashing docs), and provide tested, beginner-friendly instructions for BL808 boards like the Pine64 Ox64.

---

## Documentation

| Guide | What it covers |
|---|---|
| [Getting Started](docs/getting-started.md) | Hardware checklist, USB-to-UART adapters, and wiring for flashing and the Linux console |
| [Flashing](docs/flashing.md) | Flashing the SPI NOR flash with DevCube 1.8.3, writing the microSD card, and a first boot checklist |
| [Wi-Fi](docs/wifi.md) | Setting up 2.4 GHz Wi-Fi with `wifi.conf` on the SD card, the `ox64-wifi` command, or `blctl` |
| [I2C and SPI](docs/i2c-and-spi.md) | Using I2C2 (`/dev/i2c-2`) and SPI1 (`/dev/spidev1.0`), with tested examples |
| [Pins and Peripherals](docs/pins-and-peripherals.md) | Developer guide to the 40-pin header, ox64-pin, libox64pin, and every supported peripheral |
| [Python and C SDK](docs/python-and-c-sdk.md) | Program GPIO, PWM, ADC, DAC, I2C, SPI, UART, and OLED displays from Python or C |
| [Hardware Verification](docs/hardware-verification.md) | Results of the pin and peripheral checks run on a real Ox64, and what is still pending |
| [Known Issues](docs/known-issues.md) | What does not work yet in v1.1.0, and the roadmap |

---

## Hardware & Requirements (Pine64 Ox64)

Before flashing, note a few hardware quirks that trip up most first-time setups:

- **Neither USB port provides serial or flashing.** The micro-USB port is power-only (5V), and the USB-C port is power + OTG (disabled by default in Linux). You need a **3.3V USB-to-UART adapter**.
- **2,000,000 baud serial console:** The default Linux console runs at `2000000` baud (8N1, no flow control). Many cheap adapters fail or garble output at this speed:
  - **Known working:** Raspberry Pi Pico / Waveshare RP2040-Zero running UART bridge firmware (see [USB-to-UART Adapter](#usb-to-uart-adapter-ox64-picoprobeuf2)), or an STM32 Bluepill Serial Monster.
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

## USB-to-UART Adapter (`ox64-picoprobe.uf2`)

A **Raspberry Pi Pico** or **Waveshare RP2040-Zero** makes a reliable 3.3V USB-to-UART adapter for the Ox64.

- **One firmware does both jobs.** Flash [`tools/uart/ox64-picoprobe.uf2`](tools/uart/ox64-picoprobe.uf2) to the Pico/RP2040-Zero and it handles both BL808 flashing at 2 Mbps and the 2,000,000 baud Linux console.
  - To flash it: hold the **BOOTSEL** button on the Pico while plugging it into USB, then drag-and-drop `ox64-picoprobe.uf2` onto the `RPI-RP2` drive that appears.
  - Upstream source: [Kris-Sekula/Pine64_Ox64_SBC `uart/picoprobe.uf2`](https://github.com/Kris-Sekula/Pine64_Ox64_SBC/raw/main/uart/picoprobe.uf2). Thanks to Kris Sekula for making this firmware available.
- **Warning:** The stock Raspberry Pi `debugprobe_on_pico.uf2` works for the Linux console, but it **breaks the BL808 bootloader `send sync` handshake**, so flashing fails. Use `ox64-picoprobe.uf2` instead.

### Wiring

Use the **Ox64 pin numbers** printed on the board (not breadboard row numbers). Always cross TX <-> RX.

**Flashing (UART0):** hold **BOOT** while powering on the Ox64.

| Ox64 Pin | Ox64 Signal | Adapter Pin |
|---|---|---|
| Pin 1 | `GPIO14` (TX) | RX (`GP5`) |
| Pin 2 | `GPIO15` (RX) | TX (`GP4`) |
| Pin 3 | `GND` | `GND` |

**Linux console (UART3):** 2,000,000 baud, 8N1, no flow control. Log in as `root` (no password).

| Ox64 Pin | Ox64 Signal | Adapter Pin |
|---|---|---|
| Pin 32 | `GPIO16` (TX) | RX (`GP5`) |
| Pin 31 | `GPIO17` (RX) | TX (`GP4`) |
| Pin 33 | `GND` | `GND` |

On a full-size Pico, **Port 1** (`GP12`/`GP13`) exposes a second UART at the same time, so you can keep both the flashing and console connections wired and just switch COM ports if you like.

---

## Flashing Instructions

### 1. Download DevCube 1.8.3

You **must** use **Bouffalo Lab DevCube 1.8.3** (versions 1.8.4 and newer fail on BL808):

- Working mirror: [BouffaloLabDevCube-v1.8.3.zip](https://pub.rwx.im/~mk/bouffalolab/BouffaloLabDevCube-v1.8.3.zip)

### 2. Download an Image

Download the files from the [v1.1.0 release](https://github.com/Roofio/openbouffalo-community-edition/releases/tag/v1.1.0):

- `m0_lowload_bl808_m0.bin` — M0 core firmware (forwards peripheral interrupts to D0)
- `d0_lowload_bl808_d0.bin` — D0 stage bootloader
- `bl808-firmware.bin` — OpenSBI + U-Boot + U-Boot DTB
- `sdcard-ox64-128m.img.xz` — Compressed microSD card image (1 GB swap partition + rootfs that auto-resizes on first boot)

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

1. Flash `sdcard-ox64-128m.img.xz` to a microSD card using [balenaEtcher](https://etcher.balena.io/), Rufus, or `xzcat sdcard-ox64-128m.img.xz | sudo dd of=/dev/sdX bs=4M status=progress conv=fsync`.
2. Insert the microSD card into the Ox64.
3. Move your UART wires to the **Linux Console** pins (Pins 31, 32, 33).
4. Open a serial terminal at **`2000000` baud, 8N1, Flow control: None** (e.g., PuTTY set to **Serial**, `picocom -b 2000000 /dev/ttyACM0`, or `screen`).
5. Power on the Ox64 (without holding BOOT). Log in as `root` (no password).

---

## Wi-Fi Setup & Antenna Note

Both images (`pine64_ox64_full_defconfig` and `pine64_ox64_defconfig`) include Wi-Fi support (`blctl`). Wi-Fi is **2.4 GHz only**. See the [Wi-Fi guide](docs/wifi.md) for details. The easiest way is to copy `wifi.conf.example` on the SD card's boot partition to `wifi.conf` and fill in your network name and password before booting. Or, from the Linux console, run:

```sh
ox64-wifi setup
```

The manual `blctl` steps still work too; see the [Wi-Fi guide](docs/wifi.md).

To scan for networks, run `blctl wifi_scan`, **wait a few seconds** (the scan runs in the background), then run `blctl wifi_scan_results`. Running `wifi_scan_results` immediately can show stale or empty results.

> **Antenna note:** The Ox64's onboard ceramic chip antenna has a very short range. Pine64's own wiki warns: *"Unfortunately the WiFi range leaves something to be desired."* Metal breadboard contact strips underneath the board detune 2.4 GHz even further. If your network doesn't show up or won't connect, test with the Ox64 close to your router, or use a 2.4 GHz phone/PC hotspot right next to the board. On an iPhone hotspot, turn on **Maximize Compatibility** so it broadcasts on 2.4 GHz.

---

## Build Your Own Image (Linux & Windows WSL2)

> **Important:** Buildroot **must** be pinned to the **`2025.02.21`** LTS release (latest Buildroot `master` will not build this overlay). On Windows, build inside WSL2 (e.g., `Ubuntu-24.04`) on the Linux filesystem (`~/...`), not `/mnt/c/`.

1. **Windows only:** install WSL2 with Ubuntu 24.04 (from PowerShell: `wsl --install -d Ubuntu-24.04`), then open the Ubuntu terminal.
2. Install the build dependencies:

```bash
sudo apt update
sudo apt install -y build-essential git wget cpio unzip rsync bc file python3
```

3. Clone Buildroot `2025.02.21` and this repository, then build:

```bash
mkdir -p ~/ox64 && cd ~/ox64
git clone -b 2025.02.21 --depth 1 https://github.com/buildroot/buildroot.git
git clone https://github.com/Roofio/openbouffalo-community-edition.git
export BR_BOUFFALO_OVERLAY_PATH=$(pwd)/openbouffalo-community-edition
cd buildroot
make BR2_EXTERNAL=$BR_BOUFFALO_OVERLAY_PATH pine64_ox64_full_defconfig
make -j$(nproc)
```

4. When the build finishes, the images are in `output/images/`:
   - `m0_lowload_bl808_m0.bin`, `d0_lowload_bl808_d0.bin`, `bl808-firmware.bin` — SPI NOR flash images
   - `sdcard.img` — microSD card image

For the minimal image, use `pine64_ox64_defconfig` instead of `pine64_ox64_full_defconfig`.

---

## Compiling Applications for BL808

Buildroot generates an SDK tarball containing the cross-compiler and sysroot for the target board. See the [Buildroot external toolchain documentation](https://buildroot.org/downloads/manual/using-buildroot-toolchain.txt) for details on building standalone applications.

## Issues & Contributions

Please open an issue or pull request on [Roofio/openbouffalo-community-edition](https://github.com/Roofio/openbouffalo-community-edition) for bug reports, board test results, or patches. Questions and troubleshooting help are welcome in [Discussions](https://github.com/Roofio/openbouffalo-community-edition/discussions). See [Known Issues](docs/known-issues.md) for the current status.
