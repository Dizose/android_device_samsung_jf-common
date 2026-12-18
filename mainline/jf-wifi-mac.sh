#!/system/bin/sh
#
# Mainline kernel only (started by init.jf-wifi.rc). Gives wlan0 the MAC
# address of this phone.
#
# brcmfmac takes the MAC from the nvram, and nvram_net.txt only carries the
# Broadcom placeholder 00:90:4c:c5:12:38. The real one is in
# /efs/wifi/.mac.info (written by Samsung at the factory, also used by the
# 3.4 ROM). Without a Wi-Fi vendor HAL the framework never changes the MAC,
# so setting it once while wlan0 is still down is enough.

mac_file=/efs/wifi/.mac.info

log() { echo "jf-wifi-mac: $*" > /dev/kmsg; }

if [ ! -r $mac_file ]; then
    log "$mac_file missing, keeping the nvram MAC"
    exit 0
fi
mac=$(tr -d ' \r\n' < $mac_file | tr 'ABCDEF' 'abcdef')
if ! echo "$mac" | grep -qE '^([0-9a-f]{2}:){5}[0-9a-f]{2}$'; then
    log "bad MAC '$mac' in $mac_file, keeping the nvram MAC"
    exit 0
fi

# brcmfmac is loaded by ueventd when sdcc3 finds the SDIO card; the
# firmware download takes a few seconds after that.
i=0
while [ ! -e /sys/class/net/wlan0 ] && [ $i -lt 60 ]; do
    sleep 1
    i=$((i + 1))
done
if [ ! -e /sys/class/net/wlan0 ]; then
    log "no wlan0 after ${i}s (brcmfmac not loaded or no SDIO card)"
    exit 0
fi

# brcmfmac does not allow changing the address of a running interface.
flags=$(cat /sys/class/net/wlan0/flags)
if [ $((flags & 1)) -ne 0 ]; then
    log "wlan0 is already up, not changing its MAC"
    exit 0
fi

if /system/bin/ip link set dev wlan0 address "$mac"; then
    log "wlan0 MAC set from $mac_file"
else
    log "setting the wlan0 MAC failed"
fi
