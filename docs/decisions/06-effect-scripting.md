# Decision 06: Effect Scripting & `.far` Package Format

> **Status:** `LOCKED (Step 01)`  
> **Date:** 2026-12-20  
> **Owner:** Effects

## Decision

Use a **declarative `.far` package format** with a bounded **trigger and state-machine layer** (mouth open, blink, head turn, tap, timer). **No embedded native code or arbitrary scripting VM** (e.g., Lua/JS) in V1.

## Rationale

- Eliminates native code execution security risks in downloaded/CDN `.far` bundles.
- Simplifies validation, fuzzing in CI, and Effect Studio (Step 11) export through one deterministic compiler.
