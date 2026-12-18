#
# Board settings for the mainline Linux kernel (APQ8064 community tree +
# jflte drivers) instead of the Samsung 3.4 kernel.
#
# Enable with JF_MAINLINE_KERNEL=true in the environment before lunch:
#     export JF_MAINLINE_KERNEL=true
#
# Kernel tree: https://github.com/Dizose/linux branch jflte/android,
# checked out at kernel/samsung/jf-mainline (see mainline/README.md).
#

# Kernel
TARGET_KERNEL_SOURCE := kernel/samsung/jf-mainline
TARGET_KERNEL_CONFIG := qcom-apq8064_defconfig jflte_android.config
TARGET_KERNEL_RECOVERY_CONFIG :=
TARGET_KERNEL_CLANG_COMPILE := true
# The kernel is XZ-compressed to fit the 10 MiB boot partition; the xz in
# prebuilts/build-tools has no ARM filter, so use the one of the host.
TARGET_KERNEL_ADDITIONAL_FLAGS := LLVM=1 LLVM_IAS=1 XZ=/usr/bin/xz

# The Samsung aboot has no device tree support: append the DTB to zImage.
BOARD_KERNEL_IMAGE_NAME := zImage
BOARD_KERNEL_APPEND_DTBS := qcom/qcom-apq8064-samsung-jflte.dtb

# Mainline calls the eMMC controller soc/12400000.mmc; init uses this to
# create /dev/block/by-name. No msm_rtb / ehci-hcd options on mainline.
# The kernel loads firmware itself (no usermode helper): the Adreno
# a300_pm4/a300_pfp files and the rest are in /vendor/firmware.
BOARD_KERNEL_CMDLINE := \
    androidboot.hardware=qcom \
    androidboot.boot_devices=soc/12400000.mmc \
    androidboot.selinux=permissive \
    console=tty0 \
    printk.devkmsg=on \
    firmware_class.path=/vendor/firmware

# Kernel modules go to /vendor/lib/modules. ueventd loads the drivers of
# the devices in the DT by modalias; these have no device to ask for them
# and are loaded by init.jf-mainline.rc (modprobe --all=modules.load).
# dummy: netd sets up dummy0.
BOARD_VENDOR_KERNEL_MODULES_LOAD := dummy

# Graphics: Mesa (freedreno, Adreno 320) built with meson in the tree.
BOARD_MESA3D_USES_MESON_BUILD := true
BOARD_MESA3D_GALLIUM_DRIVERS := freedreno
BOARD_MESA3D_VULKAN_DRIVERS :=

# VINTF: target level 202504, AIDL only; the HALs declare themselves.
DEVICE_MANIFEST_FILE := $(COMMON_PATH)/mainline/manifest.xml
DEVICE_MATRIX_FILE := $(COMMON_PATH)/mainline/compatibility_matrix.xml

# SELinux labels for Mesa, minigbm and drm_hwcomposer.
BOARD_VENDOR_SEPOLICY_DIRS += $(COMMON_PATH)/mainline/sepolicy/vendor

# Wi-Fi: brcmfmac (nl80211) instead of Broadcom's bcmdhd. Nothing to
# insmod (ueventd loads brcmfmac for the SDIO card) and no dhd
# firmware_path parameter to switch STA/AP firmware. bcmdhd's private
# driver commands and vendor HAL do not exist on brcmfmac: use the plain
# nl80211 wpa_supplicant/hostapd and the fallback legacy Wi-Fi HAL that
# generic mainline devices use.
# BOARD_WLAN_DEVICE is a Soong config variable with a fixed list of values
# (no "brcmfmac"); empty selects libwifi-hal-fallback.
BOARD_WLAN_DEVICE :=
BOARD_HOSTAPD_PRIVATE_LIB :=
BOARD_WPA_SUPPLICANT_PRIVATE_LIB :=
WIFI_DRIVER_FW_PATH_PARAM :=
WIFI_DRIVER_FW_PATH_STA :=
WIFI_DRIVER_FW_PATH_AP :=
WIFI_DRIVER_MODULE_PATH :=
WIFI_DRIVER_MODULE_NAME :=

# Lights: the LineageOS AIDL HAL finds the an30259a notification LED
# (red/green/blue:status) by name. The magna panel registers its backlight
# under its DSI device name, so let the HAL scan /sys/class/backlight.
$(call soong_config_set_bool,lineagelight,scan_for_backlight_devices,true)
