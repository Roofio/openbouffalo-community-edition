# Known Issues (v1.1.0)

An honest list of what does not work yet in v1.1.0, and where it is tracked.

| Issue | Status in v1.1.0 | Workaround / tracking |
|---|---|---|
| `reboot` fails to find the microSD card | Fixed for v1.2.0. Before, `reboot` from Linux did not restart the board, and after a reset that did not remove power, U-Boot could fail on the SD card with `-110`. The kernel now sends the SD card back to idle and restarts the board so it boots again. | No workaround needed from v1.2.0. Fixed by [#28](https://github.com/Roofio/openbouffalo-community-edition/pull/28), which closes [#18](https://github.com/Roofio/openbouffalo-community-edition/issues/18). |
| USB | The USB-C port works as a USB device and provides a serial login console on `/dev/ttyGS0`. USB host mode is not enabled. | Use the UART console or Wi-Fi as alternatives. Tracked in [#21](https://github.com/Roofio/openbouffalo-community-edition/issues/21). |
| Bluetooth and Zigbee | Not supported in Linux. | Tracked in [#24](https://github.com/Roofio/openbouffalo-community-edition/issues/24). |
| Wi-Fi range | The onboard ceramic antenna is weak, and breadboards make it worse. | Keep the board close to the access point. See [Wi-Fi](wifi.md). Tracked in [#22](https://github.com/Roofio/openbouffalo-community-edition/issues/22). |
| Wi-Fi setup | Wi-Fi must be connected by hand with `blctl` after every boot. | Tracked in [#19](https://github.com/Roofio/openbouffalo-community-edition/issues/19). |
| Flashing tool | SPI NOR flashing needs Bouffalo Lab DevCube **1.8.3**; 1.8.4 and newer fail. | Use 1.8.3. Open-source flashing tools are tracked in [#23](https://github.com/Roofio/openbouffalo-community-edition/issues/23). |
| Old base versions | Linux was upgraded to 6.18.71 LTS in v1.2.0 ([#16](https://github.com/Roofio/openbouffalo-community-edition/issues/16)). Buildroot was upgraded from 2022.11.1 to the 2025.02.21 LTS release ([#17](https://github.com/Roofio/openbouffalo-community-edition/issues/17)). | No workaround needed. |
| Other peripherals | Camera is not enabled. I2C0–I2C3, SPI0–SPI1, UART0–UART3, PWM, GPADC, GPDAC, I2S and PDM are enabled. See [Pins and peripherals](pins-and-peripherals.md). | Tracked in [#24](https://github.com/Roofio/openbouffalo-community-edition/issues/24). |
| UART0 and Wi-Fi | The `blwnet` Wi-Fi driver auto-loads at boot and runs closed-source M0 firmware (`bl808-m0-fh.bin`) that claims UART0 and header pins 1 and 2 (GPIO14/15). | Run `rmmod blwnet` to halt M0 before using `/dev/ttyS3`, then release header pins 1 and 2 with `ox64-pin set pin1 in && ox64-pin set pin2 in`, or use UART1 (`/dev/ttyS2`) / UART2 (`/dev/ttyS1`) while Wi-Fi is loaded. |

## Roadmap

See the [milestones](https://github.com/Roofio/openbouffalo-community-edition/milestones) for planned releases, and [Discussions](https://github.com/Roofio/openbouffalo-community-edition/discussions) for questions and help.
