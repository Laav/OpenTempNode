#!/usr/bin/env python3
"""Check expiration dates of all Root CA certificates in certs/ca_bundle.pem.

Uses OpenSSL (standard on Linux/macOS CI runners) with zero extra Python deps.
Fails if any certificate is expired or expires within --fail-days (default 180).
Warns if any certificate expires within --warn-days (default 365).
"""

from __future__ import annotations

import argparse
import datetime as dt
import pathlib
import re
import subprocess
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
DEFAULT_BUNDLE = REPO_ROOT / "certs" / "ca_bundle.pem"


def split_pem_certs(pem_text: str) -> list[str]:
    return re.findall(
        r"-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----",
        pem_text,
        re.DOTALL,
    )


def inspect_cert(pem_block: str) -> tuple[str, dt.datetime, dt.datetime]:
    proc = subprocess.run(
        ["openssl", "x509", "-noout", "-subject", "-dates"],
        input=pem_block.encode("ascii"),
        capture_output=True,
        check=True,
    )
    out = proc.stdout.decode("utf-8", errors="replace")
    subj_m = re.search(r"^subject=(.+)$", out, re.MULTILINE)
    nb_m = re.search(r"^notBefore=(.+)$", out, re.MULTILINE)
    na_m = re.search(r"^notAfter=(.+)$", out, re.MULTILINE)
    if not (subj_m and nb_m and na_m):
        raise ValueError(f"Could not parse openssl x509 output:\n{out}")

    fmt = "%b %d %H:%M:%S %Y %Z"
    not_before = dt.datetime.strptime(re.sub(r"\s+", " ", nb_m.group(1).strip()), fmt).replace(
        tzinfo=dt.timezone.utc
    )
    not_after = dt.datetime.strptime(re.sub(r"\s+", " ", na_m.group(1).strip()), fmt).replace(
        tzinfo=dt.timezone.utc
    )
    return subj_m.group(1).strip(), not_before, not_after


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--bundle", type=pathlib.Path, default=DEFAULT_BUNDLE)
    ap.add_argument("--fail-days", type=int, default=180)
    ap.add_argument("--warn-days", type=int, default=365)
    args = ap.parse_args()

    if not args.bundle.exists():
        print(f"[ca_expiry] ERROR: {args.bundle} not found", file=sys.stderr)
        return 1

    certs = split_pem_certs(args.bundle.read_text(encoding="utf-8"))
    if not certs:
        print(f"[ca_expiry] ERROR: no PEM certificates found in {args.bundle}", file=sys.stderr)
        return 1

    now = dt.datetime.now(dt.timezone.utc)
    failed = False
    warnings = 0

    print(f"[ca_expiry] Checking {len(certs)} certificates in {args.bundle} (now={now.date()})")
    for idx, pem in enumerate(certs, start=1):
        subject, not_before, not_after = inspect_cert(pem)
        days_left = (not_after - now).days
        status = "OK"
        if now < not_before:
            status = "NOT_YET_VALID"
            failed = True
        elif days_left <= 0:
            status = "EXPIRED"
            failed = True
        elif days_left < args.fail_days:
            status = f"EXPIRING_SOON(<{args.fail_days}d)"
            failed = True
        elif days_left < args.warn_days:
            status = f"WARN(<{args.warn_days}d)"
            warnings += 1
        print(f"  [{idx}] {status:20s} {days_left:5d}d left (until {not_after.date()})  {subject}")

    if failed:
        print("[ca_expiry] FAIL: one or more CA certificates are expired or expiring soon!", file=sys.stderr)
        return 1
    if warnings:
        print(f"[ca_expiry] OK with {warnings} warning(s)")
    else:
        print(f"[ca_expiry] OK: all {len(certs)} Root CAs valid >= {args.warn_days} days")
    return 0


if __name__ == "__main__":
    sys.exit(main())
