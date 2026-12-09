#!/system/bin/sh

out=/data/local/tmp/s4-bootwatch.log
log_out=/data/local/tmp/s4-logcat-snapshots.log
latest=/data/local/tmp/s4-bootwatch-latest.log
latest_tmp="${latest}.new"
initial_snapshots=36
boot_id=$(cat /proc/sys/kernel/random/boot_id)
umask 077

write_header() {
    echo "=== snapshot=$snapshot boot_id=$boot_id uptime=$(cat /proc/uptime) time=$(date -u +%FT%TZ) ==="
}

write_state() {
    write_header
    echo "--- boot and init service properties ---"
    getprop | grep -E '^\[(init\.svc\.|sys\.boot_completed|dev\.bootcomplete|ro\.boottime\.|sys\.usb\.|sys\.powerctl)'
    echo "--- process list ---"
    ps -A
    echo "--- memory ---"
    cat /proc/meminfo
}

write_logcat() {
    write_header
    echo "--- main, system, events and kernel ---"
    /system/bin/logcat -b all -v threadtime -d -t 200
    echo "logcat_snapshot_status=$?"
    echo "--- crash buffer ---"
    /system/bin/logcat -b crash -v threadtime -d -t 100
    echo "logcat_crash_snapshot_status=$?"
}

snapshot=0
complete_seen=0
write_header > "$out" || exit 1
write_header > "$log_out" || exit 1
{
    write_state
    write_logcat
} > "$latest_tmp" 2>&1 && mv -f "$latest_tmp" "$latest"

while :; do
    if [ "$snapshot" -lt "$initial_snapshots" ]; then
        write_state >> "$out" 2>&1
        /system/bin/log -t S4_BOOTDIAG -p i "snapshot=$snapshot boot_id=$boot_id"
        write_logcat >> "$log_out" 2>&1
    else
        # The first minutes stay in the files above. Keep one current snapshot
        # during a long wait so disk use and log traffic stay bounded.
        {
            write_state
            write_logcat
        } > "$latest_tmp" 2>&1 && mv -f "$latest_tmp" "$latest"
    fi

    if [ "$(getprop sys.boot_completed)" = "1" ]; then
        complete_seen=$((complete_seen + 1))
        if [ "$complete_seen" -ge 2 ]; then break; fi
    else
        complete_seen=0
    fi

    snapshot=$((snapshot + 1))
    if [ "$snapshot" -lt "$initial_snapshots" ]; then
        sleep 10
    else
        sleep 60
    fi
done
