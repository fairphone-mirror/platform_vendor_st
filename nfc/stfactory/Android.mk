# REGE_VALUE in this file may need to be configured .

################################################################
# The remaining of this file should not require changes.

LOCAL_PATH:= $(call my-dir)

STFACTORY_CFLAGS := -Wall -Wextra -DST21NFC -DST21NFC_DTA -fvisibility=hidden

# Overwrite the MW version information here if you need. It s a 18-chars string.
# STFACTORY_CFLAGS += -DST_MTKTOOLS_VERSION="ST 1.0.0-20161231"

# Factory test voltage for ST_AntennaSelfTest
## Depending on the voltage on VBAT, REGE_VALUE needs to be adapted
## REGE_VALUE=0x10  if        VBAT >= 3.8V
## REGE_VALUE=0x0F  if 3.79 > VBAT >= 3.6V
## REGE_VALUE=0x0B  if 3.79 > VBAT >= 3.2V (less precise)
## for other VBAT, consult with ST.
# This value can be specified in project config as ST_NFC_REGE_CONFIG
ifneq ($(strip $(ST_NFC_REGE_CONFIG)),)
    STFACTORY_CFLAGS += -DREGE_VALUE=$(strip $(ST_NFC_REGE_CONFIG))
else
    STFACTORY_CFLAGS += -DREGE_VALUE=0x0B
endif

STFACTORY_SRC_FILES :=  \
	st_mt_glue.cpp  \
	st_factorytest.cpp \
	SpiLayerComm.cpp \
	SpiLayerDriver.cpp \
	SpiLayerInterface.cpp \
	Utils.cpp \
	Atp.cpp \
	Tpdu.cpp \
	Iso13239CRC.cpp \


STFACTORY_SHARED_LIBRARIES := \
	libcutils \
	libutils \
	liblog \
	libchrome \
    libbase \

STFACTORY_STATIC_LIBRARIES := libxml2

# // START system version
include $(CLEAR_VARS)
#################################################
# Normal version (in system partition)
LOCAL_CFLAGS += $(STFACTORY_CFLAGS)
LOCAL_SRC_FILES += $(STFACTORY_SRC_FILES)
LOCAL_SHARED_LIBRARIES := $(STFACTORY_SHARED_LIBRARIES)
LOCAL_STATIC_LIBRARIES := $(STFACTORY_STATIC_LIBRARIES)

LOCAL_PROPRIETARY_MODULE := false
LOCAL_MODULE_OWNER := st
LOCAL_MODULE := libstfactory
LOCAL_MODULE_TAGS := optional
LOCAL_SYSTEM_EXT_MODULE := true

LOCAL_SHARED_LIBRARIES += \
	libandroidicu \
	libnativehelper \
	libstnfc-nci \

LOCAL_STATIC_LIBRARIES += nfc_jni_files_for_factory

include $(BUILD_SHARED_LIBRARY)

#########################
## Command-line application to verify libstfactory feature.

include $(CLEAR_VARS)

FACTORYDEMO_SRC_FILES := st_factorydemo.c

LOCAL_SRC_FILES := $(FACTORYDEMO_SRC_FILES)

LOCAL_SHARED_LIBRARIES := \
 	 liblog \
	 libstfactory

LOCAL_MODULE := stfactorydemo
LOCAL_MODULE_TAGS := optional
LOCAL_MODULE_OWNER := st
LOCAL_PROPRIETARY_MODULE := false
LOCAL_SYSTEM_EXT_MODULE := true

include $(BUILD_EXECUTABLE)

# // END system version
# // START vendor version
#########################
# Vendor version
#########################
include $(CLEAR_VARS)

LOCAL_CFLAGS += $(STFACTORY_CFLAGS) -DVENDOR_VERSION

LOCAL_SRC_FILES += $(STFACTORY_SRC_FILES)
LOCAL_SHARED_LIBRARIES := $(STFACTORY_SHARED_LIBRARIES)
LOCAL_STATIC_LIBRARIES := $(STFACTORY_STATIC_LIBRARIES)

LOCAL_PROPRIETARY_MODULE := true
LOCAL_MODULE_OWNER := st
LOCAL_MODULE := libstfactory-vendor
LOCAL_MODULE_TAGS := optional

LOCAL_HEADER_LIBRARIES := \
    jni_headers \
    libhardware_headers \

LOCAL_STATIC_LIBRARIES += \
    libstnfc-nci-vendor \
    libstnfcutils-vendor \
    nfc_nci.st21nfc.static \
    nfc_jni_files_for_factory_vendor \

LOCAL_SHARED_LIBRARIES += \
    libdl \
    libhardware \
    libpower \
    libz \
    libhidlbase \


include $(BUILD_SHARED_LIBRARY)


include $(CLEAR_VARS)

LOCAL_SRC_FILES := $(FACTORYDEMO_SRC_FILES)

LOCAL_CFLAGS += $(STFACTORY_CFLAGS) -DVENDOR_VERSION

LOCAL_SHARED_LIBRARIES := \
	 liblog \
     libstfactory-vendor

LOCAL_MODULE := stfactorydemo-vendor
LOCAL_MODULE_TAGS := optional
LOCAL_PROPRIETARY_MODULE := true
LOCAL_MODULE_OWNER := st

include $(BUILD_EXECUTABLE)

include $(CLEAR_VARS)

LOCAL_SRC_FILES := $(FACTORYDEMO_SRC_FILES)

LOCAL_CFLAGS += $(STFACTORY_CFLAGS) -DVENDOR_VERSION

LOCAL_SHARED_LIBRARIES := \
	 liblog \
     libstfactory-vendor

LOCAL_MODULE := stfactorydemo-vendor-compat
LOCAL_MODULE_STEM := pnscr
LOCAL_MODULE_TAGS := optional
LOCAL_PROPRIETARY_MODULE := true
LOCAL_MODULE_OWNER := st

include $(BUILD_EXECUTABLE)

# // END vendor version
