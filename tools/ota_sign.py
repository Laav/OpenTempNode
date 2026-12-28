#!/usr/bin/env python3
"""Sign and verify OpenTempNode OTA artifacts (ECDSA P-256 / SHA-256).

The private key is read from the environment variable OTA_SIGNING_KEY_PEM and handed to `openssl`
through a pipe: it is never written to disk, printed or passed on a command line. The key id is
looked up by matching the private key against the public keys in include/ota_trusted_keys.h, so a
release can only be signed with a key that the firmware itself trusts.

  python tools/ota_sign.py check-key
  python tools/ota_sign.py firmware --hw esp32 --version OTN-1.5.3 firmware.bin signed.bin
  python tools/ota_sign.py manifest --version OTN-1.5.3 --channel stable --issued-at 1798400000 \
      --build esp32=signed.bin=https://host/signed.bin --out stable-v2.json
  python tools/ota_sign.py file SHA256SUMS.txt            # writes SHA256SUMS.txt.sig (DER)
  python tools/ota_sign.py verify-firmware --hw esp32 signed.bin
  python tools/ota_sign.py verify-manifest stable-v2.json
  python tools/ota_sign.py verify-file SHA256SUMS.txt

Formats are specified in docs/ota-ondertekening.md and src/ota/ota_signature.h.
"""

from __future__ import annotations

import argparse
import base64
import hashlib
import json
import os
import pathlib
import re
import struct
import subprocess
import sys
import tempfile
from typing import NamedTuple

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
KEYS_HEADER = REPO_ROOT / "include" / "ota_trusted_keys.h"

TRAILER_MAGIC = b"OTNSIG1\0"
TRAILER_BYTES = 160
TRAILER_SIGNED_BYTES = 96
SPKI_P256_PREFIX = bytes.fromhex("3059301306072a8648ce3d020106082a8648ce3d030107034200")
KEY_ENTRY_RE = re.compile(r'^\s*\{\s*"([^"]+)"\s*,\s*"([0-9A-Fa-f]*)"\s*,\s*(true|false)\s*\}', re.M)
SAFE_RE = re.compile(r'[\x21\x23-\x5b\x5d-\x7e]+')  # printable ASCII without space, '"' and '\'


class SignError(Exception):
    pass


class TrustedKey(NamedTuple):
    key_id: str
    point: bytes
    revoked: bool


def load_trusted_keys(header: pathlib.Path) -> list[TrustedKey]:
    keys = []
    for key_id, hex_point, revoked in KEY_ENTRY_RE.findall(header.read_text(encoding="utf-8")):
        if hex_point:
            point = bytes.fromhex(hex_point)
            if len(point) != 65 or point[0] != 4:
                raise SignError(f"{header.name}: key {key_id} is not an uncompressed P-256 point")
            keys.append(TrustedKey(key_id, point, revoked == "true"))
    if len({k.key_id for k in keys}) != len(keys):
        raise SignError(f"{header.name}: duplicate key id")
    return keys


def openssl(args: list[str], stdin: bytes = b"", key_pem: bytes | None = None) -> bytes:
    """Run openssl; `{KEY}` in args is replaced by a pipe that yields the private key."""
    read_fd = None
    try:
        if key_pem is not None:
            read_fd, write_fd = os.pipe()
            os.write(write_fd, key_pem)  # A PEM key is far below the pipe buffer size.
            os.close(write_fd)
            args = [a.replace("{KEY}", f"/dev/fd/{read_fd}") for a in args]
        proc = subprocess.run(["openssl", *args], input=stdin, capture_output=True,
                              pass_fds=(read_fd,) if read_fd is not None else ())
    finally:
        if read_fd is not None:
            os.close(read_fd)
    if proc.returncode != 0:
        raise SignError(f"openssl {args[0]} failed: {proc.stderr.decode(errors='replace').strip()}")
    return proc.stdout


class Signer:
    def __init__(self, keys: list[TrustedKey]):
        pem = os.environ.get("OTA_SIGNING_KEY_PEM", "").strip()
        if not pem:
            raise SignError("OTA_SIGNING_KEY_PEM is empty: add the signing key as a GitHub secret")
        self._pem = (pem + "\n").encode()
        spki = openssl(["pkey", "-in", "{KEY}", "-pubout", "-outform", "DER"], key_pem=self._pem)
        if not spki.startswith(SPKI_P256_PREFIX):
            raise SignError("signing key is not an ECDSA P-256 key")
        point = spki[len(SPKI_P256_PREFIX):]
        match = [k for k in keys if k.point == point]
        if not match:
            raise SignError("signing key does not match any public key in include/ota_trusted_keys.h")
        if match[0].revoked:
            raise SignError(f"signing key {match[0].key_id} is revoked")
        self.key_id = match[0].key_id
        self.point = point

    def sign(self, message: bytes) -> bytes:
        der = openssl(["dgst", "-sha256", "-sign", "{KEY}"], stdin=message, key_pem=self._pem)
        verify(self.point, message, der)
        return der


