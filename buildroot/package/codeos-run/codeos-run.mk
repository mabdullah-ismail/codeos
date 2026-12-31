# Builds src/ (copied here by scripts/build.sh) with the CodeOS compiler.
CODEOS_RUN_SITE = $(BR2_EXTERNAL_CODEOS_PATH)/src
CODEOS_RUN_SITE_METHOD = local

define CODEOS_RUN_BUILD_CMDS
	$(MAKE) -C $(@D) $(TARGET_CONFIGURE_OPTS)
endef

define CODEOS_RUN_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/codeos-run $(TARGET_DIR)/usr/bin/codeos-run
endef

$(eval $(generic-package))
