#!/system/bin/sh
# S4 kernel control applier (runs as root from init).
# Reads persist.s4k.* properties written by the "S4 Kernel" app and applies
# them to sysfs. Every value is validated/clamped here, so the app can never
# write arbitrary files or out-of-range voltages.
#
# Usage: s4_kernelctl.sh apply   - apply current settings (from the app)
#        s4_kernelctl.sh boot    - boot-time: bootloop guard + apply if enabled
#        s4_kernelctl.sh bootok  - boot finished fine, clear the guard
#        s4_kernelctl.sh status  - dump current state to sys.s4k.status

CPU=/sys/devices/system/cpu
LIMIT=/sys/kernel/cpufreq_limit
KGSL=/sys/class/kgsl/kgsl-3d0
MCLK=/sys/module/acpuclock_krait/parameters/mclk
BOOST=/sys/module/cpu_boost/parameters
INTER=$CPU/cpufreq/interactive

log() { echo "s4k: $*" > /dev/kmsg; }
p() { getprop "persist.s4k.$1"; }
w() { [ -w "$2" ] && echo "$1" > "$2" 2>/dev/null; }
isnum() { case "$1" in ''|*[!0-9-]*) return 1;; esac; return 0; }

avail_freqs() { cat $CPU/cpu0/cpufreq/scaling_available_frequencies 2>/dev/null; }
in_list() { for x in $2; do [ "$x" = "$1" ] && return 0; done; return 1; }

reset_defaults() {
    for k in cpu_max cpu_min gov uv boost_freq boost_ms gpu_max gpu_gov io_sched hispeed apply_on_boot; do
        setprop "persist.s4k.$k" ""
    done
}

apply() {
    freqs=$(avail_freqs)

    # --- CPU governor (bring cores online briefly so all of them switch) ---
    gov=$(p gov)
    # SAFE boot: never pin the CPU at max with "performance"
    [ "$SAFE" = 1 ] && [ "$gov" = performance ] && gov=""
    if [ -n "$gov" ] && grep -qw "$gov" $CPU/cpu0/cpufreq/scaling_available_governors; then
        for c in 1 2 3; do w 1 $CPU/cpu$c/online; done
        for c in 0 1 2 3; do w "$gov" $CPU/cpu$c/cpufreq/scaling_governor; done
        log "governor=$gov"
    fi

    # --- CPU min/max (global limit survives hotplug) ---
    max=$(p cpu_max); in_list "$max" "$freqs" || max=1890000
    [ "$SAFE" = 1 ] && [ "$max" -gt 1890000 ] && max=1890000
    min=$(p cpu_min); in_list "$min" "$freqs" || min=384000
    [ "$SAFE" = 1 ] && [ "$min" -gt 1134000 ] && min=384000
    [ "$min" -gt "$max" ] && min=$max
    w "$max" $LIMIT/limited_max_freq
    w "$min" $LIMIT/limited_min_freq
    for c in 0 1 2 3; do
        w "$max" $CPU/cpu$c/cpufreq/scaling_max_freq
        w "$min" $CPU/cpu$c/cpufreq/scaling_min_freq
    done
    log "cpu min=$min max=$max"

    # --- Interactive hispeed ---
    hs=$(p hispeed)
    [ -n "$hs" ] && [ "$hs" -gt "$max" ] 2>/dev/null && hs=$max
    if in_list "$hs" "$freqs"; then w "$hs" $INTER/hispeed_freq; fi

    # --- CPU voltage offset (uV): -150 mV .. +50 mV, kernel clamps 0.8-1.3 V ---
    uv=$(p uv); isnum "$uv" || uv=0
    [ "$uv" -lt -150000 ] && uv=-150000
    [ "$uv" -gt 50000 ] && uv=50000
    [ "$SAFE" = 1 ] && uv=0
    w "$uv" $MCLK
    log "cpu voltage offset=${uv}uV"

    # --- Input boost ---
    bf=$(p boost_freq); [ -z "$bf" ] && bf=1134000
    [ "$bf" -gt "$max" ] 2>/dev/null && bf=$max
    if [ "$bf" = 0 ] || in_list "$bf" "$freqs"; then w "$bf" $BOOST/input_boost_freq; fi
    bm=$(p boost_ms); isnum "$bm" || bm=40
    [ "$bm" -gt 500 ] && bm=500
    [ "$SAFE" = 1 ] && [ "$bm" -gt 100 ] && bm=40
    w "$bm" $BOOST/input_boost_ms

    # --- GPU ---
    gmax=$(p gpu_max)
    if [ -n "$gmax" ] && in_list "$gmax" "$(cat $KGSL/gpu_available_frequencies)"; then
        w "$gmax" $KGSL/max_gpuclk
    fi
    ggov=$(p gpu_gov)
    case "$ggov" in ondemand|performance) w "$ggov" $KGSL/pwrscale/trustzone/governor;; esac

    # --- I/O scheduler ---
    # Changing the elevator panicked the stock jf kernel (NULL blkio policy
    # op in blkg_destroy_all, fixed in our kernel). Never switch it during a
    # SAFE boot; cfq is not offered at all.
    io=$(p io_sched)
    [ "$SAFE" = 1 ] && io=""
    case "$io" in noop|deadline)
        for b in /sys/block/mmcblk0 /sys/block/mmcblk1; do w "$io" $b/queue/scheduler; done;;
    esac

    status
}

status() {
    s="cur=$(cat $CPU/cpu0/cpufreq/scaling_cur_freq 2>/dev/null)"
    s="$s max=$(cat $CPU/cpu0/cpufreq/scaling_max_freq 2>/dev/null)"
    s="$s gov=$(cat $CPU/cpu0/cpufreq/scaling_governor 2>/dev/null)"
    s="$s mclk=$(cat $MCLK 2>/dev/null)"
    s="$s boost=$(cat $BOOST/input_boost_freq 2>/dev/null)"
    s="$s gpu=$(cat $KGSL/max_gpuclk 2>/dev/null)"
    setprop sys.s4k.status "$s"
}

case "$1" in
    apply)
        apply
        ;;
    boot)
        if [ "$(p boot_pending)" = 1 ]; then
            log "previous boot with custom settings did not finish - resetting to defaults"
            reset_defaults
            setprop persist.s4k.boot_pending 0
            setprop persist.s4k.last_reset "$(date)"
        fi
        # Arm the guard on every boot: if anything we apply here crashes the
        # kernel, the next boot starts from factory defaults.
        setprop persist.s4k.boot_pending 1
        # Safe defaults (input boost) are applied always; risky values
        # (OC/UV) only when apply_on_boot=1.
        [ "$(p apply_on_boot)" != 1 ] && SAFE=1
        apply
        ;;
    bootok)
        sleep 90
        setprop persist.s4k.boot_pending 0
        ;;
    status)
        status
        ;;
esac