def verify(point: bytes, message: bytes, der: bytes) -> None:
    with tempfile.TemporaryDirectory() as tmp:
        pub, sig = pathlib.Path(tmp, "pub.der"), pathlib.Path(tmp, "sig.der")
        pub.write_bytes(SPKI_P256_PREFIX + point)
        sig.write_bytes(der)
        openssl(["dgst", "-sha256", "-keyform", "DER", "-verify", str(pub), "-signature", str(sig)],
                stdin=message)


def der_to_raw(der: bytes) -> bytes:
    if len(der) < 8 or der[0] != 0x30 or der[1] != len(der) - 2:
        raise SignError("unexpected DER signature")
    out, pos = b"", 2
    for _ in range(2):
        if der[pos] != 0x02:
            raise SignError("unexpected DER signature")
        length = der[pos + 1]
        out += int.from_bytes(der[pos + 2:pos + 2 + length], "big").to_bytes(32, "big")
        pos += 2 + length
    return out


def raw_to_der(raw: bytes) -> bytes:
    body = b""
    for part in (raw[:32], raw[32:]):
        value = int.from_bytes(part, "big")
        enc = value.to_bytes(value.bit_length() // 8 + 1, "big")
        body += b"\x02" + bytes([len(enc)]) + enc
    return b"\x30" + bytes([len(body)]) + body


def checked(value: str, max_len: int, what: str) -> str:
    if len(value) > max_len or not SAFE_RE.fullmatch(value):
        raise SignError(f"{what} is empty, too long or contains unsupported characters: {value!r}")
    return value


def padded(value: str, width: int, what: str) -> bytes:
    return checked(value, width - 1, what).encode("ascii").ljust(width, b"\0")


def sign_firmware(signer: Signer, image: bytes, hw: str, version: str) -> bytes:
    if image[:1] != b"\xe9":
        raise SignError("input is not an ESP application image")
    if image[-TRAILER_BYTES:].startswith(TRAILER_MAGIC):
        raise SignError("input already carries a signature trailer")
    head = (TRAILER_MAGIC + padded(signer.key_id, 24, "key id") + padded(hw, 24, "hardware") +
            padded(version, 32, "version") + struct.pack("<II", len(image), 0))
    return image + head + der_to_raw(signer.sign(head + hashlib.sha256(image).digest()))


def verify_firmware(keys: list[TrustedKey], blob: bytes, hw: str) -> str:
    image, trailer = blob[:-TRAILER_BYTES], blob[-TRAILER_BYTES:]
    if not trailer.startswith(TRAILER_MAGIC):
        raise SignError("no signature trailer")
    key_id, trailer_hw, version = (trailer[a:b].rstrip(b"\0").decode("ascii")
                                   for a, b in ((8, 32), (32, 56), (56, 88)))
    size, reserved = struct.unpack("<II", trailer[88:96])
    if size != len(image) or reserved != 0 or trailer_hw != hw:
        raise SignError("trailer does not match image size or hardware")
    verify(key_by_id(keys, key_id).point, trailer[:TRAILER_SIGNED_BYTES] + hashlib.sha256(image).digest(),
           raw_to_der(trailer[TRAILER_SIGNED_BYTES:]))
    return version


def key_by_id(keys: list[TrustedKey], key_id: str) -> TrustedKey:
    for k in keys:
        if k.key_id == key_id and not k.revoked:
            return k
    raise SignError(f"key {key_id} is unknown or revoked")


def canonical_manifest(m: dict) -> bytes:
    """Must match buildCanonicalManifestV2Payload() in src/ota/ota_signature.cpp byte for byte."""
    body = {k: m[k] for k in ("schema", "version", "channel", "issued_at", "key_id")}
    body["builds"] = {hw: {k: m["builds"][hw][k] for k in ("url", "sha256", "size")}
                      for hw in sorted(m["builds"])}
    return json.dumps(body, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def sign_manifest(signer: Signer, version: str, channel: str, issued_at: int,
                  builds: dict[str, tuple[bytes, str]]) -> dict:
    if channel not in ("stable", "beta"):
        raise SignError("channel must be stable or beta")
    manifest = {"schema": 2, "version": checked(version, 31, "version"), "channel": channel,
                "issued_at": issued_at, "key_id": checked(signer.key_id, 23, "key id"), "builds": {}}
    for hw in sorted(builds):
        blob, url = builds[hw]
        if not url.startswith("https://"):
            raise SignError("build URLs must use https://")
        manifest["builds"][checked(hw, 23, "hardware")] = {
            "url": checked(url, 192, "url"), "sha256": hashlib.sha256(blob).hexdigest(), "size": len(blob)}
    manifest["signature_ecdsa_p256_sha256"] = base64.b64encode(signer.sign(canonical_manifest(manifest))).decode()
    return manifest


def verify_manifest(keys: list[TrustedKey], manifest: dict) -> None:
    verify(key_by_id(keys, manifest["key_id"]).point, canonical_manifest(manifest),
           base64.b64decode(manifest["signature_ecdsa_p256_sha256"], validate=True))


def verify_file(keys: list[TrustedKey], message: bytes, der: bytes) -> str:
    for k in keys:
        try:
            verify(k.point, message, der)
        except SignError:
            continue
        if k.revoked:
            raise SignError(f"signed with revoked key {k.key_id}")
        return k.key_id
    raise SignError("signature does not match any trusted key")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--keys", type=pathlib.Path, default=KEYS_HEADER, help="trusted key header")
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("check-key")
    p = sub.add_parser("firmware")
    p.add_argument("--hw", required=True)
    p.add_argument("--version", required=True)
    p.add_argument("input", type=pathlib.Path)
    p.add_argument("output", type=pathlib.Path)
    p = sub.add_parser("manifest")
    p.add_argument("--version", required=True)
    p.add_argument("--channel", required=True)
    p.add_argument("--issued-at", type=int, required=True)
    p.add_argument("--build", action="append", required=True, metavar="HW=FILE=URL")
    p.add_argument("--out", type=pathlib.Path, required=True)
    p = sub.add_parser("file")
    p.add_argument("input", type=pathlib.Path)
    p = sub.add_parser("verify-firmware")
    p.add_argument("--hw", required=True)
    p.add_argument("input", type=pathlib.Path)
    p = sub.add_parser("verify-manifest")
    p.add_argument("input", type=pathlib.Path)
    p = sub.add_parser("verify-file")
    p.add_argument("input", type=pathlib.Path)
    args = ap.parse_args()

    try:
        keys = load_trusted_keys(args.keys)
        if args.cmd == "check-key":
            signer = Signer(keys)
            signer.sign(b"OpenTempNode signing key self-test")
            print(f"[ota_sign] signing key OK: {signer.key_id}")
            if sum(not k.revoked for k in keys) < 2:
                print("[ota_sign] WARNING: no standby key in the firmware; key rotation needs one")
        elif args.cmd == "firmware":
            signed = sign_firmware(Signer(keys), args.input.read_bytes(), args.hw, args.version)
            verify_firmware(keys, signed, args.hw)
            args.output.write_bytes(signed)
            print(f"[ota_sign] signed {args.output} ({len(signed)} B, {args.hw})")
        elif args.cmd == "manifest":
            builds = {}
            for spec in args.build:
                hw, path, url = spec.split("=", 2)
                blob = pathlib.Path(path).read_bytes()
                verify_firmware(keys, blob, hw)
                builds[hw] = (blob, url)
            manifest = sign_manifest(Signer(keys), args.version, args.channel, args.issued_at, builds)
            verify_manifest(keys, manifest)
            args.out.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
            print(f"[ota_sign] signed {args.out} ({args.version}, {args.channel})")
        elif args.cmd == "file":
            out = args.input.with_name(args.input.name + ".sig")
            out.write_bytes(Signer(keys).sign(args.input.read_bytes()))
            print(f"[ota_sign] signed {out}")
        elif args.cmd == "verify-firmware":
            print(f"[ota_sign] OK: {verify_firmware(keys, args.input.read_bytes(), args.hw)}")
        elif args.cmd == "verify-manifest":
            verify_manifest(keys, json.loads(args.input.read_text(encoding="utf-8")))
            print("[ota_sign] OK")
        elif args.cmd == "verify-file":
            sig = args.input.with_name(args.input.name + ".sig").read_bytes()
            print(f"[ota_sign] OK: signed by {verify_file(keys, args.input.read_bytes(), sig)}")
    except (SignError, OSError, ValueError, KeyError) as exc:
        print(f"[ota_sign] ERROR: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
