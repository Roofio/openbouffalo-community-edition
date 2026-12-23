# Wi-Fi on the Ox64

The Ox64 images include Wi-Fi support through the `blctl` tool. Wi-Fi is **2.4 GHz only**.

There are two easy ways to set up Wi-Fi, plus the manual `blctl` commands for reference:

1. [Put a `wifi.conf` file on the SD card](#1-put-wificonf-on-the-sd-card) (no typing on the Ox64 at all)
2. [Use the `ox64-wifi` command](#2-use-the-ox64-wifi-command) on the Ox64
3. [Manual `blctl` commands](#manual-blctl-commands-reference)

The Wi-Fi network interface is `bleth0` when the Ox64 joins your network (station mode). When the Ox64 creates its own network (access point mode), that network is `bleth1`.

## 1. Put `wifi.conf` on the SD card

The boot partition of the microSD card is readable from Windows and macOS, so you can add your Wi-Fi settings before the first boot.

1. Write the image to the microSD card, then put the card in your PC.
2. Open the boot partition. It contains `Image`, `boot.scr`, and a file named **`wifi.conf.example`**.
3. Make a copy of `wifi.conf.example` and name the copy **`wifi.conf`**. In Windows Notepad, use **Save as**, and set **Save as type** to **All files** so it is not saved as `wifi.conf.txt`.
4. Edit `wifi.conf`:

   ```ini
   MODE=sta
   SSID=YourNetworkName
   PASSWORD=YourPassword
   ```

5. Save it, eject the card, put it in the Ox64, and power on. The Ox64 connects by itself a few seconds after boot.

Notes:

- `MODE=sta` joins your network. Leave `PASSWORD=` empty for an open network.
- `MODE=ap` makes the Ox64 create its own Wi-Fi network instead. `SSID` is the name of that network, `PASSWORD` is optional (at least 8 characters if set), and the Ox64 is at `169.254.4.1` (`AP_IP`).
- `MODE=off` turns automatic connection off.
- While `wifi.conf` is on the card, it is read again at every boot and replaces settings saved with `ox64-wifi`. To go back to settings saved with `ox64-wifi`, delete or rename `wifi.conf` on the card.
- Windows line endings are fine.
- If you add `wifi.conf` later while Linux is running, run `ox64-wifi import-boot && ox64-wifi apply`, or reboot.

The boot connection runs in the background and writes to `/var/log/ox64-wifi.log`, so the serial login never waits for Wi-Fi, even if the network is out of range.

## 2. Use the `ox64-wifi` command

Log in on the serial console (or over SSH) and run:

```sh
ox64-wifi setup
```

It asks for the Wi-Fi name and password, saves them to `/etc/ox64-wifi.conf`, and connects right away. Saved settings are used automatically on every boot.

Other commands:

| Command | What it does |
|---|---|
| `ox64-wifi connect "<SSID>" "<password>"` | Connect now. Does **not** save unless you add `--save`. Leave out the password for an open network. |
| `ox64-wifi connect "<SSID>" "<password>" --save` | Connect now and save for the next boot. |
| `ox64-wifi ap` | Start an open access point named `ox64` on `bleth1` at `169.254.4.1/16`. |
| `ox64-wifi ap "<name>" "<password>"` | Start an access point with your own name and password (at least 8 characters). Add `--save` to start it at every boot. |
| `ox64-wifi status` | Show link status, IP addresses, and saved settings. The password is hidden. |
| `ox64-wifi scan` | List nearby 2.4 GHz networks. |
| `ox64-wifi import-boot` | Copy `/boot/wifi.conf` into the saved settings. |
| `ox64-wifi apply` | Connect (or start the access point) using the saved settings. |
| `ox64-wifi off` | Disconnect and turn Wi-Fi off. |
| `ox64-wifi help` | Show the command list. |

Saved settings are stored in `/etc/ox64-wifi.conf`, readable only by `root` (mode 600), because it contains your password.

Connecting to your network with `ox64-wifi connect` stops the Ox64's own access point, so an SSH session over the `ox64` access point will drop. Use the serial console for that, or reconnect through your normal network using the address shown by `ox64-wifi status`.

## Manual `blctl` commands (reference)

### Connect to a network

```sh
blctl connect_ap "<SSID>" "<password>"
sleep 5
blctl get_link_status
udhcpc -i bleth0
ping -c 4 1.1.1.1
```

- `blctl get_link_status` reports `UP` with the signal strength (RSSI) once connected.
- `udhcpc -i bleth0` gets an IP address from your router.
- `ping` checks that the internet is reachable.

These manual settings are not saved, so they are lost on reboot.

### Start the Ox64's own access point

```sh
blctl start_ap ox64
ifconfig bleth1 169.254.4.1 netmask 255.255.0.0 up
```

### Scan for networks

```sh
blctl wifi_scan
sleep 5
blctl wifi_scan_results
```

The scan runs in the background. If you run `wifi_scan_results` right away, the list can be empty or out of date, so wait a few seconds first.

### Check your IP address

```sh
ip addr show bleth0
```

## Antenna and range

The Ox64's onboard ceramic chip antenna has a very short range. Pine64's wiki says: *"Unfortunately the WiFi range leaves something to be desired."* A breadboard's metal contact strips under the board weaken 2.4 GHz reception even more.

If your network does not show up or will not connect:

- Move the Ox64 close to your router, or
- Use a 2.4 GHz phone or PC hotspot right next to the board. On an iPhone hotspot, turn on **Maximize Compatibility** so it uses 2.4 GHz.

## Troubleshooting

| Problem | What to try |
|---|---|
| `get_link_status` is not `UP` | Check the SSID and password (both are case-sensitive). Move closer to the access point. Make sure the network is 2.4 GHz. |
| Connected, but no IP address | Run `udhcpc -i bleth0` again, or `ox64-wifi apply`. |
| IP address, but ping fails | Check that the access point has internet access. |
| Settings from `wifi.conf` are not used | Make sure the file is named exactly `wifi.conf` (not `wifi.conf.txt`) and is on the boot partition. Check `/var/log/ox64-wifi.log`. |
| Not connected after boot | Run `ox64-wifi status` and look at `/var/log/ox64-wifi.log`. |
