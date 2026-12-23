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
TOOLCHAIN_EXTERNAL_CUSTOM_PRE_INSTALL_STAGING_HOOKS += BOUFFALO_XUANTIE_LIB64_SYMLINKS
