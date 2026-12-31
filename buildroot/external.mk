include $(sort $(wildcard $(BR2_EXTERNAL_CODEOS_PATH)/package/*/*.mk))

# Buildroot only gives Qt keyboard layouts (xkbcommon) together with X11. We have
# no X11, so turn it on here and make sure the library is built before Qt.
QT6BASE_CONF_OPTS += -DFEATURE_xkbcommon=ON
$(QT6BASE_TARGET_CONFIGURE): | libxkbcommon
