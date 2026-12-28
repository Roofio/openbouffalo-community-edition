################################################################################
#
# ox64-pin
#
################################################################################

OX64_PIN_SITE = $(BR2_EXTERNAL_BOUFFALO_BR_PATH)/package/ox64-pin/src
OX64_PIN_SITE_METHOD = local
OX64_PIN_INSTALL_STAGING = YES
OX64_PIN_PKGDIR = $(BR2_EXTERNAL_BOUFFALO_BR_PATH)/package/ox64-pin

ifeq ($(BR2_PACKAGE_PYTHON3),y)
OX64_PIN_DEPENDENCIES += python3
endif

define OX64_PIN_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) $(TARGET_CONFIGURE_OPTS) -C $(@D)
	$(TARGET_CC) $(TARGET_CFLAGS) -O2 -Wall -Wextra $(OX64_PIN_PKGDIR)/examples/c/bench_c906.c -o $(@D)/bench_c906
endef

define OX64_PIN_INSTALL_STAGING_CMDS
	$(INSTALL) -D -m 0644 $(@D)/ox64_pin.h $(STAGING_DIR)/usr/include/ox64_pin.h
	$(INSTALL) -D -m 0644 $(@D)/ox64_ssd1306.h $(STAGING_DIR)/usr/include/ox64_ssd1306.h
	$(INSTALL) -D -m 0644 $(@D)/libox64pin.a $(STAGING_DIR)/usr/lib/libox64pin.a
	$(INSTALL) -D -m 0755 $(@D)/libox64pin.so $(STAGING_DIR)/usr/lib/libox64pin.so
	$(INSTALL) -D -m 0644 $(@D)/ox64-pin.pc $(STAGING_DIR)/usr/lib/pkgconfig/ox64-pin.pc
endef

# Buildroot removes development files from the image; they remain in staging.
define OX64_PIN_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/ox64-pin $(TARGET_DIR)/usr/bin/ox64-pin
	$(INSTALL) -D -m 0755 $(@D)/libox64pin.so $(TARGET_DIR)/usr/lib/libox64pin.so
	$(INSTALL) -D -m 0755 $(@D)/bench_c906 $(TARGET_DIR)/usr/bin/bench_c906
	$(INSTALL) -D -m 0644 $(@D)/ox64-pins.conf $(TARGET_DIR)/etc/ox64-pins.conf
	$(INSTALL) -D -m 0755 $(@D)/S02ox64-pins $(TARGET_DIR)/etc/init.d/S02ox64-pins
	$(INSTALL) -d -m 0755 $(TARGET_DIR)/usr/share/ox64/examples/c
	$(INSTALL) -m 0644 $(OX64_PIN_PKGDIR)/examples/c/*.c $(OX64_PIN_PKGDIR)/examples/c/Makefile $(TARGET_DIR)/usr/share/ox64/examples/c/
endef

ifeq ($(BR2_PACKAGE_PYTHON3),y)
define OX64_PIN_INSTALL_PYTHON
	$(INSTALL) -d -m 0755 $(TARGET_DIR)/usr/lib/python$(PYTHON3_VERSION_MAJOR)/site-packages/ox64
	$(INSTALL) -m 0644 $(OX64_PIN_PKGDIR)/python/ox64/*.py $(TARGET_DIR)/usr/lib/python$(PYTHON3_VERSION_MAJOR)/site-packages/ox64/
	$(INSTALL) -d -m 0755 $(TARGET_DIR)/usr/share/ox64/examples
	$(INSTALL) -m 0755 $(OX64_PIN_PKGDIR)/examples/*.py $(TARGET_DIR)/usr/share/ox64/examples/
endef
OX64_PIN_POST_INSTALL_TARGET_HOOKS += OX64_PIN_INSTALL_PYTHON
endif

$(eval $(generic-package))
