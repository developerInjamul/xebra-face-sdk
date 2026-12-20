#!/usr/bin/env python3
"""Verifies that core/ contains zero platform, GL, EGL, Metal, or Apple UI headers."""

from pathlib import Path
import re
import sys

FORBIDDEN_INCLUDE_PATTERNS = [
    r"<\s*jni\.h\s*>",
    r'"\s*jni\.h\s*"',
    r"<\s*android/",
    r'"\s*android/',
    r"<\s*GLES",
    r'"\s*GLES',
    r"<\s*EGL/",
    r'"\s*EGL/',
    r"<\s*Metal/",
    r'"\s*Metal/',
    r"<\s*UIKit/",
    r'"\s*UIKit/',
    r"<\s*CoreVideo/",
    r'"\s*CoreVideo/',
    r"<\s*AVFoundation/",
    r'"\s*AVFoundation/',
    r"<\s*windows\.h\s*>",
    r'"\s*windows\.h\s*"',
]

SOURCE_EXTENSIONS = {".h", ".hpp", ".c", ".cc", ".cpp", ".mm"}


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent
    core_dir = repo_root / "core"
    if not core_dir.is_dir():
        print(f"ERROR: core/ directory not found at {core_dir}", file=sys.stderr)
        return 1

    compiled = [re.compile(pat) for pat in FORBIDDEN_INCLUDE_PATTERNS]
    violations = []

    for path in sorted(core_dir.rglob("*")):
        if not path.is_file() or path.suffix.lower() not in SOURCE_EXTENSIONS:
            continue
        for lineno, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), start=1):
            stripped = line.lstrip()
            if not stripped.startswith("#include"):
                continue
            for regex in compiled:
                if regex.search(stripped):
                    violations.append(f"{path.relative_to(repo_root)}:{lineno}: {stripped}")

    if violations:
        print("Core isolation check FAILED. Forbidden platform/GPU includes found:", file=sys.stderr)
        for v in violations:
            print(f"  - {v}", file=sys.stderr)
        return 1

    print("Core isolation check PASSED (0 forbidden includes in core/).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
