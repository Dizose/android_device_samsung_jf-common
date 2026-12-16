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

# fstab with /dev/block/by-name (mainline device names).
PRODUCT_COPY_FILES += \
    $(MAINLINE_PATH)/fstab.qcom:$(TARGET_COPY_OUT_VENDOR)/etc/fstab.qcom \
    $(MAINLINE_PATH)/fstab.ramdisk:$(TARGET_COPY_OUT_RAMDISK)/fstab.qcom \
    $(MAINLINE_PATH)/init.jf-mainline.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.jf-mainline.rc

# The legacy-kernel workarounds in patches/ stay off; BPF, userfaultfd and
# cgroup v2 are real on mainline. NetBpfLoad needs this to accept a 32-bit
# Arm kernel (patches/mainline/packages_modules_Connectivity.patch).
PRODUCT_SYSTEM_PROPERTIES += \
    ro.s4.legacy_kernel=false \
    ro.s4.mainline_kernel=true
