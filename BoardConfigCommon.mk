#
# Copyright (C) 2013-2016 The CyanogenMod Project
# Copyright (C) 2017-2019 The LineageOS Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

#
# This file sets variables that control the way modules are built
# thorughout the system. It should not be used to conditionally
# disable makefiles (the proper mechanism to control what gets
# included in a build is to use PRODUCT_PACKAGES in a product
# definition file).
#

# Use the matching legacy MSM8960 HAL namespace for this device.
QCOM_SOONG_NAMESPACE := hardware/qcom-caf/msm8960
QCOM_DISPLAY_SOONG_NAMESPACE := hardware/qcom-caf/msm8960/display

# Inherit from qcom-common
-include device/samsung/qcom-common/BoardConfigCommon.mk

# Inherit from proprietary vendor
include vendor/samsung/jf-common/BoardConfigVendor.mk

COMMON_PATH := device/samsung/jf-common

# Platform
TARGET_BOARD_PLATFORM := msm8960
QCOM_HARDWARE_VARIANT := msm8960

# Architecture
TARGET_CPU_VARIANT := generic
TARGET_CPU_VARIANT_RUNTIME := krait

# Kernel
TARGET_KERNEL_ADDITIONAL_FLAGS := \
    HOSTCFLAGS="-fuse-ld=lld -Wno-unused-command-line-argument"

# Binder

# Memfd
TARGET_HAS_MEMFD_BACKPORT := true

# Dedupe VNDK libraries with identical core variants.
TARGET_VNDK_USE_CORE_VARIANT := true

# Bootloader
TARGET_BOOTLOADER_BOARD_NAME := MSM8960

# Kernel
BOARD_CUSTOM_BOOTIMG := true
BOARD_KERNEL_CMDLINE := androidboot.hardware=qcom user_debug=31 msm_rtb.filter=0x3F ehci-hcd.park=3 androidboot.bootdevice=msm_sdcc.1 androidboot.selinux=permissive
BOARD_KERNEL_BASE := 0x80200000
BOARD_KERNEL_IMAGE_NAME := zImage
BOARD_KERNEL_PAGESIZE := 2048
BOARD_MKBOOTIMG_ARGS := --ramdisk_offset 0x02000000
BOARD_RAMDISK_USE_XZ := true
TARGET_KERNEL_CONFIG := lineageos_jf_defconfig
TARGET_KERNEL_RECOVERY_CONFIG := lineageos_jf_recovery_defconfig
TARGET_KERNEL_SOURCE := kernel/samsung/jf
# The Linux 3.4 kernel uses the legacy GCC toolchain.
TARGET_KERNEL_CLANG_COMPILE := false

# Audio
AUDIO_FEATURE_ENABLED_COMPRESS_VOIP := true
AUDIO_FEATURE_ENABLED_FLUENCE := true
AUDIO_FEATURE_ENABLED_PROXY_DEVICE := true
BOARD_FUSION3_PLATFORM := true
BOARD_HAVE_SAMSUNG_CSDCLIENT := true
BOARD_USES_ALSA_AUDIO := true
USE_CUSTOM_AUDIO_POLICY := 1

# Bluetooth
BOARD_BLUETOOTH_BDROID_BUILDCFG_INCLUDE_DIR := $(COMMON_PATH)/bluetooth
ifneq ($(findstring jfvelte,$(TARGET_PRODUCT)),)
BOARD_HAVE_BLUETOOTH_QCOM := true
else
BOARD_CUSTOM_BT_CONFIG := $(COMMON_PATH)/bluetooth/vnd_jf.txt
BOARD_HAVE_BLUETOOTH_BCM := true
SOONG_CONFIG_NAMESPACES += brcm_libbt
SOONG_CONFIG_brcm_libbt += device
SOONG_CONFIG_brcm_libbt_device := jf
endif

# Boot Animation
TARGET_SCREEN_HEIGHT := 1920
TARGET_SCREEN_WIDTH := 1080

