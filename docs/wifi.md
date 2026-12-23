# Wi-Fi on the Ox64 (v1.1.0)

The v1.1.0 images include Wi-Fi support through the `blctl` tool. The Wi-Fi network interface is `bleth0`. Wi-Fi is **2.4 GHz only**.

## Connect to a network

From the Linux console (or over SSH):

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

## Scan for networks

```sh
blctl wifi_scan
sleep 5
blctl wifi_scan_results
```

The scan runs in the background. If you run `wifi_scan_results` right away, the list can be empty or out of date, so wait a few seconds first.

## Check your IP address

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
| Connected, but no IP address | Run `udhcpc -i bleth0` again. |
| IP address, but ping fails | Check that the access point has internet access. |
