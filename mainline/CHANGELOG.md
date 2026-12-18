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

## Next build (not tested yet): kernel modules the Android way

- `/vendor/etc/ueventd.rc` (mainline/ueventd.rc) with `modalias_handling
  enabled`: ueventd loads the driver of every DT device from
  /vendor/lib/modules (modules.alias, modules.dep from the kernel build), as
  on GKI devices. It also sets the nodes for V4L2, IIO, rfkill and the LED
  and backlight sysfs files that the standard HALs use. The 3.4
  ueventd.qcom.rc is not installed on mainline any more.
- Modules without a device (`BOARD_VENDOR_KERNEL_MODULES_LOAD`, now only
  `dummy` for netd's dummy0) are loaded at early-init with
  `modprobe -a -d /vendor/lib/modules --all=modules.load`.
- init.insmod.cfg is empty on mainline: init.insmod.sh only sets
  vendor.all.modules.ready, so early-boot no longer waits for it.
- Broadcom firmware under the mainline names in /vendor/firmware/brcm:
  `brcmfmac4335-sdio.bin` (bcmdhd_sta.bin),
  `brcmfmac4335-sdio.samsung,jflte.txt` (nvram_net.txt) and
  `BCM4335{A0,B0,C0}.hcd` (bcm4335.hcd).

- Wi-Fi on brcmfmac with the standard nl80211 path: an empty
  `BOARD_WLAN_DEVICE` selects the fallback legacy Wi-Fi HAL ("brcmfmac" is
  not an allowed value of the Soong variable and stopped the build), no bcmdhd private
  driver commands, no dhd firmware_path switching, nothing to insmod.
  Known gap: brcmfmac takes the MAC address from nvram, not from
  /efs/wifi/.mac.info.

- Bluetooth through the kernel: hci_uart (serdev) + btbcm bring up hci0,
  the AOSP AIDL HAL `android.hardware.bluetooth-service.default` passes it
  to the stack over the HCI user channel. libbt-vendor and the HIDL 1.1 HAL
  (manifest_legacy_bluetooth.xml) stay on the 3.4 build only.
  Known gap: the BD address from /efs/bluetooth/bt_addr is not applied yet.

- Lights: LineageOS AIDL lights HAL (`android.hardware.light-service.lineage`)
  on the LED class (an30259a `red/green/blue:status`) and the panel
  backlight (scanned in /sys/class/backlight). HIDL light 2.0 and
  lights.msm8960 stay on the 3.4 build (manifest_legacy_kernel.xml).
  init hands the LED from the kernel boot-progress triggers to the HAL at
  sys.boot_completed. Known gap: the touchkey backlight LED is called
  `tm2-touchkey`, which the HAL does not look for.
- Vibrator: the 3.4 jf HAL can use input force feedback too, but the
  mainline build installs its own HAL (hal/vibrator over hw/vibrator,
  IVibrator V3) on max77693-haptic, see below.
- Battery: the AOSP health HAL (already installed) reads the power_supply
  class (max17040 fuel gauge, max77693 charger); nothing to change.

Check on the phone: `lsmod`, `dmesg | grep -iE 'brcmfmac|Bluetooth|hci'`,
`ls /sys/class/net /sys/class/bluetooth`.

## Next build (not tested yet): AIDL-only HALs for Android 16 and 17

- VINTF target level 202504 (Android 16) with no HIDL; this also passes the
  Android 17 matrix (202604). `mainline/manifest.xml` and
  `compatibility_matrix.xml` are empty, every HAL brings its own VINTF
  fragment. Layers: kernel -> `hw/` libraries (no binder) -> thin `hal/`
  AIDL adapters -> `config/` (see ARCHITECTURE.md).
- The HIDL HALs of the 3.4 build are left out of the mainline build, and
  so are the HIDL OMX and CAS 1.2 that base_vendor.mk adds for old shipping
  API levels.
- Installed instead:

| HAL | Implementation |
|---|---|
| audio.core | ours: `hal/audio` over `hw/audio` (tinyalsa, apq8064-tabla) |
| vibrator V3 | ours: `hal/vibrator` over `hw/vibrator` (input FF) |
| bluetooth | AOSP default (HCI user channel) |
| light | LineageOS (LED and backlight classes) |
| power, usb | AOSP example |
| keymint, gatekeeper | AOSP non-secure (software, no TrustZone) |
| drm | ClearKey |
| health | AOSP (power_supply class) |
| wifi | fallback legacy HAL, wpa_supplicant/hostapd over nl80211 |

- Telephony is off: rild.jf declares radio AIDL 1, Android 16 needs 3+.
- Not there yet: sensors, camera, GNSS, NFC, thermal.
- Moving from Keymaster to KeyMint invalidates keys stored on /data:
  format data when flashing over an older mainline build.
- `m check-vintf-all` passes.

## Kernel (not tested yet)

- The A320 GPU stays powered while the screen is off; the collapse is only
  allowed with `msm.a320_screen_off_collapse=1` (both hangs so far came
  after the screen had been off).
- `unclean-reset-mode = "recovery"`: after a watchdog or lockup-panic
  reset the phone boots into TWRP instead of the hung system.
- Panic on soft and hard lockups, modules not compressed.
- /efs is no longer mounted twice (EBUSY).
