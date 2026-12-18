#!/system/bin/sh
#
# Galaxy S4 (jflte), Android 16 on the mainline kernel: what works.
# Runs on the phone as the adb shell user (no root needed) and prints one
# line per subsystem:  name<TAB>state<TAB>detail
# state is OK, PART (partly), NO, CRASH or ? (could not check).
# Run from the PC with tools/s4-status-pc.sh, or by hand:
#   adb push s4-status.sh /data/local/tmp/ && adb shell sh /data/local/tmp/s4-status.sh

T=5   # seconds per dumpsys
row() { printf '%s\t%s\t%s\n' "$1" "$2" "$(echo "$3" | tr '\t\n' '  ' | cut -c1-200)"; }
ds() { timeout $T dumpsys "$@" 2>/dev/null; }
klog() { logcat -d -b kernel 2>/dev/null; }
has_mod() { grep -q "^$1 " /proc/modules 2>/dev/null; }

KLOG=$(klog)

# --- System ---------------------------------------------------------------
row "Ядро" OK "$(uname -r), аптайм $(cut -d. -f1 /proc/uptime) с"
bc=$(getprop sys.boot_completed)
[ "$bc" = 1 ] && row "Загрузка" OK "boot_completed=1" || row "Загрузка" NO "boot_completed=${bc:-пусто}"
ss=$(pidof system_server)
crashes=$(ds dropbox | grep -cE "system_server_crash|system_server_native_crash|system_server_watchdog")
if [ -z "$ss" ]; then row "system_server" NO "не запущен"
elif [ "$crashes" -gt 0 ]; then row "system_server" CRASH "pid $ss, падений в dropbox: $crashes"
else row "system_server" OK "pid $ss"; fi
row "SELinux" OK "$(getenforce 2>/dev/null)"

# --- Display and graphics --------------------------------------------------
sf=$(ds SurfaceFlinger)
gles=$(echo "$sf" | grep -m1 "^GLES:" | cut -d: -f2-)
case "$gles" in
    *freedreno*) row "GPU (Adreno 320)" OK "$gles" ;;
    "") row "GPU (Adreno 320)" '?' "SurfaceFlinger не ответил" ;;
    *) row "GPU (Adreno 320)" PART "не аппаратный: $gles" ;;
esac
ds display | grep -q "mState=ON" && dstate=ON || dstate=OFF
[ -n "$(pidof surfaceflinger)" ] && row "Экран" OK "SurfaceFlinger работает, дисплей $dstate" \
    || row "Экран" NO "SurfaceFlinger не запущен"
fwgpu=$(echo "$KLOG" | grep -c "failed to load a300")
[ "$fwgpu" -gt 0 ] && row "Прошивка GPU" PART "a300 не нашлась при старте ($fwgpu раз)" \
    || row "Прошивка GPU" OK "без ошибок загрузки"
