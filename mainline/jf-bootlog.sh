#!/system/bin/sh
#
# Boot logs for the mainline kernel (started by init.jf-mainline.rc at
# post-fs-data). When adb does not come up, pull them in TWRP from
# /data/local/tmp/jf/. Refreshed every 5 s, so the last state survives a
# reboot; stops one minute after boot completed.

out=/data/local/tmp/jf
mkdir -p $out

# Kernel log of the previous boot, kept in RAM by ramoops across a warm
# reboot (empty after a cold start).
rm -rf $out/pstore-previous
mkdir -p $out/pstore-previous
cp /sys/fs/pstore/* $out/pstore-previous/ 2>/dev/null

dmesg > $out/dmesg-boot.txt 2>&1

drm_done=0
after_boot=0
while [ $after_boot -lt 12 ]; do
    dmesg > $out/dmesg.txt 2>&1
    logcat -d -b all -v threadtime > $out/logcat.txt 2>&1
    cat /proc/mounts > $out/mounts.txt
    {
        ls -l /sys/class/udc /config/usb_gadget/g1
        cat /config/usb_gadget/g1/UDC
        grep . /sys/class/udc/*/state /sys/class/udc/*/current_speed
    } > $out/usb.txt 2>&1
    getprop > $out/props.txt
    uname -a > $out/uname.txt

    # Once SurfaceFlinger has been up for a while, record why display commits
    # fail (drm_hwcomposer got EINVAL on every commit in the v11 test):
    # 3 s of DRM driver/KMS/atomic debug output plus the KMS state.
    if [ $drm_done -eq 0 ] && pidof surfaceflinger > /dev/null; then
        drm_done=1
        sleep 15
        mountpoint -q /sys/kernel/debug || mount -t debugfs debugfs /sys/kernel/debug
        cat /sys/kernel/debug/dri/0/state > $out/dri-state-before.txt 2>&1
        echo 0x16 > /sys/module/drm/parameters/debug
        sleep 3
        echo 0 > /sys/module/drm/parameters/debug
        dmesg > $out/dmesg-drm.txt 2>&1
        for f in state clients framebuffer gem; do
            cat /sys/kernel/debug/dri/0/$f > $out/dri-$f.txt 2>&1
        done
        timeout 10 dumpsys SurfaceFlinger > $out/surfaceflinger.txt 2>&1
    fi

    sync
    [ "$(getprop sys.boot_completed)" = 1 ] && after_boot=$((after_boot + 1))
    sleep 5
done
