#!/usr/bin/env python3
"""Generate a deterministic CycloneDX 1.5 JSON SBOM from platformio.ini and certs/update_certs.py.

Usage:
  python tools/generate_sbom.py [--output sbom.cdx.json]
"""

from __future__ import annotations

import argparse
import configparser
import json
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent


def parse_fw_version(cfg: configparser.ConfigParser) -> str:
    return cfg.get("common", "fw_version", fallback="OTN-0.0.0").strip()


def parse_lib_deps(raw_lines: str) -> list[tuple[str, str]]:
    deps: list[tuple[str, str]] = []
    for line in raw_lines.splitlines():
        s = line.strip()
        if not s or s.startswith(";") or s.startswith("#") or s.startswith("${"):
            continue
        if "@" in s:
            name, ver = s.split("@", 1)
            deps.append((name.strip(), ver.strip().lstrip("^~")))
        else:
            deps.append((s, "unknown"))
    return deps


def parse_platforms(cfg: configparser.ConfigParser) -> list[tuple[str, str]]:
    seen: dict[str, str] = {}
    for section in cfg.sections():
        if not section.startswith("env:"):
            continue
        plat = cfg.get(section, "platform", fallback="").strip()
        if plat and plat != "native":
            if "@" in plat:
                name, ver = plat.split("@", 1)
                seen[name.strip()] = ver.strip()
            else:
                seen[plat] = "unknown"
    return sorted(seen.items())


def parse_ca_sources() -> list[tuple[str, str]]:
    script = REPO_ROOT / "certs" / "update_certs.py"
    if not script.exists():
        return []
    text = script.read_text(encoding="utf-8")
    m = re.search(r"ROOT_SOURCES\s*=\s*\[(.*?)\]", text, re.DOTALL)
    if not m:
        return []
    return re.findall(r'\(\s*"([^"]+)"\s*,\s*"([^"]+)"', m.group(1))


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--output", type=pathlib.Path, default=REPO_ROOT / "sbom.cdx.json")
    args = ap.parse_args()

    cfg = configparser.ConfigParser(interpolation=None)
    cfg.read(REPO_ROOT / "platformio.ini", encoding="utf-8")
    fw_ver = parse_fw_version(cfg)

    components: list[dict] = []

    for name, ver in parse_lib_deps(cfg.get("common", "lib_deps", fallback="")):
        purl = f"pkg:platformio/{name}@{ver}"
        components.append(
            {
                "type": "library",
                "name": name,
                "version": ver,
                "purl": purl,
                "scope": "required",
            }
        )

    for name, ver in parse_platforms(cfg):
        components.append(
            {
                "type": "platform",
                "name": f"platformio/{name}",
                "version": ver,
                "purl": f"pkg:platformio/{name}@{ver}",
                "scope": "required",
            }
        )

    for label, url in parse_ca_sources():
        components.append(
            {
                "type": "data",
                "name": label,
                "version": "bundled",
                "description": f"Bundled Root CA fetched from {url}",
                "scope": "required",
            }
        )

    # Embedded web flasher dependency (pinned in flasher/index.html)
    flasher = REPO_ROOT / "flasher" / "index.html"
    if flasher.exists():
        ft = flasher.read_text(encoding="utf-8")
        m = re.search(r"esp-web-tools@([0-9.]+)", ft)
        if m:
            components.append(
                {
                    "type": "library",
                    "name": "esp-web-tools",
                    "version": m.group(1),
                    "purl": f"pkg:npm/esp-web-tools@{m.group(1)}",
                    "scope": "optional",
                }
            )

    sbom = {
        "bomFormat": "CycloneDX",
        "specVersion": "1.5",
        "version": 1,
        "metadata": {
            "component": {
                "type": "firmware",
                "name": "OpenTempNode",
                "version": fw_ver,
                "licenses": [{"license": {"id": "MIT"}}],
                "externalReferences": [
                    {"type": "vcs", "url": "https://github.com/Laav/OpenTempNode"}
                ],
            }
        },
        "components": components,
    }

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(sbom, indent=2) + "\n", encoding="utf-8")
    print(f"[sbom] Wrote {args.output} ({len(components)} components, version={fw_ver})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
