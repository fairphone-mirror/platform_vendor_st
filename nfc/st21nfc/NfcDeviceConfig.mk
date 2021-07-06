# Device configuration file to be included from device.mk file, e.g.
#
#   -include vendor/st/nfc/st21nfc/NfcDeviceConfig.mk

######################################################################
##########################  VENDOR image  ############################
######################################################################

# Merge the manifest as needed for NFC support.
#DEVICE_MANIFEST_FILE += vendor/st/nfc/st21nfc/conf/manifest_nfc.xml

# Copy the correct parameters of the NFC controller depending on the hardware layout and CLF version.
PRODUCT_COPY_FILES += \
      vendor/st/nfc/st21nfc/conf/st21nfc_conf.txt:$(TARGET_COPY_OUT_VENDOR)/etc/st21nfc_conf.txt:st

################################################
## Configuration for ST NFC packages
PRODUCT_PACKAGES += \
    android.hardware.nfc@1.2-service.st \
    nfc_nci.st21nfc.st \

PRODUCT_COPY_FILES += \
   frameworks/native/data/etc/android.hardware.nfc.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.nfc.xml:st \
   frameworks/native/data/etc/android.hardware.nfc.hce.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.nfc.hce.xml:st \
   frameworks/native/data/etc/android.hardware.nfc.hcef.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.nfc.hcef.xml:st \
   frameworks/native/data/etc/android.hardware.nfc.uicc.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.nfc.uicc.xml:st \

# if eSE:    frameworks/native/data/etc/android.hardware.nfc.ese.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.nfc.ese.xml:st \

# Stack configuration files (common for ST stack and AOSP stack)
ifneq ($(strip $(TARGET_BUILD_VARIANT)),user)
   PRODUCT_COPY_FILES += \
   vendor/st/nfc/st21nfc/conf/libnfc-nci.conf:$(TARGET_COPY_OUT_VENDOR)/etc/libnfc-nci.conf:st \
   vendor/st/nfc/st21nfc/conf/libnfc-hal-st.conf:$(TARGET_COPY_OUT_VENDOR)/etc/libnfc-hal-st.conf:st
else
  # Configuration files for user build, remove some logs for GSMA certif
   PRODUCT_COPY_FILES += \
   vendor/st/nfc/st21nfc/conf/libnfc-nci.conf.user:$(TARGET_COPY_OUT_VENDOR)/etc/libnfc-nci.conf:st \
   vendor/st/nfc/st21nfc/conf/libnfc-hal-st.conf.user:$(TARGET_COPY_OUT_VENDOR)/etc/libnfc-hal-st.conf:st
endif

################################################
## Factory tests support
PRODUCT_PACKAGES += \
   libstfactory-vendor \
   stfactorydemo-vendor \

################################################
## If you need NFC firmware to be flashed before either NFC stack or factory
# tool starts, you can use this. This avoids in particular a long startup of
# the factory tool the 1st time it runs (FW flashing)
PRODUCT_PACKAGES += \
   STFlashTool \
   st21nfcd_firmware

# Init.rc files
PRODUCT_COPY_FILES += \
   vendor/st/nfc/st21nfc/conf/init.vendor.st21nfc.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/hw/init.stnfc.rc:st



######################################################################
##########################  SYSTEM image  ############################
######################################################################

#PRODUCT_PROPERTY_OVERRIDES += persist.st_nfc_ignore_modem=1
PRODUCT_PROPERTY_OVERRIDES += persist.st_nfc_defaut_se=SIM1

# If using ST's dual-implementation SecureElement service, the following
# property controls the channel to use with eSE. Default is SPI.
# PRODUCT_PROPERTY_OVERRIDES += persist.st_use_apdu_gate_ese=1

################################################
## Configuration for ST NFC packages
PRODUCT_PACKAGES += \
    libstnfc-nci \
    libstnfc_nci_jni \
    Nfc_st \
    com.st.android.nfc_extensions \
    com.st.android.nfc_extensions.xml \
    Tag \
    SecureElement_st

PRODUCT_COPY_FILES += \
   frameworks/native/data/etc/com.nxp.mifare.xml:$(TARGET_COPY_OUT_SYSTEM_EXT)/etc/permissions/com.nxp.mifare.xml:st \

# To keep P2P support :
# PRODUCT_COPY_FILES += vendor/st/nfc/st21nfc/conf/android.sofware.nfc.beam.xml:$(TARGET_COPY_OUT_SYSTEM)/etc/permissions/android.sofware.nfc.beam.xml:st

# To support APDU Gate:
PRODUCT_PACKAGES += \
    com.android.nfc_extras \
    com.android.nfc_extras.xml

PRODUCT_COPY_FILES += \
   vendor/st/nfc/st21nfc/conf/nfcee_access.xml:$(TARGET_COPY_OUT_SYSTEM)/etc/nfcee_access.xml:st

# Init.rc files
PRODUCT_COPY_FILES += \
   vendor/st/nfc/st21nfc/conf/init.system.st21nfc.rc:$(TARGET_COPY_OUT_SYSTEM)/etc/init/hw/init.stnfc.rc:st

################################################
## NFC Forum Digital support
ifneq ($(strip $(TARGET_BUILD_VARIANT)),user)
PRODUCT_PACKAGES += \
   libnfc_st_dta_jni \
   libdtaNfaProvider \
   libnfc_st_dta \
   STNFCDta \
   ixitdata.xml
endif

################################################
## Factory tests support
PRODUCT_PACKAGES += \
   libstfactory \
   stfactorydemo \

