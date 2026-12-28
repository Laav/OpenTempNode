#!/usr/bin/env python3
"""Download official Root CA certificates and generate include/trust_anchors.h.

Includes:
- Let's Encrypt Generation X & Y (ISRG Root X1, X2, YR, YE) for user APIs.
- DigiCert Global Root G2 + USERTrust RSA + Sectigo R46 for GitHub Pages OTA.

Sectigo's official AIA endpoint serves over HTTP, so downloaded DER bytes are
verified against their pinned SHA-256 fingerprints before acceptance.
"""

from __future__ import annotations

import base64
import hashlib
import pathlib
import sys
import time
import urllib.request

# (label, url, optional expected DER SHA-256 hex fingerprint)
ROOT_SOURCES = [
    ("ISRG Root X1 (RSA 4096)", "https://letsencrypt.org/certs/isrgrootx1.pem", None),
    ("ISRG Root X2 (ECDSA P-384)", "https://letsencrypt.org/certs/isrg-root-x2.pem", None),
    ("ISRG Root YR (RSA 4096, Gen Y)", "https://letsencrypt.org/certs/gen-y/root-yr.pem", None),
    ("ISRG Root YE (ECDSA P-384, Gen Y)", "https://letsencrypt.org/certs/gen-y/root-ye.pem", None),
    ("DigiCert Global Root G2", "https://cacerts.digicert.com/DigiCertGlobalRootG2.crt.pem", None),
    (
        "USERTrust RSA Certification Authority",
        "http://crt.sectigo.com/USERTrustRSACertificationAuthority.crt",
        "e793c9b02fd8aa13e21c31228accb08119643b749c898964b1746d46c3d4cbd2",
    ),
    (
        "Sectigo Public Server Auth Root R46",
        "http://crt.sectigo.com/SectigoPublicServerAuthenticationRootR46.crt",
        "7bb647a62aeeac88bf257aa522d01ffea395e0ab45c73f93f65654ec38f25a06",
    ),
]

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT_HEADER = REPO_ROOT / "include" / "trust_anchors.h"
OUT_PEM = REPO_ROOT / "certs" / "ca_bundle.pem"


def der_to_pem(der_bytes: bytes) -> str:
    b64 = base64.encodebytes(der_bytes).decode("ascii")
    return "-----BEGIN CERTIFICATE-----\n" + b64 + "-----END CERTIFICATE-----"


def pem_to_der(pem_text: str) -> bytes:
    lines = [
        ln.strip()
        for ln in pem_text.splitlines()
        if ln.strip() and not ln.strip().startswith("-----")
    ]
    return base64.b64decode("".join(lines))


def fetch_pem(url: str, expected_der_sha256: str | None) -> tuple[str, str]:
    req = urllib.request.Request(url, headers={"User-Agent": "open-temp-node-cert-updater/1.1"})
    # A short network failure on a CI runner must not stop a release
    for attempt in range(1, 5):
        try:
            with urllib.request.urlopen(req, timeout=25) as resp:
                raw = resp.read()
            break
        except OSError as err:  # Includes URLError and time-outs
            if attempt == 4:
                raise
            print(f"[certs] {url}: {err}; retry {attempt} of 3")
            time.sleep(5 * attempt)
    if b"-----BEGIN CERTIFICATE-----" in raw:
        data = raw.decode("ascii").strip()
        der = pem_to_der(data)
    elif len(raw) > 100 and raw[0] == 0x30:
        der = raw
        data = der_to_pem(raw).strip()
    else:
        raise ValueError(f"Unrecognized certificate format returned from {url}")

    der_sha = hashlib.sha256(der).hexdigest()
    if expected_der_sha256 and der_sha != expected_der_sha256.lower():
        raise ValueError(
            f"SHA-256 fingerprint mismatch for {url}: got {der_sha}, expected {expected_der_sha256}"
        )
    if "-----BEGIN CERTIFICATE-----" not in data or "-----END CERTIFICATE-----" not in data:
        raise ValueError(f"Invalid PEM certificate returned from {url}")
    return data, der_sha


def build_unix_ar(entries: list[tuple[str, bytes]]) -> bytes:
    """Build a minimal GNU/Unix ar archive matching ESP8266 BearSSL::CertStore."""
    parts: list[bytes] = [b"!<arch>\n"]
    for idx, (label, der) in enumerate(entries):
        name = f"ca{idx:02d}.der".encode("ascii").ljust(16, b" ")
        header = (
            name
            + b"0".ljust(12, b" ")
            + b"0".ljust(6, b" ")
            + b"0".ljust(6, b" ")
            + b"100644".ljust(8, b" ")
            + str(len(der)).encode("ascii").ljust(10, b" ")
            + b"`\n"
        )
        assert len(header) == 60, f"Unexpected ar header length for {label}: {len(header)}"
        parts.append(header)
        parts.append(der)
        if len(der) & 1:
            parts.append(b"\n")
    return b"".join(parts)


def format_c_byte_array(data: bytes, per_line: int = 16) -> str:
    lines: list[str] = []
    for i in range(0, len(data), per_line):
        chunk = ", ".join(f"0x{b:02x}" for b in data[i : i + per_line])
        lines.append("    " + chunk + ",")
    return "\n".join(lines)


def main() -> int:
    blocks: list[str] = []
    der_entries: list[tuple[str, bytes]] = []
    manifest_lines: list[str] = []

    for label, url, expected_fp in ROOT_SOURCES:
        print(f"Fetching {label}: {url}")
        pem, der_sha = fetch_pem(url, expected_fp)
        print(f"  DER SHA-256: {der_sha}")
        blocks.append(pem)
        der_entries.append((label, pem_to_der(pem)))
        manifest_lines.append(f"// - {label}: {url}\n//   DER SHA-256: {der_sha}")

    bundle = "\n".join(blocks) + "\n"
    OUT_PEM.write_text(bundle, encoding="utf-8")

    ar_bytes = build_unix_ar(der_entries)
    ar_sha = hashlib.sha256(ar_bytes).hexdigest()
    print(f"Built ar archive for ESP8266 CertStore: {len(ar_bytes)} bytes (SHA-256: {ar_sha})")

    header = (
        "#pragma once\n\n"
        "// Auto-generated by certs/update_certs.py - DO NOT EDIT MANUALLY.\n"
        + "\n".join(manifest_lines)
        + "\n\n"
        "#if defined(ARDUINO)\n"
        "#include <Arduino.h>\n"
        "#define OTN_PROGMEM PROGMEM\n"
        "#else\n"
        "#define OTN_PROGMEM\n"
        "#endif\n"
        "#include <cstddef>\n"
        "#include <cstdint>\n\n"
        "#define OTN_CERTS_POPULATED 1\n\n"
        "namespace otn {\n"
        "namespace certs {\n\n"
        'static const char kRootCaBundlePem[] OTN_PROGMEM = R"PEM(\n'
        + bundle
        + ')PEM";\n\n'
        f'constexpr const char* kRootCaArSha256 = "{ar_sha}";\n'
        f"constexpr size_t kRootCaArSize = {len(ar_bytes)};\n"
        "static const uint8_t kRootCaAr[] OTN_PROGMEM = {\n"
        + format_c_byte_array(ar_bytes)
        + "\n};\n\n"
        "}  // namespace certs\n"
        "}  // namespace otn\n"
    )
    OUT_HEADER.write_text(header, encoding="utf-8")
    print(f"Wrote {OUT_PEM} and {OUT_HEADER}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
