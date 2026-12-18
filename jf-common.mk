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

$(LOCAL_PATH) := device/samsung/jf-common

# Galaxy S4 uses a traditional, non-A/B partition layout.
AB_OTA_UPDATER := false

# Shipping API level
# Galaxy S4 launched with Android 4.3 (API 18).
PRODUCT_SHIPPING_API_LEVEL := 18

# Mainline Linux kernel instead of the Samsung 3.4 one:
#     export JF_MAINLINE_KERNEL=true
# before lunch. See mainline/README.md.
JF_MAINLINE_KERNEL ?= false
ifeq ($(JF_MAINLINE_KERNEL),true)
$(call inherit-product, $(LOCAL_PATH)/mainline/mainline.mk)
endif

# ART: kernel 3.4 has no userfaultfd, so the runtime always falls back to the
# CC collector. With the default (kernel version unknown at build time) the
# boot image and every odex are compiled for CMC, get rejected on device and
# all Java code ends up interpreted. Build everything for CC.
PRODUCT_ENABLE_UFFD_GC := false

# Read manifest feature flags from shipped protos: this device has no /metadata.
PRODUCT_RELEASE_CONFIG_MAPS += device/samsung/jf-common/configs/release/release_config_map.textproto

# Get non-open-source specific aspects if available
$(call inherit-product, vendor/samsung/jf-common/jf-common-vendor.mk)

# Soong
PRODUCT_SOONG_NAMESPACES += $(LOCAL_PATH)
PRODUCT_SOONG_NAMESPACES += hardware/qcom-caf/msm8960/display
PRODUCT_SOONG_NAMESPACES += hardware/broadcom/libbt

# Overlay
DEVICE_PACKAGE_OVERLAYS += $(LOCAL_PATH)/overlay

# Always preopt extracted APKs to prevent extracting out of the APK
# for gms modules.
PRODUCT_ALWAYS_PREOPT_EXTRACTED_APK := true

# System Server
PRODUCT_SYSTEM_SERVER_COMPILER_FILTER := speed-profile

# The target has no boot jars to check
SKIP_BOOT_JARS_CHECK := true

# Permissions
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.audio.low_latency.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.audio.low_latency.xml \
    frameworks/native/data/etc/android.hardware.bluetooth_le.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.bluetooth_le.xml \
    frameworks/native/data/etc/android.hardware.camera.flash-autofocus.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.flash-autofocus.xml \
    frameworks/native/data/etc/android.hardware.camera.front.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.front.xml \
    frameworks/native/data/etc/android.hardware.location.gps.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.location.gps.xml \
    frameworks/native/data/etc/android.hardware.nfc.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.nfc.xml \
    frameworks/native/data/etc/android.hardware.nfc.hce.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.nfc.hce.xml \
    frameworks/native/data/etc/android.hardware.sensor.ambient_temperature.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.ambient_temperature.xml \
    frameworks/native/data/etc/android.hardware.sensor.barometer.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.barometer.xml \
    frameworks/native/data/etc/android.hardware.sensor.gyroscope.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.gyroscope.xml \
    frameworks/native/data/etc/android.hardware.sensor.light.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.light.xml \
    frameworks/native/data/etc/android.hardware.sensor.proximity.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.proximity.xml \
    frameworks/native/data/etc/android.hardware.sensor.relative_humidity.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.relative_humidity.xml \
    frameworks/native/data/etc/android.hardware.sensor.stepcounter.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.stepcounter.xml \
    frameworks/native/data/etc/android.hardware.sensor.stepdetector.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.stepdetector.xml \
    frameworks/native/data/etc/android.hardware.touchscreen.multitouch.jazzhand.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.touchscreen.multitouch.jazzhand.xml \
    frameworks/native/data/etc/android.hardware.usb.accessory.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.usb.accessory.xml \
    frameworks/native/data/etc/android.hardware.usb.host.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.usb.host.xml \
    frameworks/native/data/etc/android.hardware.wifi.direct.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.direct.xml \
    frameworks/native/data/etc/android.hardware.wifi.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.xml \
    frameworks/native/data/etc/android.software.sip.voip.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.sip.voip.xml \
    frameworks/native/data/etc/aosp_excluded_hardware.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/aosp_excluded_hardware.xml \
    frameworks/native/data/etc/handheld_core_hardware.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/handheld_core_hardware.xml