hwc=$(getprop init.svc.vendor.hwcomposer-3)
[ "$hwc" = running ] && row "HWC (композитор)" OK "$hwc" || row "HWC (композитор)" NO "${hwc:-нет службы}"
bl=$(cat /sys/class/backlight/*/brightness 2>/dev/null | head -1)
[ -n "$bl" ] && row "Подсветка" OK "яркость $bl" || row "Подсветка" '?' "нет /sys/class/backlight"

# --- Input ---------------------------------------------------------------
inputs=$(ds input | grep -E "^ +[0-9]+: " | sed 's/^ *[0-9]*: //')
echo "$inputs" | grep -qiE "touch|ts|mms|atmel|melfas|synaptics|elan" \
    && row "Тачскрин" OK "$(echo "$inputs" | grep -iE 'touch|ts|mms|atmel|melfas|synaptics|elan' | head -1)" \
    || row "Тачскрин" NO "устройства ввода: $(echo "$inputs" | tr '\n' ',')"
echo "$inputs" | grep -qiE "gpio|keys|pmic|pwrkey" && row "Кнопки" OK "$(echo "$inputs" | grep -iE 'gpio|keys|pmic|pwrkey' | tr '\n' ',')" \
    || row "Кнопки" '?' "не найдены по имени"

# --- Connectivity -----------------------------------------------------------
if has_mod brcmfmac || [ -d /sys/module/brcmfmac ]; then
    if ip link show wlan0 >/dev/null 2>&1; then
        ws=$(timeout $T cmd wifi status 2>/dev/null | head -2 | tr '\n' ' ')
        row "Wi-Fi" OK "wlan0 есть; $ws"
    else row "Wi-Fi" PART "brcmfmac загружен, нет wlan0"; fi
else row "Wi-Fi" NO "модуль brcmfmac не загружен"; fi
if [ -d /sys/class/bluetooth/hci0 ]; then
    row "Bluetooth" OK "hci0; $(ds bluetooth_manager | grep -m1 -E '^ *state:' | tr -s ' ')"
elif has_mod hci_uart; then row "Bluetooth" PART "hci_uart загружен, нет hci0"
else row "Bluetooth" NO "нет hci0, hci_uart не загружен"; fi
sim=$(getprop gsm.sim.state); net=$(getprop gsm.network.type); op=$(getprop gsm.operator.alpha)
ril=$(getprop init.svc.vendor.ril-daemon)
case "$sim" in
    *READY*|*LOADED*) row "Модем / SIM" OK "SIM $sim, сеть ${net:-нет}, ${op:-без оператора}" ;;
    "") row "Модем / SIM" NO "нет gsm.sim.state, RIL ${ril:-нет службы}" ;;
    *) row "Модем / SIM" PART "SIM $sim, RIL ${ril:-?}, сеть ${net:-нет}" ;;
esac
nfc=$(ds nfc | grep -m1 -iE "mState=|state:")
[ -n "$nfc" ] && row "NFC" PART "$nfc" || row "NFC" NO "служба nfc не отвечает"
usb=$(getprop sys.usb.state)
row "USB / adb" OK "sys.usb.state=$usb"

# --- Media ---------------------------------------------------------------
cards=$(cat /proc/asound/cards 2>/dev/null)
af=$(ds media.audio_flinger | grep -m1 -E "Output thread|Hardware status")
if [ -n "$cards" ] && [ "$cards" != "--- no soundcards ---" ]; then
    row "Звук" PART "карта: $(echo "$cards" | head -1); $af"
else row "Звук" NO "нет звуковых карт (/proc/asound/cards)"; fi
ncam=$(ds media.camera | grep -m1 "Number of camera devices" | grep -oE "[0-9]+")
case "$ncam" in
    ""|0) row "Камера" NO "камер: ${ncam:-нет ответа}" ;;
    *) row "Камера" OK "камер: $ncam" ;;
esac
codecs=$(ls /dev/video* 2>/dev/null | wc -l)
[ "$codecs" -gt 0 ] && row "Видео-узлы V4L2" OK "$codecs шт." || row "Видео-узлы V4L2" NO "нет /dev/video*"

# --- Sensors and power -------------------------------------------------------
ns=$(ds sensorservice | grep -m1 -E "^[0-9]+ (h/w|hardware) sensors|Total [0-9]+ h/w sensors" | grep -oE "[0-9]+" | head -1)
ssp=$(echo "$KLOG" | grep -m1 "samsung-ssp.*failed")
if [ -n "$ns" ] && [ "$ns" -gt 0 ]; then row "Датчики" OK "$ns аппаратных"
elif [ -n "$ssp" ]; then row "Датчики" NO "SSP: $(echo "$ssp" | sed 's/.*samsung-ssp/samsung-ssp/')"
else row "Датчики" NO "сенсоров нет"; fi
bat=$(ds battery)
lvl=$(echo "$bat" | grep -m1 " level:" | grep -oE "[0-9]+"); st=$(echo "$bat" | grep -m1 " status:" | grep -oE "[0-9]+")
tmp=$(echo "$bat" | grep -m1 " temperature:" | grep -oE "[0-9]+")
[ -n "$lvl" ] && row "Батарея" OK "$lvl%, статус $st, $((${tmp:-0}/10))°C" || row "Батарея" NO "нет данных"
vib=$(ds vibrator_manager | grep -m1 -iE "capabilities|vibratorIds")
[ -n "$vib" ] && row "Вибромотор" OK "$vib" || row "Вибромотор" '?' "нет ответа"
leds=$(ls /sys/class/leds 2>/dev/null | tr '\n' ' ')
[ -n "$leds" ] && row "Светодиоды" OK "$leds" || row "Светодиоды" NO "нет /sys/class/leds"
row "Сон (suspend)" OK "$(cat /sys/power/state 2>/dev/null); wakeup_count $(cat /sys/power/wakeup_count 2>/dev/null)"
therm=$(cat /sys/class/thermal/thermal_zone*/temp 2>/dev/null | head -3 | tr '\n' ' ')
row "Температура" OK "${therm:-нет данных}"

