include $(sort $(wildcard $(BR2_EXTERNAL_BOUFFALO_BR_PATH)/package/*/*.mk))
include $(sort $(wildcard $(BR2_EXTERNAL_BOUFFALO_BR_PATH)/boot/*/*.mk))

################################################################################
# Host build fixes for modern distributions (e.g. Ubuntu 24.04 with GCC 13)
################################################################################

# host-bison 3.8.2 (and its bundled gnulib) relies on implicit function
# declarations and implicit int. GCC 14 turns these into errors, and even on
# GCC 13 they make bison's configure tests fail, so configure wrongly concludes
# that types such as ssize_t, pid_t and mode_t are missing and the build fails
# with "two or more data types in declaration specifiers".
# The package's CONF_ENV is placed after CFLAGS="$(HOST_CFLAGS)" on the
# configure command line, so this overrides the host CFLAGS for bison only.
HOST_BISON_CONF_ENV += CFLAGS="$(HOST_CFLAGS) -Wno-implicit-function-declaration -Wno-implicit-int"

################################################################################
# Xuantie external toolchain multilib sysroot layout
################################################################################

# The Xuantie toolchain keeps its libraries in sysroot/{usr/,}lib64/lp64d.
# Buildroot's skeleton creates {usr/,}lib64 -> lib, so the toolchain's staging
# install step creates {usr/,}lib64/lp64d -> ../lib to match that layout.
# If {usr/,}lib64 is missing at that point, the install fails with
# "ln: failed to create symbolic link '.../lib64/lp64d': No such file or directory".
# Make sure the lib64 -> lib links exist before the toolchain is installed.
# This hook runs before the toolchain's install-staging commands, which also
# copy the toolchain libraries to the target directory.
define BOUFFALO_XUANTIE_LIB64_SYMLINKS
	mkdir -p $(STAGING_DIR)/lib $(STAGING_DIR)/usr/lib $(TARGET_DIR)/lib $(TARGET_DIR)/usr/lib
	for d in $(STAGING_DIR) $(TARGET_DIR); do \
		if [ ! -e $${d}/lib64 ]; then ln -snf lib $${d}/lib64; fi; \
		if [ ! -e $${d}/usr/lib64 ]; then ln -snf lib $${d}/usr/lib64; fi; \
	done
endef

# With BR2_TARGET_OPTIMIZATION=-march=rv64gcxthead the toolchain selects its
# T-Head multilib (lib64xthead/lp64d). Before copying the sysroot, Buildroot
# creates {usr/,}lib64xthead/lp64d -> ../lib, which fails unless the
# lib64xthead directories exist. Because lp64d then points at lib, the
# T-Head-optimized libraries are copied straight into {usr/,}lib.
define BOUFFALO_XUANTIE_LIB64XTHEAD_DIRS
	for d in $(STAGING_DIR) $(TARGET_DIR); do \
		mkdir -p $${d}/lib64xthead $${d}/usr/lib64xthead; \
	done
endef
TOOLCHAIN_EXTERNAL_CUSTOM_PRE_INSTALL_STAGING_HOOKS += BOUFFALO_XUANTIE_LIB64XTHEAD_DIRS
TOOLCHAIN_EXTERNAL_CUSTOM_PRE_INSTALL_STAGING_HOOKS += BOUFFALO_XUANTIE_LIB64_SYMLINKS


# Buildroot's toolchain wrapper adds BR2_TARGET_OPTIMIZATION before its own
# default -march=rv64imafdc. The later -march wins, so
# -march=rv64gcxthead never reaches cc1 and target packages are built as
# plain rv64gc. Wrap the real Xuantie gcc/g++ so that, when the wrapper
# appended that default -march, -march=rv64gcxthead is added again at the
# end. Kernel, U-Boot and OpenSBI keep the -march they pass themselves.
define BOUFFALO_XUANTIE_CC_WRAPPER
	for cc in gcc gcc-10.2.0 g++ cpp gfortran; do \
		f=$(HOST_DIR)/opt/ext-toolchain/bin/riscv64-unknown-linux-gnu-$$cc; \
		if [ -f $$f.real ]; then \
			if file -b $$f | grep -q ELF; then mv -f $$f $$f.real; fi; \
		elif [ -f $$f ]; then \
			mv $$f $$f.real; \
		fi; \
		if [ -f $$f.real ]; then \
			$(INSTALL) -m 0755 $(BR2_EXTERNAL_BOUFFALO_BR_PATH)/board/pine64/ox64/xuantie-cc-wrapper.sh $$f; \
		fi; \
	done
endef
TOOLCHAIN_EXTERNAL_CUSTOM_POST_INSTALL_STAGING_HOOKS += BOUFFALO_XUANTIE_CC_WRAPPER

################################################################################
# Boot polish: no boot-time sntp step
################################################################################

# Buildroot's ntp package installs /etc/init.d/S48sntp, which runs before Wi-Fi
# is up and prints "Starting sntp ... FAIL" on every boot. The sntp binary stays
# installed; ox64-wifi runs a quiet one-shot sntp sync once Wi-Fi has an IP.
define BOUFFALO_REMOVE_BOOT_SNTP
	rm -f $(TARGET_DIR)/etc/init.d/S48sntp
endef
TARGET_FINALIZE_HOOKS += BOUFFALO_REMOVE_BOOT_SNTP
