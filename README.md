Copyright (C) 2013-2016 The CyanogenMod Project
Copyright (C) 2017-2019 The LineageOS Project

Common device configuration for Samsung Galaxy S4

WORK IN PROGRESS. WILL EAT YOUR CAT.

The Android 16 / LineageOS 23.2 changes in this branch are experimental, but
the GT-I9505 now boots to the home screen. See the jfltexx README for the
feature status. This common tree is used together with
`device/samsung/jfltexx`, `device/samsung/qcom-common` and `kernel/samsung/jf`;
proprietary binaries are not included.

Notable parts:

- `camera/hal3on1`: HAL3-on-HAL1 adapter (from acroreiser, Apache-2.0) so the
  Android 16 cameraserver can drive the legacy camera blob
- `ril/`: AIDL-capable libril (cuttlefish reference-libril) with a
  compatibility layer for the RIL v11 Samsung QC blob
- `S4Kernel/`, `rootdir/vendor/bin/s4_kernelctl.sh`: kernel tuning app
- `patches/`: required changes in AOSP/LineageOS projects
- `manifests/s4.xml`: local manifest listing every repo the port needs
