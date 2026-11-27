# TamaPoke Project Recovery Migration Plan

> **For agentic workers:** Use superpowers:executing-plans to carry out each task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Import the recovery package into the existing TamaPoked checkout while preserving current source and keeping private or uncleared materials local.

**Architecture:** Preserve the archive intact in an ignored `local-only/` directory. Add a public-safe knowledge base under `docs/tamapoke/`; do not overlay the archived firmware subset or change game behavior. Record the verified repository baseline, current evidence, limits, and next work in `STATUS.md` and `HANDOFF.md`.

**Tech Stack:** Git, Markdown, standalone HTML, Playwright, WSL2 Ubuntu 24.04, GCC, SDL2.

**Spec:** The user's 2026-11-27 migration request and the recovered `PROJECT_MASTER.md`, `MIGRATION_AUDIT.md`, `DESIGN_DECISIONS.md`, `ASSET_INVENTORY.md`, `PAINT_ACTIVITY_SPECIFICATION.md`, hardware/safety records, version history, and verification status in the local recovery copy.

## Global Constraints

- Preserve previous engineering work, approved artwork, playable games, source code, design decisions, firmware, and mechanical designs.
- Preserve the approved Paint activity, its circular canvas, expanded color selection, curved bottom controls, and clear/home confirmations.
- Keep the approved Paint activity in scope; do not import another project's full creative suite.
- Keep private family information and artwork/assets without verified distribution rights local because the GitHub repository is public.
- Preserve the Waveshare ESP32 hardware requirements, PETG enclosure, battery requirements, safety considerations, and approved/rejected decisions.
- Do not begin additional game development before migration is complete.
- No paid services, GitHub Actions, automatic merges, or hardware flashing.
- Use the verified WSL2 Ubuntu environment for native C++ and SDL2 emulator testing when required.
- Publish only when the local synchronization gate approves the exact existing non-default branch and every safeguard is verified.

## Review Focus

- Stale archived source or branch labels must not replace the exact current public repository state.
- Private records and uncleared artwork must remain ignored and absent from the task commit.
- Approved design, rejected alternatives, and proposed candidates must retain distinct status and provenance.
- Paint scope and the requested controls/confirmations must remain explicit without children's names in public-facing UI or docs.
- Digital verification must remain separate from owner reports, firmware/device verification, physical fit, battery safety, and child-use approval.

---

### Task 1: Preserve and classify the recovery package

**Files:**
- Modify: `.gitignore`
- Create locally, ignored: the extracted recovery package under `local-only/`

**Interfaces:**
- Consumes: The supplied ZIP and its source manifest.
- Produces: An intact local extraction, archive hash, and verified ignore boundary for the audit.

- [x] Validate archive entry paths and file types, extract without overwriting existing project files, record SHA-256 and entry counts, and verify `git check-ignore` covers the extracted copy.

### Task 2: Establish the project knowledge base

**Files:**
- Create: `docs/tamapoke/PROJECT_MASTER.md`
- Create: `ROADMAP.md`
- Create: `docs/tamapoke/DEVELOPMENT_BACKLOG.md`
- Create: `docs/tamapoke/DESIGN_DECISIONS.md`
- Create: `docs/tamapoke/ASSET_INVENTORY.md`
- Create: `docs/tamapoke/PAINT_ACTIVITY_SPECIFICATION.md`
- Create: `docs/tamapoke/GAME_DESIGN_DOCUMENT.md`
- Create: `docs/tamapoke/CHARACTER_AND_ART_DIRECTION.md`
- Create: `docs/tamapoke/HARDWARE_AND_ENCLOSURE.md`
- Create: `docs/tamapoke/CHILD_SAFETY_REQUIREMENTS.md`
- Create: `docs/tamapoke/VERIFICATION_STATUS.md`
- Create: `docs/tamapoke/VERSION_HISTORY.md`
- Create: `docs/tamapoke/DEVICE_CHECKLIST.md`
- Create: `docs/tamapoke/MIGRATION_AUDIT.md`
- Create: `STATUS.md` and `HANDOFF.md`

**Interfaces:**
- Consumes: The preserved source records and fresh read-only repository inspection.
- Produces: A privacy-safe, linked knowledge base, roadmap, prioritized backlog, status, and next-task handoff.

- [x] Separate approved decisions, rejected concepts, drafts, historical reports, current verification, and open owner/safety gates.
- [x] Document the selected hardware, latest digital enclosure baseline, battery boundary, Paint approval, art rights, and unfinished work without overstating evidence.
- [x] Check all task-owned tracked documents for family names, private paths, and restricted asset payloads.

### Task 3: Reconcile and verify the playable artifacts

**Files:**
- Modify: `docs/tamapoke/MIGRATION_AUDIT.md`, `docs/tamapoke/VERIFICATION_STATUS.md`, `STATUS.md`, `HANDOFF.md`
- Preserve locally: The approved standalone Paint HTML and source package

**Interfaces:**
- Consumes: Task 1's archive copy and Task 2's project records.
- Produces: Exact repository/PR version reconciliation and current verification evidence for Paint and the SDL2 emulator, with physical limits clearly stated.

- [x] Compare the public default branch and recovered PR/commit records read-only; leave firmware and existing worktrees unchanged.
- [x] Attempt to exercise the approved standalone Paint interactions in a browser and record outcomes; if the local URL is blocked, retain the static-only limitation and do not bypass browser policy. The browser rejected `file:` URLs, so dynamic interactions remain unverified.
- [x] Run the repository's existing native C++/SDL2 checks in the verified WSL2 environment; record the sprite-only failure and missing generated assets without weakening tests.

### Task 4: Review and close out locally

**Files:**
- Modify: all Task 2/3 files as needed

**Interfaces:**
- Consumes: Completed migration records and verification outputs.
- Produces: Reviewed local checkpoint, concise CEO report, and one accurately labeled synchronization state.

- [x] Inspect the full task diff, file privacy boundary, and outgoing history; commit only task-owned public-safe files locally.
- [x] Refresh the exact remote SHA and update `STATUS.md` and `HANDOFF.md` with evidence, limits, and one next task.
- [x] Report `SYNCED`, `LOCAL ONLY`, `BLOCKED`, or `NO CHANGES` accurately; do not create a remote branch, push the default branch, or publish restricted materials. Closeout is `LOCAL ONLY` because the exact branch has no verified publish approval.
