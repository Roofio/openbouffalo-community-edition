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
