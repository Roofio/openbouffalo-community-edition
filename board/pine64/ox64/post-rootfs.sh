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
	echo "ttyGS0::respawn:/usr/sbin/ox64-usb-getty" >> "$TARGET_DIR/etc/inittab"
fi

if [ -f "$TARGET_DIR/etc/securetty" ] && ! grep -q "^ttyGS0$" "$TARGET_DIR/etc/securetty"; then
	echo "ttyGS0" >> "$TARGET_DIR/etc/securetty"
fi

# Wait quietly for /dev/ttyGS0 (only exists once the USB serial gadget is
# bound) before starting the USB login shell, so init never spams
# "can't open /dev/ttyGS0" on the UART console.
mkdir -p "$TARGET_DIR/usr/sbin"
cat << 'GETTY' > "$TARGET_DIR/usr/sbin/ox64-usb-getty"
#!/bin/sh
while [ ! -c /dev/ttyGS0 ]; do
	sleep 2
done
exec /sbin/getty -L ttyGS0 115200 vt100
GETTY
chmod 755 "$TARGET_DIR/usr/sbin/ox64-usb-getty"
