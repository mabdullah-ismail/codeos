# Builds src/gui (copied here by scripts/build.sh).
CODEOS_GUI_SITE = $(BR2_EXTERNAL_CODEOS_PATH)/src/gui
CODEOS_GUI_SITE_METHOD = local
CODEOS_GUI_DEPENDENCIES = qt6base

$(eval $(cmake-package))
