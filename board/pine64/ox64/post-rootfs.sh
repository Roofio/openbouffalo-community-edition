#!/bin/sh
set -e

TARGET_DIR="$1"

cat << 'OSREL' > "$TARGET_DIR/usr/lib/os-release"
NAME="OpenBouffalo CE"
ID=openbouffalo-ce
ID_LIKE=buildroot
PRETTY_NAME="OpenBouffalo CE"
HOME_URL="https://github.com/Roofio/openbouffalo-community-edition"
OSREL

# Spawn a login shell on the USB gadget serial port (/dev/ttyGS0)
if [ -f "$TARGET_DIR/etc/inittab" ] && ! grep -q "ttyGS0" "$TARGET_DIR/etc/inittab"; then
	echo "ttyGS0::respawn:/sbin/getty -L ttyGS0 115200 vt100" >> "$TARGET_DIR/etc/inittab"
fi

if [ -f "$TARGET_DIR/etc/securetty" ] && ! grep -q "^ttyGS0$" "$TARGET_DIR/etc/securetty"; then
	echo "ttyGS0" >> "$TARGET_DIR/etc/securetty"
fi
