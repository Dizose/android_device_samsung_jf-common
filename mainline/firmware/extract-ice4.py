#!/usr/bin/env python3
#
# Extracts the Lattice iCE40 bitstream of the jflte "ice4" FPGA from the
# Samsung 3.4 kernel source and writes it as samsung/ice4.bin, the file the
# mainline driver (drivers/gpio/gpio-samsung-ice4.c) loads.
#
# The FPGA is the GPIO expander behind WLAN_EN (wifi_pwrseq), the Bluetooth
# shutdown/wake lines and the MHL reset. Without the bitstream the driver
# fails with -ENOENT, sdcc3 never powers the BCM4335 and there is no Wi-Fi.
#
# Which array: board-jf_eur.c picks the bitstream by board revision
# (system_rev >= BOARD_REV09 -> ICE_24M -> spiword_24m). GT-I9505 boards
# report system_rev=11 (es325_slim_probe / apq8064_init_mmc in the 3.4 dmesg),
# and the mainline driver also runs the FPGA core clock at 24 MHz. The header
# has two spiword_24m arrays: the first is for CONFIG_MACH_JF_DCM (Japanese
# SC-04E), the second (#else) for everything else, jf_eur included.
#
# Usage: extract-ice4.py <kernel/samsung/jf> <output ice4.bin>

import hashlib
import re
import sys

HEADER = "drivers/barcode_emul/barcode_emul_ice4.h"


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: extract-ice4.py <3.4 kernel dir> <output>")
    lines = open(f"{sys.argv[1]}/{HEADER}").read().split("\n")

    # The non-DCM spiword_24m is the one after the "#else" of the
    # CONFIG_MACH_JF_DCM block.
    in_else = False
    start = None
    for i, line in enumerate(lines):
        if line.startswith("#if defined(CONFIG_MACH_JF_DCM)"):
            in_else = False
        elif line.startswith("#else"):
            in_else = True
        elif in_else and line.startswith("const u8 spiword_24m[]"):
            start = i
            break
    if start is None:
        sys.exit("non-DCM spiword_24m not found")

    body = []
    for line in lines[start + 1:]:
        if line.strip().startswith("};"):
            break
        body.append(line)
    data = bytes(int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", "\n".join(body)))

    # iCE40 bitstreams start with the 0x7EAA997E sync word.
    if not data.startswith(bytes.fromhex("7eaa997e")):
        sys.exit("unexpected bitstream start: " + data[:4].hex())

    with open(sys.argv[2], "wb") as f:
        f.write(data)
    print(f"{len(data)} bytes, sha256 {hashlib.sha256(data).hexdigest()}")


if __name__ == "__main__":
    main()
