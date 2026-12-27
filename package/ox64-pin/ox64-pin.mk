################################################################################
#
# ox64-pin
#
################################################################################

OX64_PIN_SITE = $(BR2_EXTERNAL_BOUFFALO_BR_PATH)/package/ox64-pin/src
OX64_PIN_SITE_METHOD = local
OX64_PIN_INSTALL_STAGING = YES

define OX64_PIN_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) $(TARGET_CONFIGURE_OPTS) -C $(@D)
endef

define OX64_PIN_INSTALL_STAGING_CMDS
	$(INSTALL) -D -m 0644 $(@D)/ox64_pin.h $(STAGING_DIR)/usr/include/ox64_pin.h
	$(INSTALL) -D -m 0644 $(@D)/libox64pin.a $(STAGING_DIR)/usr/lib/libox64pin.a
endef

# Buildroot strips headers and .a files from the image: programs are
# cross-compiled against staging and linked with -lox64pin -pthread.
define OX64_PIN_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/ox64-pin $(TARGET_DIR)/usr/bin/ox64-pin
	$(INSTALL) -D -m 0644 $(@D)/ox64-pins.conf $(TARGET_DIR)/etc/ox64-pins.conf
	$(INSTALL) -D -m 0755 $(@D)/S02ox64-pins $(TARGET_DIR)/etc/init.d/S02ox64-pins
endef

$(eval $(generic-package))
