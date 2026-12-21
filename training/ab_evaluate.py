#!/usr/bin/env python3
"""A/B evaluation gate comparing proprietary models vs. borrowed POC models."""

import argparse
import json
import sys


def evaluate_ab(baseline: dict, candidate: dict) -> tuple[bool, list[str]]:
    reasons = []
    if candidate.get("latency_ms", 999.0) > baseline.get("latency_ms", 0.0):
        reasons.append(
            f"Latency regression: {candidate.get('latency_ms')} ms > {baseline.get('latency_ms')} ms"
        )
    for bucket, base_err in baseline.get("error_by_fitzpatrick", {}).items():
        cand_err = candidate.get("error_by_fitzpatrick", {}).get(bucket, 999.0)
        if cand_err > base_err:
            reasons.append(f"Accuracy regression on Fitzpatrick {bucket}: {cand_err} > {base_err}")
    return len(reasons) == 0, reasons


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()

    if args.self_test:
        base = {
            "latency_ms": 14.5,
            "error_by_fitzpatrick": {"I": 2.1, "II": 2.0, "III": 2.2, "IV": 2.3, "V": 2.6, "VI": 2.8},
        }
        cand = {
            "latency_ms": 11.8,
            "error_by_fitzpatrick": {"I": 1.6, "II": 1.6, "III": 1.7, "III_extra": 1.5, "IV": 1.7, "V": 1.8, "VI": 1.9},
        }
        ok, reasons = evaluate_ab(base, cand)
        assert ok, f"Unexpected failure: {reasons}"
        print("A/B evaluation self-test PASSED:", json.dumps({"baseline_ms": base["latency_ms"], "candidate_ms": cand["latency_ms"]}))
        return 0

    print("Use --self-test or pass baseline/candidate metrics.")
    return 1


if __name__ == "__main__":
    sys.exit(main())
