# Known Issues (v1.1.0)

An honest list of what does not work yet in v1.1.0, and where it is tracked.

| Issue | Status in v1.1.0 | Workaround / tracking |
|---|---|---|
| `reboot` fails to find the microSD card | A soft reboot from Linux can fail in U-Boot with SD card errors (`-110`), and the board does not come back up. | Unplug and reconnect power (cold power cycle). Tracked in [#18](https://github.com/Roofio/openbouffalo-community-edition/issues/18). |
| USB | USB is disabled in the kernel configuration. Neither USB port gives serial, networking, or USB host in Linux. | Use the UART console on Pin 31, Pin 32, Pin 33 and Wi-Fi. Tracked in [#21](https://github.com/Roofio/openbouffalo-community-edition/issues/21). |
| Bluetooth and Zigbee | Not supported in Linux. | Tracked in [#24](https://github.com/Roofio/openbouffalo-community-edition/issues/24). |
| Wi-Fi range | The onboard ceramic antenna is weak, and breadboards make it worse. | Keep the board close to the access point. See [Wi-Fi](wifi.md). Tracked in [#22](https://github.com/Roofio/openbouffalo-community-edition/issues/22). |
| Wi-Fi setup | Wi-Fi must be connected by hand with `blctl` after every boot. | Tracked in [#19](https://github.com/Roofio/openbouffalo-community-edition/issues/19). |
| Flashing tool | SPI NOR flashing needs Bouffalo Lab DevCube **1.8.3**; 1.8.4 and newer fail. | Use 1.8.3. Open-source flashing tools are tracked in [#23](https://github.com/Roofio/openbouffalo-community-edition/issues/23). |
| Old base versions | Buildroot 2022.11.1 and Linux 6.5.11. | Upgrades tracked in [#17](https://github.com/Roofio/openbouffalo-community-edition/issues/17) and [#16](https://github.com/Roofio/openbouffalo-community-edition/issues/16). |
| Other peripherals | PWM, ADC, audio, camera, and the other I2C/SPI controllers are not enabled. | Tracked in [#24](https://github.com/Roofio/openbouffalo-community-edition/issues/24). |

## Roadmap

See the [milestones](https://github.com/Roofio/openbouffalo-community-edition/milestones) for planned releases, and [Discussions](https://github.com/Roofio/openbouffalo-community-edition/discussions) for questions and help.
