# Step 10: Developer Platform (Gate 5)

> **Timeline:** Months 13–15  
> **Gate After:** **Gate 5** (Self-serve onboarding)  
> **Status:** `NOT STARTED`  
> **Prerequisites:** **Gate 4 Passed** ([Step 09](09-commercial-v1-gate4.md))  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Launch the self-service developer platform (`backend/` + `portal/`): authentication, projects & license keys, usage analytics, billing, and effects CDN so customers onboard without engineering support.

---

## Step-by-Step Checklist

### 10.1 Backend Modules (`backend/`)
- [ ] Implement NestJS + PostgreSQL + Redis modular monolith: Auth, Projects & Keys, Licensing, Usage Metering, Billing
- [ ] Implement Effects CDN distribution with signed URLs / versioned `.far` bundles

### 10.2 Developer Portal (`portal/`)
- [ ] Build Next.js developer dashboard (sign-up, create project, generate license key, download SDK/samples)
- [ ] Add usage analytics & quota/billing views
- [ ] Add interactive quickstart & effect catalog browser

---

## Exit Criteria & Gate 5 Review

- [ ] Backend and portal deployed with automated monitoring & backups
- [ ] **Gate 5:** A new customer reaches a **first processed frame** self-serve using the portal and docs without contacting the team
