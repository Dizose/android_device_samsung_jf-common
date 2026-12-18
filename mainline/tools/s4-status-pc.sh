#!/bin/bash
#
# Runs s4-status.sh on the phone over adb and writes a Markdown report:
# a table of the subsystems (works / partly / does not / crashes) and,
# optionally, a full bugreport next to it.
#
#   s4-status-pc.sh [-o DIR] [-b] [-s SERIAL]
#     -o DIR     where to put the report (default: current directory)
#     -b         also take adb bugreport (slow, ~2-5 min)
#     -s SERIAL  adb serial
# ADB=/path/to/adb overrides the adb binary (e.g. adb.exe from WSL).
set -eu

here=$(cd "$(dirname "$0")" && pwd)
out=. bugreport=0 serial=
while getopts "o:bs:" o; do
    case $o in
        o) out=$OPTARG ;;
        b) bugreport=1 ;;
        s) serial=$OPTARG ;;
        *) sed -n '2,12p' "$0"; exit 2 ;;
    esac
done
ADB=${ADB:-adb}
adb_() { "$ADB" ${serial:+-s "$serial"} "$@" < /dev/null | tr -d '\r'; }
# adb.exe from WSL wants Windows paths for files.
winpath() { case $ADB in *.exe) wslpath -w "$1" ;; *) echo "$1" ;; esac; }

state=$(adb_ get-state 2>/dev/null || true)
[ "$state" = device ] || { echo "Телефон не в системе (adb: ${state:-нет устройства})" >&2; exit 1; }

mkdir -p "$out"
stamp=$(date +%Y%m%d-%H%M%S)
report=$out/s4-status-$stamp.md
raw=$out/s4-status-$stamp.tsv

adb_ push "$(winpath "$here/s4-status.sh")" /data/local/tmp/s4-status.sh > /dev/null
adb_ shell sh /data/local/tmp/s4-status.sh > "$raw"

build=$(adb_ shell getprop ro.lineage.version)
fp=$(adb_ shell getprop ro.build.fingerprint)
{
    echo "# Galaxy S4: состояние подсистем ($stamp)"
    echo
    echo "Сборка: \`$build\`  "
    echo "Fingerprint: \`$fp\`"
    echo
    echo "| Подсистема | Состояние | Подробности |"
    echo "|---|---|---|"
    while IFS=$'\t' read -r name st detail; do
        case $st in
            OK) mark="✅ работает" ;;
            PART) mark="🟡 частично" ;;
            NO) mark="❌ не работает" ;;
            CRASH) mark="💥 падает" ;;
            *) mark="❔ не проверено" ;;
        esac
        printf '| %s | %s | %s |\n' "$name" "$mark" "${detail//|/\\|}"
    done < "$raw"
    echo
    printf 'Итого: ✅ %s, 🟡 %s, ❌ %s, 💥 %s\n' \
        "$(grep -c $'\tOK\t' "$raw" || true)" "$(grep -c $'\tPART\t' "$raw" || true)" \
        "$(grep -c $'\tNO\t' "$raw" || true)" "$(grep -c $'\tCRASH\t' "$raw" || true)"
} > "$report"

if [ $bugreport -eq 1 ]; then
    adb_ bugreport "$(winpath "$out/bugreport-$stamp.zip")" > /dev/null
    echo >> "$report"
    echo "Полный отчёт: bugreport-$stamp.zip" >> "$report"
fi

cat "$report"
echo
echo "Отчёт: $report"
