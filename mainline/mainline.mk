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

# Audio: audio.primary.msm8960 needs the msm headers of the 3.4 kernel
# (msm_audio_acdb.h, voice_params.h) and is left out in jf-common.mk. Until
# there is an audio HAL for the mainline wcd9310 card, the libhardware stub
# keeps audioserver and the audio policy running (no sound).
# Bluetooth: the kernel brings up the BCM4335 (hci_uart serdev + btbcm,
# firmware brcm/BCM4335*.hcd) as hci0. The AOSP default AIDL HAL hands it
# to the Android stack through the HCI user channel.
PRODUCT_PACKAGES += \
    android.hardware.bluetooth-service.default

# Lights: notification LED and backlight through the LED and backlight
# classes (LineageOS generic AIDL HAL).
PRODUCT_PACKAGES += \
    android.hardware.light-service.lineage

PRODUCT_PACKAGES += \
    audio.primary.default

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
