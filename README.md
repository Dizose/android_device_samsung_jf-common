Copyright (C) 2013-2016 The CyanogenMod Project
Copyright (C) 2017-2019 The LineageOS Project

Common device configuration for Samsung Galaxy S4

## Android 16 (LineageOS 23.2)

This branch runs Android 16 / LineageOS 23.2 on the Galaxy S4 (GT-I9505).
**The system boots and works**: it reaches the home screen, and Wi-Fi,
Bluetooth, audio, sensors, the camera HAL, Google apps and Magisk are up.
Many features still **need more testing** (calls/SMS/mobile data with a SIM,
GPS, camera capture, video playback), so treat it as a test build, not a
daily-driver release. See the
[jfltexx README](https://github.com/Dizose/android_device_samsung_jfltexx)
for the detailed feature status.

This common tree is used together with `device/samsung/jfltexx`,
`device/samsung/qcom-common` and `kernel/samsung/jf`; proprietary binaries are
not included.

Notable parts:

- `camera/hal3on1`: HAL3-on-HAL1 adapter (from acroreiser, Apache-2.0) so the
  Android 16 cameraserver can drive the legacy camera blob
- `ril/`: AIDL-capable libril (cuttlefish reference-libril) with a
  compatibility layer for the RIL v11 Samsung QC blob
- `S4Kernel/`, `rootdir/vendor/bin/s4_kernelctl.sh`: kernel tuning app
- `patches/`: required changes in AOSP/LineageOS projects
- `manifests/s4.xml`: local manifest listing every repo the port needs
- `mainline/`: optional build on the mainline Linux kernel with Mesa graphics
  (`export JF_MAINLINE_KERNEL=true`, see `mainline/README.md`)
