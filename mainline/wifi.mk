#
# Wi-Fi on the mainline kernel: BCM4335 on sdcc3 (SDIO) with brcmfmac,
# nl80211. Included from mainline.mk.
#
# Chain: ice4 FPGA (firmware below) -> WLAN_EN (wifi_pwrseq) -> sdcc3 finds
# the SDIO card -> ueventd loads brcmfmac by modalias (mainline/ueventd.rc)
# -> brcmfmac loads firmware + nvram from /vendor/firmware/brcm -> wlan0.
#

# The ICE40 bitstream of the ice4 FPGA goes into the boot ramdisk, see
# mainline.mk.

# brcmfmac asks for brcm/brcmfmac4335-sdio.{bin,txt} (the board-specific
# brcmfmac4335-sdio.samsung,jflte.* names first). The firmware is the stock
# FullMAC image bcmdhd ran on 3.4: 4335b0 SDIO, 6.30.171, BCDC protocol.
PRODUCT_COPY_FILES += \
    vendor/samsung/jf-common/proprietary/vendor/etc/wifi/bcmdhd_sta.bin:$(TARGET_COPY_OUT_VENDOR)/firmware/brcm/brcmfmac4335-sdio.bin \
    device/samsung/jf-common/configs/nvram_net.txt:$(TARGET_COPY_OUT_VENDOR)/firmware/brcm/brcmfmac4335-sdio.txt

# wpa_supplicant.conf: the AOSP template (wpa_supplicant_conf.sh strips its
# comments; the result is the same). The bcmdhd module that installs it is
# disabled without BOARD_WLAN_DEVICE=bcmdhd.
PRODUCT_COPY_FILES += \
    external/wpa_supplicant_8/wpa_supplicant/wpa_supplicant_template.conf:$(TARGET_COPY_OUT_VENDOR)/etc/wifi/wpa_supplicant.conf

# MAC address from /efs/wifi/.mac.info.
PRODUCT_COPY_FILES += \
    $(MAINLINE_PATH)/init.jf-wifi.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.jf-wifi.rc \
    $(MAINLINE_PATH)/jf-wifi-mac.sh:$(TARGET_COPY_OUT_VENDOR)/bin/jf-wifi-mac.sh

# No Wi-Fi vendor HAL: jf-common.mk leaves android.hardware.wifi-service
# (and the bcmdhd macloader) out for mainline. With libwifi-hal-fallback the
# AIDL HAL would come up without any chip; without the HAL the framework
# takes wlan0 from wifi.interface (system_prop.mk) and works through
# wificond and wpa_supplicant. wpa_supplicant and hostapd keep the bcmdhd
# private lib of BoardConfigCommon.mk: its DRIVER commands fail with
# EOPNOTSUPP on brcmfmac, which the framework only logs.
#
# P2P: the nl80211 P2P device of wlan0 (brcmfmac supports it), as on Pixels.
PRODUCT_VENDOR_PROPERTIES += \
    wifi.direct.interface=p2p-dev-wlan0
