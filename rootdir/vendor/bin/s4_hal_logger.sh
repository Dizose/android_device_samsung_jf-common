#!/system/bin/sh
# S4 Android 16 HAL startup diagnostic logger.
# Runs once after boot_completed, writes to /data/misc/s4_hal_log.txt.
# Pull with: adb pull /data/misc/s4_hal_log.txt

LOG=/data/misc/s4_hal_log.txt
mkdir -p /data/misc
exec > "$LOG" 2>&1

echo "========================================"
echo "S4 HAL Diagnostic Log"
echo "Date: $(date)"
echo "Build: $(getprop ro.build.description)"
echo "========================================"
echo ""

echo "--- KERNEL ---"
uname -a
echo ""

echo "--- BOOT REASON ---"
getprop ro.boot.bootreason
getprop sys.boot_completed
echo ""

echo "--- CRITICAL SERVICE STATES ---"
for svc in \
    audioserver \
    vendor.audio-hal \
    hwservicemanager \
    servicemanager \
    vendor.radio-compat \
    rild \
    vendor.gps \
    wificond \
    wpa_supplicant \
    vendor.bluetooth \
    adbd \
    surfaceflinger \
    zygote \
    zygote64; do
    state=$(getprop init.svc.$svc 2>/dev/null)
    printf "  %-30s %s\n" "$svc" "${state:-NOT_DEFINED}"
done
echo ""

echo "--- HAL SERVICE PROPERTIES ---"
getprop | grep -E "^.init.svc.vendor|^.init.svc.android.hardware" | sort
echo ""

echo "--- RADIO HAL ---"
getprop | grep -E "gsm\.|ril\.|radio\.|telephony\." | sort
echo ""

echo "--- WIFI STATE ---"
getprop | grep -E "wifi\.|wlan\." | sort
getprop init.svc.wificond
getprop init.svc.wpa_supplicant
echo ""

echo "--- BLUETOOTH STATE ---"
getprop | grep -E "bluetooth\.|bt\." | sort
echo ""

echo "--- GNSS/GPS STATE ---"
getprop | grep -E "gps\.|gnss\." | sort
getprop init.svc.vendor.gps
echo ""

echo "--- AUDIO STATE ---"
getprop | grep -E "audio\." | sort
getprop init.svc.audioserver
getprop init.svc.vendor.audio-hal
echo ""

echo "--- REGISTERED HIDL SERVICES ---"
# Try lshal if available
lshal 2>/dev/null || echo "(lshal not available)"
echo ""

echo "--- VINTF DEVICE MANIFEST ---"
cat /vendor/etc/vintf/manifest.xml 2>/dev/null || echo "(not found)"
echo ""

echo "--- LOGCAT: HAL CRASHES (last 500 lines) ---"
logcat -d -b crash -v threadtime 2>/dev/null | tail -n 100
echo ""

echo "--- LOGCAT: HIDL/AIDL REGISTRATION ERRORS ---"
logcat -d -v threadtime 2>/dev/null | grep -E \
    "hwservicemanager|servicemanager|IRadio|IGnss|IWifi|IBluetooth|IAudio|HIDL|AIDL|hal.*fail|fail.*hal|Cannot.*register|No such|not found|DEAD" \
    | tail -n 200
echo ""

echo "--- LOGCAT: RADIO/RIL ---"
logcat -d -v threadtime -s RILJ:* RIL:* AT:* radio-compat:* 2>/dev/null | tail -n 100
echo ""

echo "--- LOGCAT: WIFI ---"
logcat -d -v threadtime -s wificond:* WifiHAL:* wpa_supplicant:* android.hardware.wifi:* 2>/dev/null | tail -n 100
echo ""

echo "--- LOGCAT: BLUETOOTH ---"
logcat -d -v threadtime -s bt_vendor:* android.hardware.bluetooth:* BluetoothHci:* 2>/dev/null | tail -n 100
echo ""

echo "--- LOGCAT: GPS/GNSS ---"
logcat -d -v threadtime -s GnssHAL*:* android.hardware.gnss:* gps:* 2>/dev/null | tail -n 100
echo ""

echo "--- LOGCAT: AUDIO ---"
logcat -d -v threadtime -s audio_hw_primary:* AudioFlinger:* android.hardware.audio:* 2>/dev/null | tail -n 100
echo ""

echo "--- DMESG: ERRORS/WARNINGS ---"
dmesg 2>/dev/null | grep -E "BUG|panic|ERROR|error|WARN|fail|GNSS|wifi|bluetooth|BT|rfkill|ttyHS" \
    | tail -n 150
echo ""

echo "--- DMESG: USB/ADB ---"
dmesg 2>/dev/null | grep -E "android_usb|f_fs|functionfs|gadget|adb|mtp|UsbFfs" | tail -n 50
echo ""

echo "========================================"
echo "Log complete: $(date)"
echo "Pull with: adb pull /data/misc/s4_hal_log.txt"
echo "========================================"
