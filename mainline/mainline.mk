#
# Product settings for the mainline Linux kernel. Included from jf-common.mk
# when JF_MAINLINE_KERNEL=true.
#

MAINLINE_PATH := device/samsung/jf-common/mainline

# Graphics: Mesa freedreno + minigbm (msm backend) + drm_hwcomposer.
# The Qualcomm KGSL blobs (libEGL_adreno, gralloc.msm8960) need the 3.4
# kernel and stay unused.
PRODUCT_PACKAGES += \
    android.hardware.composer.hwc3-service.drm \
    android.hardware.graphics.allocator-service.minigbm \
    mapper.minigbm \
    libEGL_mesa \
    libGLESv1_CM_mesa \
    libGLESv2_mesa \
    libgallium_dri

# Mesa module names follow external/mesa3d/android/Android.mk; Mesa < 24.1
# builds libglapi + dri/msm_dri.so instead of libgallium_dri.
PRODUCT_VENDOR_PROPERTIES += \
    ro.hardware.egl=mesa

# Android HALs: AIDL only (target-level 202504, see manifest.xml and
# ARCHITECTURE.md). jf-common.mk leaves its HIDL HALs of the 3.4 kernel out.
# Each HAL declares itself through its own VINTF fragment.

# Audio: our AIDL HAL (hal/audio over hw/audio, apq8064-tabla card).
PRODUCT_PACKAGES += \
    android.hardware.audio.service-aidl.jf \
    jfaudio_tool
PRODUCT_COPY_FILES += \
    $(MAINLINE_PATH)/config/audio/audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_configuration.xml \
    $(MAINLINE_PATH)/config/audio/mixer_paths_tabla.xml:$(TARGET_COPY_OUT_VENDOR)/etc/mixer_paths_tabla.xml

# Bluetooth: AOSP default HAL over the HCI user channel (hci_uart, BCM4335).
PRODUCT_PACKAGES += \
    android.hardware.bluetooth-service.default

# DRM: ClearKey only (no TrustZone in mainline).
PRODUCT_PACKAGES += \
    android.hardware.drm-service.clearkey

# Keys and lock screen: software KeyMint and Gatekeeper (no TrustZone).
PRODUCT_PACKAGES += \
    com.android.hardware.gatekeeper.nonsecure \
    android.hardware.security.keymint-service.nonsecure

# Lights: Lineage HAL, finds /sys/class/backlight and the an30259a LEDs.
PRODUCT_PACKAGES += \
    android.hardware.light-service.lineage

# Power: no hints to act on yet (schedutil does the work); the AOSP HAL
# keeps PowerManager happy. Later: power-libperfmgr + config/power.
PRODUCT_PACKAGES += \
    android.hardware.power-service.example

# USB: AOSP HAL for UsbManager; adb runs on the configfs gadget of
# init.jf-mainline.rc.
PRODUCT_PACKAGES += \
    android.hardware.usb-service.example

# Vibrator: our HAL (hal/vibrator over hw/vibrator, input force feedback of
# max77693-haptic).
PRODUCT_PACKAGES += \
    android.hardware.vibrator-service.jf-mainline \
    jfvibrator_tool
PRODUCT_VENDOR_PROPERTIES += \
    ro.vendor.vibrator.ff_device=max77693-haptic

# Wi-Fi: brcmfmac (BCM4335) over nl80211.
$(call inherit-product, $(MAINLINE_PATH)/wifi.mk)

# apexd waits 1 s for each APEX dm-verity device by default. On the v11 test
# boot the conscrypt and media APEXes missed that, zygote then failed with
# NoClassDefFoundError. Give it 5 s.
PRODUCT_VENDOR_PROPERTIES += \
    apexd.config.dm_create.timeout=5000

# fstab with /dev/block/by-name (mainline device names).
PRODUCT_COPY_FILES += \
    $(MAINLINE_PATH)/fstab.qcom:$(TARGET_COPY_OUT_VENDOR)/etc/fstab.qcom \
    $(MAINLINE_PATH)/fstab.ramdisk:$(TARGET_COPY_OUT_RAMDISK)/fstab.qcom \
    $(MAINLINE_PATH)/init.jf-mainline.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.jf-mainline.rc \
    $(MAINLINE_PATH)/jf-bootlog.sh:$(TARGET_COPY_OUT_VENDOR)/bin/jf-bootlog.sh \
    $(MAINLINE_PATH)/ueventd.rc:$(TARGET_COPY_OUT_VENDOR)/etc/ueventd.rc \
    $(MAINLINE_PATH)/init.insmod.cfg:$(TARGET_COPY_OUT_VENDOR)/etc/init.insmod.cfg

# Firmware that built-in drivers request at probe, before /vendor is mounted:
# from the ramdisk (/lib/firmware) they get it at the first try. Without it
# the Adreno waited for SurfaceFlinger and the ice4 FPGA (Wi-Fi reset and
# Bluetooth GPIOs) failed to probe for good. ice4.bin is extracted from the
# stock firmware by firmware/extract-ice4.py and is not in this repository.
PRODUCT_COPY_FILES += \
    vendor/samsung/jf-common/proprietary/vendor/firmware/a300_pm4.fw:$(TARGET_COPY_OUT_RAMDISK)/lib/firmware/qcom/a300_pm4.fw \
    vendor/samsung/jf-common/proprietary/vendor/firmware/a300_pfp.fw:$(TARGET_COPY_OUT_RAMDISK)/lib/firmware/qcom/a300_pfp.fw
ifneq ($(wildcard $(MAINLINE_PATH)/firmware/samsung/ice4.bin),)
PRODUCT_COPY_FILES += \
    $(MAINLINE_PATH)/firmware/samsung/ice4.bin:$(TARGET_COPY_OUT_RAMDISK)/lib/firmware/samsung/ice4.bin
endif

# The legacy-kernel workarounds in patches/ (no-op BPF maps for netd,
# system_server, lmkd, gpuservice) stay on for now: init still mounts the
# cgroup v1 hierarchies of the 3.4 setup, so netd turns BPF off ("cgroup v2
# is unavailable") and real BPF maps would not be there. The v11 test ran the
# 3.4 ROM on Linux 7.2 like this and netd and zygote came up. Both values sit
# in /system/build.prop and can be changed from TWRP. For real eBPF: cgroup
# v2, ro.s4.legacy_kernel=false and
# patches/mainline/packages_modules_Connectivity.patch (32-bit Arm kernel in
# NetBpfLoad, gated by ro.s4.mainline_kernel).
PRODUCT_SYSTEM_PROPERTIES += \
    ro.s4.legacy_kernel=true \
    ro.s4.mainline_kernel=true
