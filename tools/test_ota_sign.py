#!/usr/bin/env python3
"""Self-test of tools/ota_sign.py with throw-away keys (no secrets needed)."""

from __future__ import annotations

import json
import os
import pathlib
import subprocess
import sys
import tempfile

TOOL = pathlib.Path(__file__).with_name("ota_sign.py")


def new_key() -> tuple[str, str]:
    pem = subprocess.run(["openssl", "genpkey", "-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:P-256"],
                         check=True, capture_output=True).stdout
    der = subprocess.run(["openssl", "pkey", "-pubout", "-outform", "DER"], input=pem, check=True,
                         capture_output=True).stdout
    return pem.decode(), der[-65:].hex()


def main() -> int:
    active, revoked, stranger = new_key(), new_key(), new_key()
    with tempfile.TemporaryDirectory() as tmp:
        d = pathlib.Path(tmp)
        header = d / "keys.h"
        header.write_text(f'    {{"t-active", "{active[1]}", false}},\n'
                          f'    {{"t-revoked", "{revoked[1]}", true}},\n')

        def run(expect_ok: bool, *args: object, key: str = "") -> None:
            env = {**os.environ, "OTA_SIGNING_KEY_PEM": key}
            r = subprocess.run([sys.executable, TOOL, "--keys", header, *map(str, args)], env=env,
                               capture_output=True, text=True)
            if (r.returncode == 0) != expect_ok:
                raise SystemExit(f"FAIL: {args} -> {r.returncode}\n{r.stdout}{r.stderr}")
            if "PRIVATE" in r.stdout + r.stderr:
                raise SystemExit(f"FAIL: {args} printed key material")

        fw, signed, manifest, sums = d / "fw.bin", d / "signed.bin", d / "m.json", d / "sums.txt"
        fw.write_bytes(b"\xe9" + os.urandom(5000))
        sums.write_text("abc  file\n")
        firmware = ("firmware", "--hw", "esp32", "--version", "OTN-9.9.9", fw, signed)

        run(True, "check-key", key=active[0])
        for bad in ("", "garbage", revoked[0], stranger[0]):
            run(False, "check-key", key=bad)
            run(False, *firmware, key=bad)
        if signed.exists():
            raise SystemExit("FAIL: refused signing left an output file")

        run(True, *firmware, key=active[0])
        run(True, "verify-firmware", "--hw", "esp32", signed)
        run(False, "verify-firmware", "--hw", "esp32-s3", signed)
        run(False, "verify-firmware", "--hw", "esp32", fw)
        run(False, "firmware", "--hw", "esp32", "--version", "OTN-9.9.9", signed, d / "x", key=active[0])

        def make_manifest(expect_ok: bool, url: str = "https://example.org/a.bin", source: object = signed) -> None:
            run(expect_ok, "manifest", "--version", "OTN-9.9.9", "--channel", "stable", "--issued-at",
                1800000000, "--build", f"esp32={source}={url}", "--out", manifest, key=active[0])

        make_manifest(False, url="http://example.org/a.bin")
        make_manifest(False, source=fw)  # Unsigned firmware never ends up in a manifest
        make_manifest(True)
        run(True, "verify-manifest", manifest)
        data = json.loads(manifest.read_text())
        data["version"] = "OTN-9.9.8"
        manifest.write_text(json.dumps(data))
        run(False, "verify-manifest", manifest)

        run(True, "file", sums, key=active[0])
        run(True, "verify-file", sums)
        sums.write_text("abd  file\n")
        run(False, "verify-file", sums)

        blob = bytearray(signed.read_bytes())
        blob[100] ^= 1
        signed.write_bytes(blob)
        run(False, "verify-firmware", "--hw", "esp32", signed)
    print("[test_ota_sign] OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
