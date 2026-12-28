#!/usr/bin/env python3
"""Verify web asset generation: lossless gzip round-trip, determinism, and UI markers."""

from __future__ import annotations

import gzip
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO_ROOT / "tools"))

import gen_web_assets  # noqa: E402


REQUIRED_IDS = [
    "hdrName", "hdrMeta", "hdrBadge", "favicon", "tabs",
    "tab-setup", "tab-status", "tab-wifi", "tab-api", "tab-sys", "tab-maint", "tab-help",
    "sTemp", "sTempLbl", "sTempCal", "sSensor", "yLog", "otaUploadCard", "wifiTxPowerWrap",
    "offline", "netInfo", "dns_external", "nPhase",
]

REQUIRED_FUNCTIONS = [
    "loadStatus", "loadCfg", "saveCfg", "saveWifi", "saveApi", "saveOta",
    "exportConfig", "importConfig", "runTestSend", "checkUpdate", "installOta",
    "uploadOta", "submitSetup", "updateHelpBoard", "setFavicon",
    "scanWifi", "scanSetupWifi", "saveDns", "exportDiag", "waitForRestart",
]


def parse_header_bytes(header_text: str) -> bytes:
    m = re.search(r"kIndexHtmlGz\[\]\s+PROGMEM\s*=\s*\{(.*?)\};", header_text, re.DOTALL)
    if not m:
        raise AssertionError("kIndexHtmlGz array not found in generated header")
    vals = [int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]{2}", m.group(1))]
    if not vals:
        raise AssertionError("kIndexHtmlGz array is empty")
    return bytes(vals)


def main() -> int:
    src_path = REPO_ROOT / "src" / "web" / "web_assets.h"
    out_path = REPO_ROOT / "include" / "generated" / "web_assets_gz.h"

    src_text = src_path.read_text(encoding="utf-8")
    raw_html = gen_web_assets.extract_html(src_text)
    raw_bytes = raw_html.encode("utf-8")

    # 1. Determinism check (two compressions produce byte-identical gzip output).
    gz1 = gen_web_assets.compress_lossless(raw_html)
    gz2 = gen_web_assets.compress_lossless(raw_html)
    assert gz1 == gz2, "gzip output is not deterministic"

    # 2. Gzip header flags check (magic 1f 8b, deflate 08, mtime == 0).
    assert gz1[:3] == b"\x1f\x8b\x08", "invalid gzip header magic/method"
    assert gz1[4:8] == b"\x00\x00\x00\x00", "gzip mtime must be 0 for reproducible builds"

    # 3. Exact lossless round-trip (preserves <pre>, <textarea>, template literals, Unicode).
    roundtrip = gzip.decompress(gz1)
    assert roundtrip == raw_bytes, "decompressed asset does not match source HTML byte-for-byte"

    # 4. Synthetic whitespace-sensitive regression test.
    sample = "<pre>\n  indented\n</pre>\n<script>\nconst s=`line1\n// kept\nline3`;\n</script>\n"
    sample_gz = gen_web_assets.compress_lossless(sample)
    assert gzip.decompress(sample_gz).decode("utf-8") == sample, "whitespace-sensitive content altered"

    # 5. Regenerate header and verify generated array decompresses identically.
    gen_web_assets.generate()
    header_bytes = parse_header_bytes(out_path.read_text(encoding="utf-8"))
    assert header_bytes == gz1, "generated header bytes differ from direct compression"
    assert gzip.decompress(header_bytes) == raw_bytes, "header decompression mismatch"

    # 6. Check essential DOM IDs and JS functions are intact.
    for dom_id in REQUIRED_IDS:
        assert f'id="{dom_id}"' in raw_html, f"missing required DOM id: {dom_id}"
    for fn in REQUIRED_FUNCTIONS:
        assert f"function {fn}(" in raw_html, f"missing required JS function: {fn}"

    ratio = len(gz1) / len(raw_bytes) * 100.0
    print(
        f"[test_web_assets] OK: raw={len(raw_bytes)} B, gz={len(gz1)} B ({ratio:.1f}%), "
        f"lossless round-trip verified, {len(REQUIRED_IDS)} IDs and {len(REQUIRED_FUNCTIONS)} JS functions intact"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
