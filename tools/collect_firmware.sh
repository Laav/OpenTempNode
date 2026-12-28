#!/usr/bin/env bash
# Build all targets, check their budgets and collect the unsigned binaries in <out dir>.
# Usage: tools/collect_firmware.sh <out dir>
set -euo pipefail
cd "$(dirname "$0")/.."
OUT=$1
mkdir -p "$OUT"
# Same timestamp for every build of the same commit, so that anyone can reproduce the binaries.
SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-$(git log -1 --format=%ct)}
export SOURCE_DATE_EPOCH

build() {  # <env> <name> [<chip> <bootloader offset>]
  local dir=".pio/build/$1"
  pio run -e "$1" | tee "/tmp/pio-$1.log"
  python tools/check_fw_budget.py "$1" --build-log "/tmp/pio-$1.log"
  cp "$dir/firmware.bin" "$OUT/opentempnode-$2.bin"
  cp "$dir/firmware.elf" "$OUT/opentempnode-$2.elf"
  if [ $# -gt 2 ]; then
    python -m esptool --chip "$3" merge-bin -o "$OUT/opentempnode-$2-merged.bin" \
      "$4" "$dir/bootloader.bin" 0x8000 "$dir/partitions.bin" 0x10000 "$dir/firmware.bin"
  fi
}

build esp8266_nodemcu esp8266-nodemcu
build esp8266_1m esp8266-1m
build esp32dev esp32dev esp32 0x1000
build esp32s3 esp32s3 esp32s3 0x0
ls -lh "$OUT"
