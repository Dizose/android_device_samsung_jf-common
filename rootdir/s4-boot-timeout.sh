#!/system/bin/sh

timeout_seconds=600
if read -r uptime idle < /proc/uptime; then
    elapsed=${uptime%%.*}
else
    elapsed=0
fi
if [ "$elapsed" -lt "$timeout_seconds" ]; then
    sleep "$((timeout_seconds - elapsed))" || exit 1
fi

if [ "$(getprop sys.boot_completed)" = "1" ]; then
    exit 0
fi

message="S4 boot timeout after ${timeout_seconds}s: requesting recovery"
echo "$message"
if [ -d /data/local/tmp ]; then
    printf '%s uptime=%s\n' "$message" "$(cat /proc/uptime)" > /data/local/tmp/s4-boot-timeout.log
fi
setprop sys.powerctl reboot,recovery
