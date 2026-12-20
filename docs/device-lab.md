# Reference Device Lab (5 Android Devices)

> **Locked in:** Step 01 (Foundation)  
> **Target:** 2 Low-end + 2 Mid-range + 1 Flagship Android (`arm64-v8a`, API 24+)

---

## Device Matrix

| Slot | Tier | Target GPU | Recommended Models (Examples) | Assigned Device | SoC / GPU | Android API | Provisioned |
|---|---|---|---|---|---|---|---|
| **D1** | Low-end #1 | Mali | Redmi 12C / Galaxy A04e (Mali-G52) | *TBD (assign physical unit)* | TBD | API 24–33 | `[ ]` |
| **D2** | Low-end #2 | PowerVR / Adreno low | Moto E13 / Nokia C32 / Budget Adreno | *TBD (assign physical unit)* | TBD | API 24–33 | `[ ]` |
| **D3** | Mid-range #1 | Adreno | Pixel 6a / Galaxy A54 / OnePlus Nord | *TBD (assign physical unit)* | TBD | API 31–34 | `[ ]` |
| **D4** | Mid-range #2 | Mali | Redmi Note 12 Pro / Galaxy A34 | *TBD (assign physical unit)* | TBD | API 31–34 | `[ ]` |
| **D5** | Flagship | Latest Adreno / Mali | Pixel 8/9 Pro or Galaxy S24 (`arm64-v8a`) | *TBD (assign physical unit)* | TBD | API 34–35 (16 KB) | `[ ]` |

---

## Provisioning Checklist (Per Physical Device)

- [ ] USB Debugging enabled & `adb devices` verified
- [ ] Thermal & battery monitoring baseline recorded
- [ ] Fixed camera mount / test rig verified for repeatable Step 03–04 benchmarks
- [ ] Step 02 (`30 FPS @ 720p` passthrough) and Step 04 (`10-min soak`) results logged
