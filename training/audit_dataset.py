#!/usr/bin/env python3
"""Audits dataset balance across Fitzpatrick I-VI skin tones and annotation completeness."""

import argparse
import json
from pathlib import Path
import sys

FITZPATRICK_TYPES = ("I", "II", "III", "IV", "V", "VI")


def audit_records(records: list[dict], min_per_bucket: int = 100) -> tuple[bool, dict]:
    counts = {k: 0 for k in FITZPATRICK_TYPES}
    missing_labels = 0
    for rec in records:
        fitz = str(rec.get("fitzpatrick", "")).upper()
        if fitz in counts:
            counts[fitz] += 1
        if not rec.get("landmarks") and not rec.get("mask_path"):
            missing_labels += 1

    underrepresented = [k for k, v in counts.items() if v < min_per_bucket]
    passed = (missing_labels == 0) and (len(underrepresented) == 0)
    return passed, {
        "total": len(records),
        "counts": counts,
        "missing_labels": missing_labels,
        "underrepresented": underrepresented,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--manifest", type=Path, help="JSONL or JSON dataset manifest")
    parser.add_argument("--min-per-bucket", type=int, default=100)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()

    if args.self_test:
        sample = [{"fitzpatrick": ft, "landmarks": [0.5, 0.5]} for ft in FITZPATRICK_TYPES for _ in range(5)]
        ok, report = audit_records(sample, min_per_bucket=5)
        assert ok, f"Expected self-test to pass: {report}"
        print("Dataset audit self-test PASSED:", json.dumps(report))
        return 0

    if not args.manifest or not args.manifest.is_file():
        print("ERROR: provide --manifest <path> or --self-test", file=sys.stderr)
        return 1

    records = json.loads(args.manifest.read_text(encoding="utf-8"))
    ok, report = audit_records(records, args.min_per_bucket)
    print(json.dumps(report, indent=2))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
