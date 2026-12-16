# jflte on the mainline Linux kernel

Build switch: `export JF_MAINLINE_KERNEL=true` before `lunch`. Without it the
tree builds exactly as before (Samsung 3.4 kernel, Adreno blobs).

Branches: `mainline-kernel` in jf-common and jfltexx, `jflte/android` in
Dizose/linux. Nothing here has been booted on the phone yet.

## Setup

1. In `.repo/local_manifests/s4.xml` switch jf-common and jfltexx to
   `revision="mainline-kernel"`, then copy `manifests/s4-mainline.xml` next
   to it and `repo sync`. This adds the kernel at
   `kernel/samsung/jf-mainline` and replaces `external/mesa3d` with
   upstream Mesa 26.3.2.
2. Host packages for the Mesa meson build: `meson ninja-build python3-mako`.
3. Apply the patches from `patches/` as before, then:

       git -C packages/modules/Connectivity apply \
           ../../../device/samsung/jf-common/patches/mainline/packages_modules_Connectivity.patch
       device/samsung/jf-common/patches/mainline/apply-minigbm.sh

   The Connectivity patch goes on top of `patches/packages_modules_Connectivity.patch`.

4. `export JF_MAINLINE_KERNEL=true`, then `breakfast jfltexx` and `m bacon` as usual

## What changes with JF_MAINLINE_KERNEL=true

| Area | 3.4 kernel | mainline |
|---|---|---|
| Kernel | kernel/samsung/jf, GCC | kernel/samsung/jf-mainline, clang, `qcom-apq8064_defconfig jflte_android.config`, DTB appended to zImage |
| cmdline | `androidboot.bootdevice=msm_sdcc.1` … | `androidboot.boot_devices=soc/12400000.mmc` |
| fstab | `/dev/block/platform/msm_sdcc.1/by-name` | `/dev/block/by-name`, SD card `soc/12180000.mmc`, USB OTG `soc/12500000.usb` |
| GPU | libEGL_adreno + KGSL | Mesa freedreno (`ro.hardware.egl=mesa`) |
| gralloc | gralloc.msm8960 (HIDL 2.0) | minigbm AIDL allocator + `mapper.minigbm`, msm backend |
| composer | hwcomposer.msm8960 (HIDL 2.1) | drm_hwcomposer (HWC3 AIDL) |
| VINTF | `manifest.xml` + `manifest_legacy_graphics.xml` | `manifest.xml` only |
| BPF | `ro.s4.legacy_kernel=true` (no-op maps) | real eBPF, `ro.s4.mainline_kernel=true` |
| Qualcomm daemons | mpdecision, qmuxd, netmgrd, qcks, thermal-engine… | stopped by `init.jf-mainline.rc` |
| jfltexx kernel fragment | `jfltexx.config` (MACH_JF_EUR, ES325 fw) | not used |

## NetBpfLoad

Android 16's NetBpfLoad refuses a 32-bit kernel newer than 6.7 and 32-bit
userspace on 6.2+ (return codes 8, 9, 10, 12, 14). The patch skips those
checks when `ro.s4.mainline_kernel=true` on Arm and logs a warning instead.
If some BPF programs still fail to load on the 32-bit JIT, set
`ro.s4.legacy_kernel=true` in `mainline/mainline.mk` to fall back to the
no-op maps of the 3.4 workarounds.

## Known gaps (expected after the first boot)

- Boot partition is 10 MiB; zImage + DTB is about 8.2 MB. The build fails if
  boot.img does not fit.
- Brightness (lights HAL writes the old LCD sysfs), audio, camera, RIL,
  GPS, NFC still use 3.4-only HALs and will not work yet.
- Kernel modules (`=m`, about 440) are installed to /system/lib/modules but
  nothing loads them yet; Wi-Fi (brcmfmac) is one of them.
- SELinux stays permissive.
- Mesa module names: Mesa 26 builds `libgallium_dri`; older Mesa uses
  `libglapi` + `dri/msm_dri.so` (adjust `mainline/mainline.mk`).
