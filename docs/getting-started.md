# Getting Started (Ox64, v1.1.0)

This guide covers what you need and how to wire it before flashing. Pin numbers below are the **Ox64 40-pin header pin numbers printed on the board**.

## Hardware checklist

| Item | Notes |
|---|---|
| Pine64 Ox64 (128Mb) | BL808, 64MB PSRAM, 16MB (128Mb) SPI NOR flash, microSD slot |
| 5V power supply | Wall charger or powered USB hub. The micro-USB port is power-only; USB-C is power + OTG (USB is disabled in the Linux kernel config). |
| 3.3V USB-to-UART adapter | **Required.** Neither USB port provides serial or flashing. See the adapter table below. |
| microSD card | 8GB or larger recommended. The image has a 1GB swap partition, a 200MB boot partition, and a rootfs that grows on first boot. |
| Jumper wires | Female-female dupont wires for the header pins |
| A PC | Windows with PuTTY, or Linux/macOS with `picocom`/`screen` |

### USB-to-UART adapters

The Linux console runs at **2,000,000 baud**, which many cheap adapters cannot handle.

| Adapter | Status |
|---|---|
| Raspberry Pi Pico / RP2040 board with [`ox64-picoprobe.uf2`](../tools/uart/ox64-picoprobe.uf2) | **Recommended.** Works for both flashing and the 2,000,000 baud console. |
| STM32 Bluepill "Serial Monster" | **Recommended.** Works for both. |
| FT232RL | Not recommended: often fails to flash. |
| CP2102 | Not recommended: garbles output at 2,000,000 baud. |
| Pine64 JTAG adapter | Does not work. |

**Set up a Pico / RP2040 adapter:**

1. Hold the **BOOTSEL** button on the Pico while plugging it into USB.
2. Drag and drop `ox64-picoprobe.uf2` onto the `RPI-RP2` drive that appears.
3. The board reboots and shows up as serial (COM) ports.

> Do not use the stock Raspberry Pi `debugprobe_on_pico.uf2`. It works for the Linux console, but flashing fails.

## Wiring

Always **cross TX and RX** (Ox64 TX goes to adapter RX, Ox64 RX goes to adapter TX) and connect **GND**.

The Ox64 uses two different UARTs: one for flashing the SPI NOR flash, and one for the Linux console.

### Flashing (UART0)

Hold the **BOOT** button while powering on the Ox64 to enter flashing mode.

| Ox64 pin | Signal | Connect to adapter |
|---|---|---|
| Pin 1 | `GPIO14` (TX) | RX |
| Pin 2 | `GPIO15` (RX) | TX |
| Pin 3 | GND | GND |

### Linux console (UART3)

Settings: **2,000,000 baud, 8N1, no flow control**. Log in as `root` (no password).

| Ox64 pin | Signal | Connect to adapter |
|---|---|---|
| Pin 32 | `GPIO16` (TX) | RX |
| Pin 31 | `GPIO17` (RX) | TX |
| Pin 33 | GND | GND |

On a full-size Pico, **Port 1** (`GP12`/`GP13`) is a second UART, so you can keep both the flashing and console connections wired and just pick the matching COM port.

## Next steps

1. [Flash the Ox64 and boot from microSD](flashing.md)
2. [Connect to Wi-Fi](wifi.md)
3. [Use I2C2 and SPI1](i2c-and-spi.md)
4. [Known issues](known-issues.md)