# --- Storage -------------------------------------------------------------
for m in /data /efs /cache /firmware; do
    grep -q " $m " /proc/mounts && row "Раздел $m" OK "смонтирован" || row "Раздел $m" NO "не смонтирован"
done

# --- Kernel: modules, firmware, probe errors ----------------------------------------
nmod=$(wc -l < /proc/modules)
row "Модули ядра" $([ "$nmod" -gt 0 ] && echo OK || echo NO) "загружено $nmod: $(cut -d' ' -f1 /proc/modules | head -25 | tr '\n' ' ')"
fwfail=$(echo "$KLOG" | grep -oE "Direct firmware load for [^ ]+ failed|failed to load [^ ]+" | sort -u | tr '\n' ';')
[ -z "$fwfail" ] && row "Прошивки (ядро)" OK "ошибок нет" || row "Прошивки (ядро)" PART "$fwfail"
probe=$(echo "$KLOG" | grep -oE "probe with driver [^ ]+ failed with error -?[0-9]+" | sort -u | tr '\n' ';')
[ -z "$probe" ] && row "Драйверы (probe)" OK "ошибок нет" || row "Драйверы (probe)" PART "$probe"
kerr=$(echo "$KLOG" | grep -cE " E |WARNING:|BUG:|Oops")
row "Ошибки ядра" $([ "$kerr" -eq 0 ] && echo OK || echo PART) "строк E/WARNING/BUG: $kerr"

# --- Android services: restarting and stopped --------------------------------
restarting=$(getprop | grep -E "^\[init\.svc\.[^]]+\]: \[restarting\]" | sed -E 's/^\[init\.svc\.([^]]+)\].*/\1/' | tr '\n' ' ')
[ -z "$restarting" ] && row "Службы (перезапуск)" OK "ни одна не перезапускается" \
    || row "Службы (перезапуск)" CRASH "$restarting"
stopped=$(getprop | grep -E "^\[init\.svc\.vendor\.[^]]+\]: \[stopped\]" | sed -E 's/^\[init\.svc\.([^]]+)\].*/\1/' | tr '\n' ' ')
row "Службы vendor (остановлены)" '?' "${stopped:-нет}"
crashtags=$(ds dropbox | grep -oE "(SYSTEM_TOMBSTONE|system_app_crash|data_app_crash|system_app_native_crash|system_server_crash|SYSTEM_LAST_KMSG|system_app_anr|data_app_anr)" | sort | uniq -c | tr -s ' ' | tr '\n' ';')
[ -z "$crashtags" ] && row "Падения (dropbox)" OK "нет" || row "Падения (dropbox)" CRASH "$crashtags"
tomb=$(ls /data/tombstones 2>/dev/null | wc -l)
row "Tombstones" '?' "$tomb файлов (нужен root для списка)"
