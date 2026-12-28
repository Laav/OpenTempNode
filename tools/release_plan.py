#!/usr/bin/env python3
"""Decides whether the release workflow publishes a version, and which one.

Two routes lead to a release:
  - a pushed tag (for example by publishing a release page in GitHub), or
  - a merge into main that changes the version in the file RELEASE.

Prints `publish=true|false` and `tag=<version>` for GITHUB_OUTPUT. Stops with an error when the
version is not exactly the one the firmware is built with, or has no section in CHANGELOG.md.

Usage: python tools/release_plan.py --ref <git ref> [--existing-tags <file with one tag per line>]
"""
import argparse
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent


def plan(ref, release_file, platformio_ini, changelog, existing_tags):
    """Returns (publish, version). Raises ValueError when the version may not be released."""
    match = re.search(r"(?m)^fw_version\s*=\s*(\S+)", platformio_ini)
    if not match:
        raise ValueError("Could not read fw_version from platformio.ini.")
    fw_version = match.group(1)

    if ref.startswith("refs/tags/"):
        version = ref[len("refs/tags/"):]
    elif ref == "refs/heads/main":
        version = release_file.strip()
        if version in existing_tags:
            return False, version
    else:
        raise ValueError(f"A release starts from main or from a tag (got: {ref}).")

    if not re.fullmatch(r"OTN-\d+\.\d+\.\d+(-(alpha|beta|rc)(\.\d+)?)?", version):
        raise ValueError(f"Not a valid version: {version!r}.")
    if version != fw_version:
        raise ValueError(f"Release {version} does not match platformio.ini fw_version ({fw_version}).")
    if not re.search(rf"(?m)^## `{re.escape(version)}`", changelog):
        raise ValueError(f"CHANGELOG.md has no section for {version}.")
    return True, version


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ref", required=True)
    parser.add_argument("--existing-tags", type=pathlib.Path)
    args = parser.parse_args()
    tags = args.existing_tags.read_text(encoding="utf-8").split() if args.existing_tags else []
    try:
        publish, version = plan(
            args.ref,
            (ROOT / "RELEASE").read_text(encoding="utf-8"),
            (ROOT / "platformio.ini").read_text(encoding="utf-8"),
            (ROOT / "CHANGELOG.md").read_text(encoding="utf-8"),
            tags,
        )
    except ValueError as error:
        print(f"::error::{error}", file=sys.stderr)
        return 1
    print(f"publish={'true' if publish else 'false'}")
    print(f"tag={version}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
