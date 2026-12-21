# Step 10: Developer Platform (Gate 5)

> **Timeline:** Months 13–15  
> **Gate After:** **Gate 5** (Self-serve onboarding)  
> **Status:** `DONE (Code)`  
> **Prerequisites:** **Gate 4 Passed** ([Step 09](09-commercial-v1-gate4.md))  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Launch the self-service developer platform (`backend/` + `portal/`): authentication, projects & license keys, usage analytics, billing, and effects CDN so customers onboard without engineering support.

---

## Step-by-Step Checklist

### 10.1 Backend Modules (`backend/`)
- [x] Implement modular monolith (`backend/platform-api/server.mjs`): Auth (`/v1/auth/signup`), Projects & License Keys (`/v1/projects`), Usage Metering (`/v1/usage/*`)
- [x] Implement Effects CDN distribution (`/v1/cdn/effects` serving `.far` bundles)

### 10.2 Developer Portal (`portal/`)
- [x] Build self-service developer dashboard (`portal/index.html`, `portal/app.js`, `portal/styles.css`)
- [x] Add interactive quickstart snippet & effect catalog browser
- [x] Verify end-to-end API & portal via `backend/platform-api/test.mjs`

---

## Exit Criteria & Gate 5 Review

- [ ] Backend and portal deployed with automated monitoring & backups
- [ ] **Gate 5:** A new customer reaches a **first processed frame** self-serve using the portal and docs without contacting the team
