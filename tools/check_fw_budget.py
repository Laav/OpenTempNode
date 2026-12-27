#!/usr/bin/env python3
"""Check firmware binary size and optional static RAM usage against target budgets.

Usage:
  python tools/check_fw_budget.py <env> [--build-log path/to/pio.log]

Budgets are grounded in the OTN-1.4.0 CI baseline (run 52113511977) and leave
safe headroom while unconditionally failing if a firmware exceeds physical
flash/partition limits.
"""

from __future__ import annotations

import argparse
import pathlib
import re
import sys

# Physical limits and CI safety budgets in bytes.
#   physical_flash : maximum sketch/partition size enforced by linker/partition table
#   budget_flash   : warning/gate ceiling leaving headroom for future security updates
#   physical_ram   : total static RAM pool reported by PlatformIO
#   budget_ram     : static RAM ceiling preserving heap/stack headroom for TLS
BUDGETS = {
    "esp8266_nodemcu": {
        "physical_flash": 1044464,
        "budget_flash": 786432,     # 75.3% of 1044464 (OTN-1.4.0 baseline: 608463 B / 58.3%)
        "physical_ram": 81920,
        "budget_ram": 53248,        # 65.0% of 81920 (OTN-1.4.0 baseline: 45768 B / 55.9%)
    },
    "esp8266_1m": {
        "physical_flash": 761840,
        "budget_flash": 696320,     # 91.4% of 761840 (OTN-1.4.0 baseline: 606623 B / 79.6%)
        "physical_ram": 81920,
        "budget_ram": 53248,        # 65.0% of 81920 (OTN-1.4.0 baseline: 45416 B / 55.4%)
    },
    "esp32dev": {
        "physical_flash": 1572864,  # 0x180000 OTA slot (partitions/esp32_ota_littlefs.csv)
        "budget_flash": 1494220,    # 95.0% of OTA slot (OTN-1.4.0 baseline: 1334957 B / 84.9%)
        "physical_ram": 327680,
        "budget_ram": 81920,        # 25.0% of 327680 (OTN-1.4.0 baseline: 56736 B / 17.3%)
    },
    "esp32s3": {
        "physical_flash": 1572864,  # 0x180000 OTA slot (partitions/esp32_ota_littlefs.csv)
        "budget_flash": 1494220,    # 95.0% of OTA slot (OTN-1.4.0 baseline: 1323192 B / 84.1%)
        "physical_ram": 327680,
        "budget_ram": 81920,        # 25.0% of 327680 (OTN-1.4.0 baseline: 53712 B / 16.4%)
    },
}

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent


def parse_pio_metrics(log_text: str) -> tuple[int | None, int | None]:
    ram_m = re.search(r"RAM:\s+\[[^\]]*\]\s+[\d.]+%\s+\(used\s+(\d+)\s+bytes", log_text)
    flash_m = re.search(r"Flash:\s+\[[^\]]*\]\s+[\d.]+%\s+\(used\s+(\d+)\s+bytes", log_text)
    ram_used = int(ram_m.group(1)) if ram_m else None
    flash_used = int(flash_m.group(1)) if flash_m else None
    return ram_used, flash_used


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("env", choices=sorted(BUDGETS.keys()))
    ap.add_argument("--build-log", type=pathlib.Path, default=None)
    args = ap.parse_args()

    b = BUDGETS[args.env]
    bin_path = REPO_ROOT / ".pio" / "build" / args.env / "firmware.bin"
    if not bin_path.exists():
        print(f"[budget] ERROR: {bin_path} does not exist", file=sys.stderr)
        return 1

    bin_size = bin_path.stat().st_size
    ram_used = None
    flash_used = None
    if args.build_log and args.build_log.exists():
        ram_used, flash_used = parse_pio_metrics(args.build_log.read_text(encoding="utf-8", errors="replace"))

    failed = False
    flash_check = flash_used if flash_used is not None else bin_size
    flash_pct = flash_check / b["physical_flash"] * 100.0
    print(
        f"[budget] {args.env}: bin={bin_size} B, flash_used={flash_check} / "
        f"{b['physical_flash']} B ({flash_pct:.1f}%), budget={b['budget_flash']} B"
    )
    if bin_size > b["physical_flash"] or flash_check > b["physical_flash"]:
        print(f"[budget] FAIL: {args.env} exceeds physical flash/partition limit!", file=sys.stderr)
        failed = True
    elif flash_check > b["budget_flash"]:
        print(
            f"[budget] FAIL: {args.env} flash ({flash_check} B) exceeds budget ({b['budget_flash']} B)",
            file=sys.stderr,
        )
        failed = True

    if ram_used is not None:
        ram_pct = ram_used / b["physical_ram"] * 100.0
        print(
            f"[budget] {args.env}: static_ram={ram_used} / {b['physical_ram']} B "
            f"({ram_pct:.1f}%), budget={b['budget_ram']} B"
        )
        if ram_used > b["physical_ram"]:
            print(f"[budget] FAIL: {args.env} exceeds physical RAM limit!", file=sys.stderr)
            failed = True
        elif ram_used > b["budget_ram"]:
            print(
                f"[budget] FAIL: {args.env} static RAM ({ram_used} B) exceeds budget ({b['budget_ram']} B)",
                file=sys.stderr,
            )
            failed = True

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
