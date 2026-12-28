#!/usr/bin/env python3
"""Read-only check for newer versions of pinned PlatformIO dependencies.

Never modifies platformio.ini or upgrades dependencies automatically.
"""

from __future__ import annotations

import configparser
import json
import pathlib
import sys
import urllib.parse
import urllib.request

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent


def parse_pinned_deps(ini_path: pathlib.Path) -> list[tuple[str, str, str]]:
    cfg = configparser.ConfigParser(interpolation=None)
    cfg.read(ini_path, encoding="utf-8")
    items: list[tuple[str, str, str]] = []
    for line in cfg.get("common", "lib_deps", fallback="").splitlines():
        s = line.strip()
        if not s or s.startswith(";") or s.startswith("#") or "@" not in s:
            continue
        owner_name, ver = s.split("@", 1)
        owner_name = owner_name.strip()
        ver = ver.strip().lstrip("^~")
        if "/" in owner_name:
            owner, name = owner_name.split("/", 1)
            items.append((owner.strip(), name.strip(), ver))
    return items


def fetch_latest_pio_lib(owner: str, name: str) -> str | None:
    enc_owner = urllib.parse.quote(owner, safe="")
    enc_name = urllib.parse.quote(name, safe="")
    url = f"https://api.registry.platformio.org/v3/packages/{enc_owner}/library/{enc_name}"
    req = urllib.request.Request(url, headers={"User-Agent": "open-temp-node-dep-check/1.0"})
    with urllib.request.urlopen(req, timeout=15) as resp:
        data = json.loads(resp.read().decode("utf-8"))
    ver_obj = data.get("version") or {}
    return ver_obj.get("name")


def normalize_version(ver: str) -> tuple[int, ...]:
    parts: list[int] = []
    for p in ver.split("."):
        if p.isdigit():
            parts.append(int(p))
        else:
            break
    while len(parts) < 3:
        parts.append(0)
    return tuple(parts)


def main() -> int:
    deps = parse_pinned_deps(REPO_ROOT / "platformio.ini")
    if not deps:
        print("[deps] No pinned lib_deps found")
        return 0

    print("[deps] Read-only outdated dependency report (no automatic upgrades):")
    updates = 0
    for owner, name, pinned in deps:
        try:
            latest = fetch_latest_pio_lib(owner, name)
            if latest and normalize_version(latest) != normalize_version(pinned) and latest != pinned:
                print(f"  OUTDATED  {owner}/{name}: pinned={pinned} -> latest={latest}")
                updates += 1
            elif latest:
                print(f"  CURRENT   {owner}/{name}: pinned={pinned} (registry={latest})")
            else:
                print(f"  UNKNOWN   {owner}/{name}: pinned={pinned} (no version returned)")
        except Exception as exc:
            print(f"  SKIP      {owner}/{name}: pinned={pinned} (registry lookup failed: {exc})")
    print(f"[deps] Done: {updates} package(s) have a newer release available.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