# AAPT
# Device uses extra-extra-high-density artwork where available
PRODUCT_AAPT_CONFIG := normal
PRODUCT_AAPT_PREF_CONFIG := xxhdpi

# HIDL
PRODUCT_ENFORCE_VINTF_MANIFEST_OVERRIDE := true

# HIDL 6.0 is supported by Android 16's audio service and wraps the legacy audio module.
PRODUCT_PACKAGES += \
    audio.r_submix.default \
    audio.usb.default \
    libaudio-resampler \
    libqcomvoiceprocessing

# Needs the msm audio headers of the 3.4 kernel; mainline/mainline.mk has
# the replacement.
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.audio@6.0-impl \
    android.hardware.audio.service \
    android.hardware.audio.effect@6.0-impl \
    audio.primary.msm8960
endif

# Audio configuration
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/audio/audio_effects.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_effects.xml \
    $(LOCAL_PATH)/audio/audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_configuration.xml \
    $(LOCAL_PATH)/audio/usb_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/usb_audio_policy_configuration.xml

PRODUCT_COPY_FILES += \
    frameworks/av/services/audiopolicy/config/a2dp_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/a2dp_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/audio_policy_volumes.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_volumes.xml \
    frameworks/av/services/audiopolicy/config/default_volume_tables.xml:$(TARGET_COPY_OUT_VENDOR)/etc/default_volume_tables.xml \
    frameworks/av/services/audiopolicy/config/r_submix_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/r_submix_audio_policy_configuration.xml

ifneq ($(findstring jactivelte,$(TARGET_PRODUCT)),)
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/audio/audio_platform_info_jactive.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_platform_info.xml \
    $(LOCAL_PATH)/audio/mixer_paths_jactive.xml:$(TARGET_COPY_OUT_VENDOR)/etc/mixer_paths.xml
else ifneq ($(findstring jfvelte,$(TARGET_PRODUCT)),)
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/audio/audio_platform_info.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_platform_info.xml \
    $(LOCAL_PATH)/audio/mixer_paths_jfvelte.xml:$(TARGET_COPY_OUT_VENDOR)/etc/mixer_paths.xml
else
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/audio/audio_platform_info.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_platform_info.xml \
    $(LOCAL_PATH)/audio/mixer_paths_jflte.xml:$(TARGET_COPY_OUT_VENDOR)/etc/mixer_paths.xml
endif

# BCM4335 requires libbt-vendor power, UART and firmware initialization.
# The framework supports HIDL 1.1 through its legacy HCI backend.
# On mainline the kernel owns the UART (hci_uart + btbcm): mainline.mk
# installs the AIDL HAL instead.
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.bluetooth@1.1-service \
    libbt-vendor
endif

# Camera
# Android 12+ cameraserver only accepts HAL3 devices. camera.msm8960 is the
# HAL3on1 adapter (camera/hal3on1) which drives the HAL1 stack:
# camera.legacy.msm8960 (CameraWrapper) -> camera.vendor.msm8960 (blob).
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.camera.provider@2.4-impl \
    camera.device@3.2-impl \
    camera.device@3.3-impl \
    camera.msm8960 \
    camera.legacy.msm8960 \
    libcamera_client.jf-vendor \
    libsensorndkbridge \
    Aperture
endif

# Display (Qualcomm KGSL/MDP HALs, 3.4 kernel only; mainline uses Mesa,
# see mainline/mainline.mk)
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.graphics.allocator@2.0-impl \
    android.hardware.graphics.allocator@2.0-service \
    android.hardware.graphics.composer@2.1-service \
    android.hardware.graphics.mapper@2.0-impl \
    android.hardware.memtrack@1.0-impl \
    android.hardware.memtrack@1.0-service \
    copybit.msm8960 \
    gralloc.msm8960 \
    hwcomposer.msm8960 \
    memtrack.msm8960
endif

# DRM
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.drm@1.0-impl \
    android.hardware.drm@1.0-service
endif

# fastbootd
PRODUCT_PACKAGES += \
    fastbootd