# Camera
TARGET_HAS_LEGACY_CAMERA_HAL1 := true
TARGET_NEED_CAMERA_ZSL := true
TARGET_NEED_DISABLE_FACE_DETECTION := true
TARGET_NEED_DISABLE_FACE_DETECTION_BOTH_CAMERAS := true
TARGET_PROVIDES_CAMERA_HAL := true
TARGET_SPECIFIC_CAMERA_PARAMETER_LIBRARY := //$(COMMON_PATH):camera_parameters_samsung_msm8960
USE_DEVICE_SPECIFIC_CAMERA := true

TARGET_PROCESS_SDK_VERSION_OVERRIDE += \
    /system/bin/mediaserver=22 \
    /system/vendor/bin/mm-qcamera-daemon=22

# Android 16 no longer consumes TARGET_PROCESS_SDK_VERSION_OVERRIDE.
# Limit compatibility to the confirmed legacy camera daemon and sensor service.
SOONG_CONFIG_NAMESPACES += legacy_linker
SOONG_CONFIG_legacy_linker += process_sdk_overrides
SOONG_CONFIG_legacy_linker_process_sdk_overrides := /vendor/bin/mm-qcamera-daemon=22:/system/vendor/bin/mm-qcamera-daemon=22:/vendor/bin/hw/android.hardware.sensors@1.0-service.jf=22:/system/vendor/bin/hw/android.hardware.sensors@1.0-service.jf=22

# Display
TARGET_ADDITIONAL_GRALLOC_10_USAGE_BITS := 0x2000U | 0x02000000U
TARGET_DISABLE_POSTRENDER_CLEANUP := true

# Fonts
EXCLUDE_SERIF_FONTS := true

# GPS
BOARD_VENDOR_QCOM_GPS_LOC_API_HARDWARE := $(TARGET_BOARD_PLATFORM)
BOARD_VENDOR_QCOM_LOC_PDK_FEATURE_SET := true
TARGET_NO_RPC := true

# Includes
TARGET_SPECIFIC_HEADER_PATH += $(COMMON_PATH)/include

# Manifests
DEVICE_MANIFEST_FILE := $(COMMON_PATH)/manifest.xml $(COMMON_PATH)/manifest_legacy_graphics.xml $(COMMON_PATH)/manifest_legacy_bluetooth.xml
DEVICE_MATRIX_FILE := $(COMMON_PATH)/compatibility_matrix.xml
DEVICE_FRAMEWORK_COMPATIBILITY_MATRIX_FILE := $(COMMON_PATH)/framework_compatibility_matrix.xml

# DexPreopt debug info
WITH_DEXPREOPT_DEBUG_INFO := false

# Filesystem
BOARD_ROOT_EXTRA_FOLDERS := efs firmware firmware-mdm
BOARD_ROOT_EXTRA_SYMLINKS := /data/tombstones:/tombstones
TARGET_FS_CONFIG_GEN := $(COMMON_PATH)/config.fs

# Partitions
BOARD_BOOTIMAGE_PARTITION_SIZE := 10485760
BOARD_CACHEIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_CACHEIMAGE_PARTITION_SIZE := 2170552320
# The physical recovery partition is 10 MiB; Android 16 recovery exceeds it.
# Keep the existing recovery and build only the flashable system/boot package.
TARGET_NO_RECOVERY := true
# Build a non-A/B OTA using the installed recovery; never write the recovery partition.
BOARD_KEEP_EXISTING_RECOVERY := true
BOARD_RECOVERYIMAGE_PARTITION_SIZE := 10485760
BOARD_SYSTEMIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_SYSTEMIMAGE_JOURNAL_SIZE := 0
BOARD_SYSTEMIMAGE_PARTITION_SIZE := 2894069760
BOARD_USERDATAIMAGE_PARTITION_SIZE := 9961472000
BOARD_FLASH_BLOCK_SIZE := 131072

# Recovery
ifneq ($(findstring jactivelte,$(TARGET_PRODUCT)),)
TARGET_RECOVERY_DENSITY := xhdpi
else
TARGET_RECOVERY_DENSITY := xxhdpi
endif
TARGET_RECOVERY_FSTAB := $(COMMON_PATH)/rootdir/fstab.qcom
TARGET_USERIMAGES_USE_EXT4 := true

# Releasetools
TARGET_RELEASETOOLS_EXTENSIONS := $(COMMON_PATH)/releasetools

