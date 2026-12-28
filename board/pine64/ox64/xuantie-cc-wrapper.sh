#!/bin/sh
# Real Xuantie compiler, saved next to this wrapper as <name>.real.
real="$0.real"

# Buildroot's toolchain wrapper puts BR2_TARGET_OPTIMIZATION first and then
# appends its own default -march=rv64imafdc, which silently overrides
# -march=rv64gcxthead. The appended default always sits directly after
# -mtune=c906 (both come from the wrapper, before the package's own flags).
# When that happens, put the T-Head arch back as the last -march.
# Kernel, U-Boot and OpenSBI pass their own -march and are left alone.
prev=""
fix=0
skip=0
for arg in "$@"; do
	if [ "$prev" = "-mtune=c906" ] && [ "$arg" = "-march=rv64imafdc" ]; then
		fix=1
	fi
	case "$arg" in
		-D__KERNEL__|-D__UBOOT__) skip=1 ;;
	esac
	prev="$arg"
done

if [ "$fix" = 1 ] && [ "$skip" = 0 ]; then
	exec "$real" "$@" -march=rv64gcxthead
fi
exec "$real" "$@"
