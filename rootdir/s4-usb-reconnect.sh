#!/system/bin/sh

usb=/sys/class/android_usb/android0
log_file=/data/local/tmp/s4-usb-reconnect.log
attempt=0

record() {
    message="uptime=$(cat /proc/uptime) attempt=$attempt $*"
    echo "S4 USB reconnect: $message"
    if [ -d /data/local/tmp ]; then
        printf '%s\n' "$message" >> "$log_file"
    fi
}

# The old msm_hsusb gadget can stay disconnected after a warm reboot with
# the cable in place. Retry only during the diagnostic boot and only while
# no configured USB connection exists.
while [ "$attempt" -lt 24 ]; do
    sleep 15 || exit 1
    [ "$(getprop sys.boot_completed)" = "1" ] && exit 0

    config=$(getprop sys.usb.config)
    case "$config" in
        adb|*,adb) ;;
        *) continue ;;
    esac
    [ "$(getprop sys.usb.ffs.ready)" = "1" ] || continue
    [ -w "$usb/enable" ] || continue

    state=$(cat "$usb/state" 2>/dev/null)
    [ "$state" = "CONFIGURED" ] && exit 0
    attempt=$((attempt + 1))
    record "state=$state config=$config enable=$(cat "$usb/enable" 2>/dev/null) resetting gadget"
    if ! echo 0 > "$usb/enable"; then
        record 'failed to disable gadget'
        continue
    fi
    sleep 1 || exit 1
    if ! echo 1 > "$usb/enable"; then
        record 'failed to enable gadget'
    fi
done

record "gave up state=$(cat "$usb/state" 2>/dev/null) config=$(getprop sys.usb.config)"
