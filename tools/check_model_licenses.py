#!/usr/bin/env python3
"""Validates that every model in models/ has a complete license entry in manifest.json."""

import hashlib
import json
from pathlib import Path
import sys

MODEL_EXTENSIONS = {".tflite", ".onnx", ".mlmodel", ".mlpackage", ".bin", ".param"}
REQUIRED_FIELDS = {
    "name",
    "file",
    "version",
    "sha256",
    "source_url",
    "license_type",
    "license_text_file",
    "redistribution_status",
    "notes",
}


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest()


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent
    models_dir = repo_root / "models"
    licenses_dir = models_dir / "licenses"
    manifest_path = licenses_dir / "manifest.json"

    if not manifest_path.is_file():
        print(f"ERROR: Missing model license manifest at {manifest_path}", file=sys.stderr)
        return 1

    try:
        data = json.loads(manifest_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        print(f"ERROR: Invalid JSON in {manifest_path}: {exc}", file=sys.stderr)
        return 1

    entries = data.get("models")
    if not isinstance(entries, list):
        print("ERROR: manifest.json must contain a 'models' array.", file=sys.stderr)
        return 1

    errors = []
    manifest_files = set()

    for idx, entry in enumerate(entries):
        if not isinstance(entry, dict):
            errors.append(f"Entry #{idx} is not an object.")
            continue
        missing = sorted(REQUIRED_FIELDS - set(entry.keys()))
        if missing:
            errors.append(f"Entry #{idx} ({entry.get('name', 'unknown')}) missing fields: {missing}")
            continue

        rel_model = entry["file"]
        manifest_files.add(rel_model)

        license_file = licenses_dir / entry["license_text_file"]
        if not license_file.is_file():
            errors.append(f"Missing license text file: {license_file.relative_to(repo_root)}")

        model_file = models_dir / rel_model
        if model_file.is_file():
            actual_hash = sha256_file(model_file)
            if entry["sha256"] and entry["sha256"].lower() != actual_hash.lower():
                errors.append(
                    f"SHA-256 mismatch for {rel_model}: expected {entry['sha256']}, got {actual_hash}"
                )

    for path in sorted(models_dir.rglob("*")):
        if path.is_file() and path.suffix.lower() in MODEL_EXTENSIONS:
            rel = str(path.relative_to(models_dir))
            if rel not in manifest_files:
                errors.append(f"Unregistered model file in models/: {rel}")

    if errors:
        print("Model license check FAILED:", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1

    print(f"Model license check PASSED ({len(entries)} manifest entries validated).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
