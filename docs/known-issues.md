# Known Issues (v1.1.0)

An honest list of what does not work yet in v1.1.0, and where it is tracked.

| Issue | Status in v1.1.0 | Workaround / tracking |
|---|---|---|
| `reboot` fails to find the microSD card | Fixed for v1.2.0. Before, `reboot` from Linux did not restart the board, and after a reset that did not remove power, U-Boot could fail on the SD card with `-110`. The kernel now sends the SD card back to idle and restarts the board so it boots again. | No workaround needed from v1.2.0. Fixed by [#28](https://github.com/Roofio/openbouffalo-community-edition/pull/28), which closes [#18](https://github.com/Roofio/openbouffalo-community-edition/issues/18). |
| USB | USB is disabled in the kernel configuration. Neither USB port gives serial, networking, or USB host in Linux. | Use the UART console on Pin 31, Pin 32, Pin 33 and Wi-Fi. Tracked in [#21](https://github.com/Roofio/openbouffalo-community-edition/issues/21). |
| Bluetooth and Zigbee | Not supported in Linux. | Tracked in [#24](https://github.com/Roofio/openbouffalo-community-edition/issues/24). |
| Wi-Fi range | The onboard ceramic antenna is weak, and breadboards make it worse. | Keep the board close to the access point. See [Wi-Fi](wifi.md). Tracked in [#22](https://github.com/Roofio/openbouffalo-community-edition/issues/22). |
| Wi-Fi setup | Wi-Fi must be connected by hand with `blctl` after every boot. | Tracked in [#19](https://github.com/Roofio/openbouffalo-community-edition/issues/19). |
| Flashing tool | SPI NOR flashing needs Bouffalo Lab DevCube **1.8.3**; 1.8.4 and newer fail. | Use 1.8.3. Open-source flashing tools are tracked in [#23](https://github.com/Roofio/openbouffalo-community-edition/issues/23). |
| Old base versions | Linux was upgraded to 6.18.71 LTS in v1.2.0 ([#16](https://github.com/Roofio/openbouffalo-community-edition/issues/16)). Buildroot was upgraded from 2022.11.1 to the 2025.02.21 LTS release ([#17](https://github.com/Roofio/openbouffalo-community-edition/issues/17)). | No workaround needed. |
| Other peripherals | PWM, ADC, audio, camera, and the other I2C/SPI controllers are not enabled. | Tracked in [#24](https://github.com/Roofio/openbouffalo-community-edition/issues/24). |

## Roadmap

See the [milestones](https://github.com/Roofio/openbouffalo-community-edition/milestones) for planned releases, and [Discussions](https://github.com/Roofio/openbouffalo-community-edition/discussions) for questions and help.
