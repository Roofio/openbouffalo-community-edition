################################################################################
#
# afboot-stm32
#
################################################################################

OBLFR_VERSION = 2abd79917d67cc8213f71ee6da23d0ab83440f07
OBLFR_SITE = $(call github,openbouffalo,OBLFR,$(OBLFR_VERSION))
OBLFR_INSTALL_IMAGES = YES
OBLFR_INSTALL_TARGET = NO
OBLFR_DEPENDENCIES = host-blmcusdk host-python3

define OBLFR_BUILD_CMDS
	cd $(@D)/apps/d0_lowload && BL_SDK_BASE=$(HOST_DIR)/opt/bl_mcu_sdk $(TARGET_MAKE_ENV) $(CLOUDUTILS_MAKE_ENV) $(MAKE) -C $(@D)/apps/d0_lowload
	cd $(@D)/apps/m0_lowload && BL_SDK_BASE=$(HOST_DIR)/opt/bl_mcu_sdk $(TARGET_MAKE_ENV) $(CLOUDUTILS_MAKE_ENV) $(MAKE) -C $(@D)/apps/m0_lowload
endef

define OBLFR_INSTALL_IMAGES_CMDS
	$(INSTALL) -m 0755 -t $(BINARIES_DIR) -D $(@D)/apps/d0_lowload/build/build_out/*.bin
	$(INSTALL) -m 0755 -t $(BINARIES_DIR) -D $(@D)/apps/m0_lowload/build/build_out/*.bin
endef

OX64_CONSOLE_PINS = $(BR2_EXTERNAL_BOUFFALO_BR_PATH)/board/pine64/ox64/console-pins.py
OX64_CONSOLE_ENV = \
	BR2_OX64_CONSOLE_TX=$(BR2_OX64_CONSOLE_TX) \
	BR2_OX64_CONSOLE_RX=$(BR2_OX64_CONSOLE_RX) \
	BR2_OX64_KEEP_M0_UART0_LOG=$(BR2_OX64_KEEP_M0_UART0_LOG)

define OX64_CONSOLE_OBLFR
	$(OX64_CONSOLE_ENV) python3 $(OX64_CONSOLE_PINS) oblfr $(@D)
endef
define OX64_CONSOLE_LINUX
	$(OX64_CONSOLE_ENV) python3 $(OX64_CONSOLE_PINS) linux $(@D)
endef
define OX64_CONSOLE_UBOOT
	$(OX64_CONSOLE_ENV) python3 $(OX64_CONSOLE_PINS) uboot $(@D)
endef

OBLFR_PRE_BUILD_HOOKS += OX64_CONSOLE_OBLFR
LINUX_PRE_BUILD_HOOKS += OX64_CONSOLE_LINUX
UBOOT_PRE_BUILD_HOOKS += OX64_CONSOLE_UBOOT

define OX64_CONSOLE_ROOTFS
	$(OX64_CONSOLE_ENV) python3 $(OX64_CONSOLE_PINS) rootfs $(TARGET_DIR)
endef
TARGET_FINALIZE_HOOKS += OX64_CONSOLE_ROOTFS

$(eval $(generic-package))
