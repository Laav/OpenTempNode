#!/usr/bin/env bash
# Run the OTA signature tests against BearSSL, the crypto library that ESP8266 firmware uses.
#
# `pio test -e native` covers the PSA/mbedTLS code path of ESP32. This script compiles the same tests
# with the exact BearSSL revision that ESP8266 Arduino core 3.1.2 (platform espressif8266@4.2.1) ships.
# Usage: tools/test_bearssl_backend.sh <dir with ArduinoJson.h> <dir with unity.c>
set -euo pipefail

BEARSSL_REPO=https://github.com/earlephilhower/bearssl-esp8266.git
BEARSSL_COMMIT=b024386d461abd1b7b9be3117e2516b7541f1201
ARDUINOJSON_DIR=$1
UNITY_DIR=$2
cd "$(dirname "$0")/.."

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

git init -q "$WORK/src"
git -C "$WORK/src" fetch -q --depth 1 "$BEARSSL_REPO" "$BEARSSL_COMMIT"
git -C "$WORK/src" checkout -q FETCH_HEAD
mkdir -p "$WORK/inc" "$WORK/obj"
ln -s "$WORK/src/inc" "$WORK/inc/bearssl"

# Only the big-integer, codec and EC sources are needed for signature verification.
printf '%s\n' "$WORK"/src/src/{int,codec,ec}/*.c "$WORK/src/src/settings.c" |
  xargs -P "$(nproc)" -I{} sh -c \
    'gcc -O2 -w -I"$1/src/inc" -I"$1/src/src" -c "$2" -o "$1/obj/$(basename "$2" .c).o"' _ "$WORK" {}
ar rcs "$WORK/libbearssl.a" "$WORK"/obj/*.o

gcc -c "$UNITY_DIR/unity.c" -o "$WORK/unity.o"
printf 'void setUp(void) {}\nvoid tearDown(void) {}\n' > "$WORK/hooks.c"
gcc -c "$WORK/hooks.c" -o "$WORK/hooks.o"
g++ -std=c++17 -Wall -Wextra -DOTN_NATIVE_TEST=1 -DOTN_CRYPTO_BEARSSL=1 \
  -Iinclude -Isrc -I"$WORK/inc" -I"$ARDUINOJSON_DIR" -I"$UNITY_DIR" \
  test/test_ota_signature/test_main.cpp \
  src/ota/ota_signature.cpp src/ota/fw_image_check.cpp src/ota/semver.cpp \
  src/security/base64.cpp src/security/ecdsa_p256.cpp src/security/hmac_helper.cpp \
  "$WORK/unity.o" "$WORK/hooks.o" "$WORK/libbearssl.a" -o "$WORK/test_ota_signature"
"$WORK/test_ota_signature"