# SELinux
SELINUX_IGNORE_NEVERALLOWS := true
# Android 16 uses the versioned Qualcomm and Lineage sepolicy trees.
include device/qcom/sepolicy/SEPolicy.mk
include device/lineage/sepolicy/qcom/sepolicy.mk
BOARD_VENDOR_SEPOLICY_DIRS += device/qcom/sepolicy_vndr/legacy-um/legacy/vendor/common
BOARD_VENDOR_SEPOLICY_DIRS += device/qcom/sepolicy_vndr/legacy-um/legacy/vendor/common/debugfs
BOARD_VENDOR_SEPOLICY_DIRS += device/qcom/sepolicy_vndr/legacy-um/legacy/vendor/ssg
BOARD_VENDOR_SEPOLICY_DIRS += $(COMMON_PATH)/sepolicy/vendor
PRODUCT_PRIVATE_SEPOLICY_DIRS += $(COMMON_PATH)/sepolicy/private

# Sensors
TARGET_PROCESS_SDK_VERSION_OVERRIDE += \
    /system/vendor/bin/hw/android.hardware.sensors@1.0-service.jf=22

# Vendor Init
TARGET_INIT_VENDOR_LIB := //$(COMMON_PATH):libinit_jf
TARGET_RECOVERY_DEVICE_MODULES := libinit_jf

# Wifi module
ifneq ($(findstring jfvelte,$(TARGET_PRODUCT)),)
BOARD_WLAN_DEVICE := qcwcn
BOARD_HAS_QCOM_WLAN := true
BOARD_HOSTAPD_DRIVER := NL80211
BOARD_HOSTAPD_PRIVATE_LIB := lib_driver_cmd_$(BOARD_WLAN_DEVICE)
BOARD_WPA_SUPPLICANT_DRIVER := NL80211
BOARD_WPA_SUPPLICANT_PRIVATE_LIB := lib_driver_cmd_$(BOARD_WLAN_DEVICE)
TARGET_PROVIDES_WCNSS_QMI := true
TARGET_USES_QCOM_WCNSS_QMI := true
WPA_SUPPLICANT_VERSION := VER_0_8_X
WIFI_DRIVER_MODULE_PATH := "/vendor/lib/modules/wlan.ko"
WIFI_DRIVER_MODULE_NAME := "wlan"
WIFI_DRIVER_FW_PATH_STA := "sta"
WIFI_DRIVER_FW_PATH_AP := "ap"
WIFI_HIDL_UNIFIED_SUPPLICANT_SERVICE_RC_ENTRY := true
else
BOARD_WLAN_DEVICE := bcmdhd
BOARD_HAVE_SAMSUNG_WIFI := true
BOARD_HOSTAPD_DRIVER := NL80211
BOARD_HOSTAPD_PRIVATE_LIB := lib_driver_cmd_${BOARD_WLAN_DEVICE}
BOARD_WPA_SUPPLICANT_DRIVER := NL80211
BOARD_WPA_SUPPLICANT_PRIVATE_LIB := lib_driver_cmd_${BOARD_WLAN_DEVICE}
WPA_SUPPLICANT_VERSION := VER_0_8_X
WIFI_BAND := 802_11_ABG
WIFI_DRIVER_FW_PATH_AP := "/vendor/etc/wifi/bcmdhd_apsta.bin"
WIFI_DRIVER_FW_PATH_PARAM := "/sys/module/dhd/parameters/firmware_path"
WIFI_DRIVER_FW_PATH_STA := "/vendor/etc/wifi/bcmdhd_sta.bin"
WIFI_HIDL_UNIFIED_SUPPLICANT_SERVICE_RC_ENTRY := true
endif

# TWRP (optional)
ifeq ($(WITH_TWRP),true)
-include $(COMMON_PATH)/twrp.mk
endif

# Mainline Linux kernel (export JF_MAINLINE_KERNEL=true), overrides the
# kernel, cmdline, graphics and manifest settings above.
JF_MAINLINE_KERNEL ?= false
ifeq ($(JF_MAINLINE_KERNEL),true)
include $(COMMON_PATH)/mainline/BoardConfigMainline.mk
endif