# Filesystem tools
PRODUCT_PACKAGES += \
    resize2fs_static

ifeq ($(findstring jactivelte,$(TARGET_PRODUCT)),)
# FlipFlap
PRODUCT_PACKAGES += \
    FlipFlap
endif

# GPS/GNSS - HIDL 1.0 passthrough wrapping legacy gps.msm8960.so C HAL.
# Android 16 at target-level=5 has no minimum GNSS HAL version requirement (cm.5.xml is kernel-only).
# Upgrading to 2.1 service would use a mock/template impl and break real GPS.
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.gnss@1.0-impl \
    android.hardware.gnss@1.0-service \
    gps.conf \
    gps.msm8960 \
    sap.conf
endif

# Radio: AIDL-capable libril (ril/, from cuttlefish reference-libril) + rild
# that loads the Samsung QC RIL blob via vendor.rild.libpath.
# Mainline: the MDM9215 is not up yet, and this rild declares radio AIDL
# version 1, which FCM 202504 no longer accepts (needs 3+).
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    libril.jf \
    rild.jf
endif

PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/sec_config:$(TARGET_COPY_OUT_VENDOR)/etc/sec_config

# Keylayouts
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/keylayout/gpio-keys.kl:$(TARGET_COPY_OUT_VENDOR)/usr/keylayout/gpio-keys.kl \
    $(LOCAL_PATH)/keylayout/sec_touchkey.kl:$(TARGET_COPY_OUT_VENDOR)/usr/keylayout/sec_touchkey.kl

# Keymaster
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.keymaster@3.0-impl \
    android.hardware.keymaster@3.0-service
endif

# Gatekeeper
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.gatekeeper@1.0-service.software
endif

# Lights (mainline.mk: LineageOS AIDL lights HAL on the LED class)
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.light@2.0-impl \
    android.hardware.light@2.0-service \
    lights.msm8960
endif

# LiveDisplay
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    vendor.lineage.livedisplay-service.jf
endif

# Media
PRODUCT_COPY_FILES += \
    frameworks/av/media/libstagefright/data/media_codecs_google_audio.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_google_audio.xml \
    frameworks/av/media/libstagefright/data/media_codecs_google_telephony.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_google_telephony.xml \
    frameworks/av/media/libstagefright/data/media_codecs_google_video_le.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_google_video_le.xml \
    $(LOCAL_PATH)/media/media_codecs.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs.xml \
    $(LOCAL_PATH)/media/media_codecs_google_performance.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_google_performance.xml \
    $(LOCAL_PATH)/media/media_codecs_performance.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_performance.xml \
    $(LOCAL_PATH)/media/media_profiles_V1_0.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_profiles_V1_0.xml

# NFC packages
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.nfc@1.0-impl \
    android.hardware.nfc@1.0-service \
    nfc_nci.msm8960 \
    NfcNci \
    Tag
endif

PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/libnfc-nci.conf:$(TARGET_COPY_OUT_VENDOR)/etc/libnfc-nci.conf

# OMX
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    libmm-omxcore \
    libOmxCore \
    libstagefrighthw
endif

# The Qualcomm OMX components drive /dev/msm_vidc_* and the qdsp6 audio
# encoders of the 3.4 kernel and need its msm headers (msm_vidc_dec.h,
# msm_audio.h, msm_kgsl.h). Mainline has a V4L2 codec driver instead.
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    libc2dcolorconvert \
    libOmxVdec \
    libOmxVenc \
    libOmxAacEnc \
    libOmxAmrEnc \
    libOmxEvrcEnc \
    libOmxQcelp13Enc
endif

# Power
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.power@1.1-service.jf \
    S4Kernel
endif
# Note: do not add android.hardware.power-service.example: the framework
# prefers AIDL IPower, so the no-op example HAL would swallow all
# interaction/launch boost hints meant for the jf HAL.

# Ramdisk
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/rootdir/fstab.qcom:$(TARGET_COPY_OUT_VENDOR)/etc/fstab.qcom \
    $(LOCAL_PATH)/rootdir/fstab.ramdisk:$(TARGET_COPY_OUT_RAMDISK)/fstab.qcom
