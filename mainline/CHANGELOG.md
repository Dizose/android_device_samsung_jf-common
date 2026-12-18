# Android 16 on Linux 7.2 (Galaxy S4 GT-I9505): changelog

The ROM is built from branch `mainline-kernel` with `JF_MAINLINE_KERNEL=true`.
The kernel comes from [Dizose/linux](https://github.com/Dizose/linux), branch
`jflte/android`.

## 2026-12-18: first boot to the UI

ROM: `lineage-23.2-20261217-UNOFFICIAL-jfltexx` (LineageOS 23.2, userdebug),
kernel `7.2.0-postmarketos-qcom-apq8064+`.

### Works
- The kernel boots and brings up the display: MDP4 + DSI, panel
  `panel-samsung-magna-octa`. The LineageOS boot animation is shown.
- The GPU renders through Mesa: `GLES: freedreno, FD320, OpenGL ES 3.0 Mesa 26.3.2`.
  The early request for `a300_pm4.fw` fails while /vendor is not mounted yet.
  The firmware loads when SurfaceFlinger first opens the GPU.
- `sys.boot_completed=1`, the LineageOS setup wizard is on screen.
- system_server, SystemUI and Launcher3 run.
- adb over USB uses a configfs gadget (18d1:4ee7, "GT-I9505 mainline").

### Fixed on the way
| Problem | Fix |
|---|---|
| Build: the AOSP LLD fails on `KEEP` inside `OVERLAY` | kernel `init/Kconfig`: require LLD 21.1 |
| Build: the prebuilt xz has no ARM filter | `XZ=/usr/bin/xz` |
| Build: sign-file needs CMS (BoringSSL lacks it) | `# CONFIG_MODULE_SIG_ALL is not set` |
| system_server: "Failed to create ashmem" (no /dev/ashmem in 7.2) | libcutils uses memfd, `sys.use_memfd=true` |
| Black screen: MDP4 rejects UBWC buffers (-EINVAL) | minigbm without UBWC |
| system_server abort in ClatCoordinator (no /sys/fs/bpf/net_shared) | honour `ro.s4.legacy_kernel` |
| system_server crash in LiveDisplay (no color calibration) | skip the animation without a backend |

The AOSP fixes are in `patches/mainline/`.

### Not working yet
- Kernel modules are not loaded: Wi-Fi (brcmfmac), Bluetooth, sound, camera,
  modem. The ueventd.rc that loads modules by modalias is not in the image yet.
- The kernel sometimes hangs: black screen, steady green LED, no USB. It hung
  once early in a boot and once while the phone idled in the setup wizard.
  - Suspected cause: the A320 power collapse while the display is off. A320 has
    no runtime suspend sequence that is known to work.
  - Diagnosis is in the next build (not tested yet): panic on soft and hard
    lockups (log in ramoops) and watchdogd for the KPSS hardware watchdog.
- Boots are slow: frames of 1–4 s at startup.
