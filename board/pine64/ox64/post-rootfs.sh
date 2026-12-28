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
if [ -f "$TARGET_DIR/etc/inittab" ]; then
	sed -i "/ttyGS0/d" "$TARGET_DIR/etc/inittab"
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

# The T-Head dynamic loader (ld-linux-riscv64xthead-lp64d.so.1) searches
# /lib64xthead/lp64d and /usr/lib64xthead/lp64d, but Buildroot installs the
# shared libraries in /lib and /usr/lib. Point both multilib directories at
# the real library directories so the loader can find them.
if [ -e "$TARGET_DIR/lib/ld-linux-riscv64xthead-lp64d.so.1" ]; then
	for multilib in lib usr/lib; do
		xthead_dir="$TARGET_DIR/$multilib"64xthead/lp64d
		lib_dir="$TARGET_DIR/$multilib"
		mkdir -p "$lib_dir" "$(dirname "$xthead_dir")"
		if [ -d "$xthead_dir" ] && [ ! -L "$xthead_dir" ]; then
			# Keep anything a package installed in the multilib directory.
			for f in "$xthead_dir"/* "$xthead_dir"/.[!.]* "$xthead_dir"/..?*; do
				if [ -e "$f" ] || [ -L "$f" ]; then
					mv -f "$f" "$lib_dir"/
				fi
			done
			rmdir "$xthead_dir"
		fi
		ln -snf ../lib "$xthead_dir"
	done
fi