endif
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/rootdir/init.qcom.power.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/hw/init.qcom.power.rc \
    $(LOCAL_PATH)/rootdir/init.qcom.power.rc:recovery/root/init.recovery.qcom.rc \
    $(LOCAL_PATH)/rootdir/init.qcom.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/hw/init.qcom.rc \
    $(LOCAL_PATH)/rootdir/init.qcom.usb.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/hw/init.qcom.usb.rc \
    $(LOCAL_PATH)/rootdir/s4-bootwatch.sh:$(TARGET_COPY_OUT_VENDOR)/bin/s4-bootwatch.sh \
    $(LOCAL_PATH)/rootdir/s4-boot-timeout.sh:$(TARGET_COPY_OUT_VENDOR)/bin/s4-boot-timeout.sh \
    $(LOCAL_PATH)/rootdir/s4-usb-reconnect.sh:$(TARGET_COPY_OUT_VENDOR)/bin/s4-usb-reconnect.sh \
    $(LOCAL_PATH)/rootdir/vendor/bin/s4_hal_logger.sh:$(TARGET_COPY_OUT_VENDOR)/bin/s4_hal_logger.sh \
    $(LOCAL_PATH)/rootdir/vendor/bin/s4_kernelctl.sh:$(TARGET_COPY_OUT_VENDOR)/bin/s4_kernelctl.sh

# Kernel Modules
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/rootdir/init.insmod.sh:$(TARGET_COPY_OUT_VENDOR)/bin/init.insmod.sh

# The 3.4 kernel's device nodes and /system/lib/modules list; mainline.mk
# has a ueventd.rc that loads modules by modalias and an empty insmod list.
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/rootdir/ueventd.qcom.rc:$(TARGET_COPY_OUT_VENDOR)/ueventd.rc \
    $(LOCAL_PATH)/configs/init.insmod.cfg:$(TARGET_COPY_OUT_VENDOR)/etc/init.insmod.cfg
endif

# Health HAL
PRODUCT_PACKAGES += \
    android.hardware.health-service.example

# RenderScript
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.renderscript@1.0-impl
endif

# Seccomp Policy
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/seccomp_policy/mediacodec.policy:$(TARGET_COPY_OUT_VENDOR)/etc/seccomp_policy/mediacodec.policy

# Sensors
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.sensors@1.0-impl.jf \
    android.hardware.sensors@1.0-service.jf
endif

PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/_hals.conf:$(TARGET_COPY_OUT_VENDOR)/etc/sensors/_hals.conf

# System Properties
$(call inherit-product, $(LOCAL_PATH)/system_prop.mk)

# Call jf system debug props
#$(call inherit-product, $(LOCAL_PATH)/system_prop_debug.mk)

# Thermal
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/thermal-engine-8064ab.conf:$(TARGET_COPY_OUT_VENDOR)/etc/thermal-engine-8064ab.conf

ifeq ($(findstring jactivelte,$(TARGET_PRODUCT)),)
# Touch
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    vendor.lineage.touch-service.jf
endif
endif

# USB
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.usb@1.0-service.jf
endif

# Vibrator
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    android.hardware.vibrator-service.jf
endif

# Wifi
PRODUCT_PACKAGES += \
    android.hardware.wifi-service \
    macloader \
    hostapd \
    libwpa_client \
    wificond \
    wpa_supplicant

# The bcmdhd wpa_supplicant.conf module only exists with BOARD_WLAN_DEVICE
# bcmdhd; mainline/wifi.mk installs the same template for brcmfmac.
ifneq ($(JF_MAINLINE_KERNEL),true)
PRODUCT_PACKAGES += \
    wpa_supplicant.conf
endif

PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/nvram_net.txt:$(TARGET_COPY_OUT_VENDOR)/etc/wifi/nvram_net.txt \
    $(LOCAL_PATH)/configs/p2p_supplicant_overlay.conf:$(TARGET_COPY_OUT_VENDOR)/etc/wifi/p2p_supplicant_overlay.conf \
    $(LOCAL_PATH)/configs/wpa_supplicant_overlay.conf:$(TARGET_COPY_OUT_VENDOR)/etc/wifi/wpa_supplicant_overlay.conf


# Common Qualcomm
$(call inherit-product, device/samsung/qcom-common/qcom-common.mk)
