# Performance Targets & Release Thresholds

> **Locked in:** Step 01 (Foundation)  
> **Reference Device Baseline:** Lowest-tier Android reference device (see `docs/device-lab.md`)  
> **Working Resolution:** 720p (1280×720) @ 30 FPS

---

## 1. Frame & Latency Budgets

| Metric | Target (Lowest Reference Device) | Measurement Method |
|---|---|---|
| **Render Budget (Total)** | **≤ 24.0 ms** @ 720p | GPU timer queries (`ReadGpuTimerNs()`) across Passes 1–8 |
| **Inference Budget** | **≤ 20.0 ms** per inference cycle | Async inference worker wall-clock timer (never blocks render thread) |
| **End-to-End P95 Latency** | **≤ 50.0 ms** | Camera frame timestamp to displayed output frame |
| **Host Benchmark Baseline** | Recorded per commit | `tools/benchmark/` (`far_benchmark --frames 300 --json`) |

---

## 2. Tracking Accuracy & Stability

| Metric | Target | Measurement Method |
|---|---|---|
| **Landmark Jitter (Static Face)** | **≤ 1.5% IOD** (Inter-Ocular Distance) RMS | Fixed test video dataset (`tests/datasets/README.md`) |
| **Landmark Mean Error** | **≤ 3.0% IOD** across Fitzpatrick I–VI | Fixed test video dataset |
| **Face Loss Recovery** | **≤ 2 frames** re-acquisition | Occlusion / fast-motion clips |

---

## 3. Memory, Binary Size & Thermal Soak

| Metric | Target | Measurement Method |
|---|---|---|
| **Peak Working Set (RSS)** | **≤ 150 MB** (SDK + models) | `getrusage` / Android `Debug.MemoryInfo` |
| **Core Native Binary (`libfar_core.so`)** | **≤ 8 MB** (stripped, `arm64-v8a`) | CI size check |
| **10-Min Thermal Soak** | **< 1.0% dropped frames**, **≤ 5 °C** temp rise | 10-minute continuous run on all 5 reference devices |
| **Crash-Free Sessions** | **≥ 99.9%** | Beta telemetry / Gate 4 release gate |
