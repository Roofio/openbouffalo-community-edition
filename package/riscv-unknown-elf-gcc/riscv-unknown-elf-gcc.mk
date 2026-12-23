################################################################################
#
# BLMCUSDK
#
################################################################################

# Bouffalo Lab moved this toolchain: the original Gitee repository now refuses
# anonymous clones, and the GitHub mirror's master branch only holds a README
# pointing at newer toolchains. The pinned commit is still served as a GitHub
# source archive, so download that instead of cloning.
RISCV_UNKNOWN_ELF_GCC_VERSION = c4afe91cbd01bf7dce525e0d23b4219c8691e8f0
RISCV_UNKNOWN_ELF_GCC_SITE = https://github.com/bouffalolab/toolchain_gcc_t-head_linux/archive
RISCV_UNKNOWN_ELF_GCC_SOURCE = $(RISCV_UNKNOWN_ELF_GCC_VERSION).tar.gz

define HOST_RISCV_UNKNOWN_ELF_GCC_EXTRACT_CMDS
	tar -xf $(HOST_RISCV_UNKNOWN_ELF_GCC_DL_DIR)/$(RISCV_UNKNOWN_ELF_GCC_SOURCE) -C $(@D) --strip-components=1
endef


define HOST_RISCV_UNKNOWN_ELF_GCC_INSTALL_CMDS
	$(call SYSTEM_RSYNC,$(@D),$(HOST_DIR)/usr/)
	rm $(HOST_DIR)/usr/bin/riscv64-unknown-elf-lto-dump
	rm $(HOST_DIR)/usr/bin/riscv64-unknown-elf-gcov
endef

#$(eval $(generic-package))
$(eval $(host-generic-package))
