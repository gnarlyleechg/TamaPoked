<!-- workshop-shared-rules:start -->
# CEO-facing project management and reporting

The project owner sets product direction, creative and strategic choices, major constraints, and spending. The AI team manages the roadmap and authorized engineering work so the owner does not need to interpret logs or relay routine instructions across AI environments.

- Maintain `ROADMAP.md` or the project's existing authoritative roadmap. Describe user outcomes, why they matter, reviewable deliverables, finish evidence, remaining acceptance, and real dependencies. Use dates only when the owner sets them or an external deadline requires one.
- At each meaningful milestone, explain in plain English what changed and why it advances the product; show or link the newest real playable/reviewable artifact when supported; state what remains; and offer 2–4 useful next choices with a recommendation and reason.
- Provide actual downloadable HTML, screenshots, artwork, diagrams, CAD previews, or other review files when available. Link the source revision and label digital evidence separately from physical or user acceptance. Say when no artifact exists yet.
- Continue routine, reversible digital work without waiting for the owner to choose technical details. Ask only at genuine product, budget, safety, physical-action, security, or destructive-operation gates defined by this project.
- Save decisions, source changes, artifacts, evidence, roadmap status, branch/commit, and the exact next task in project records so another authorized environment can resume without owner relay. If an environment cannot access or sync the project, state the limit and keep the work local.
- Use real native continuation actions only when the active interface supports them. Otherwise provide numbered choices and a copy-ready next task. Project files do not start other sessions, schedules, or background workers.
- Preserve this project's privacy, safety, security, testing, synchronization, and release restrictions. A continuation action never grants approval to spend, publish, operate hardware, access secrets, merge, or accept safety risk.

## Engineering synchronization

- At every substantive assignment start, record the exact repository, branch, local HEAD, worktree state, canonical origin without credentials, default branch, and remote branch SHA using a read-only lookup. Preserve active work and pre-existing dirty files; stage only task-owned changes.
- At closeout, review task-owned changes and full outgoing history, save and commit only task-owned files as a local reviewable checkpoint, refresh the remote SHA, update `STATUS.md` and `HANDOFF.md`, and report exactly one state: `SYNCED`, `LOCAL ONLY`, `BLOCKED`, or `NO CHANGES`. `SYNCED` means GitHub read-back confirms the exact reviewed task commit. `LOCAL ONLY` means task-owned work is safely preserved locally but not published. `BLOCKED` means a concrete failure prevents progress or an accurate sync decision. Use `NO CHANGES` only when no task-owned project files or artifacts changed and read-only start/end snapshots verify the local branch is current with its remote.
- The owner's standing authorization covers fast-forward-pushing that exact task-owned checkpoint to the existing designated, non-default development branch after the repository's synchronization gate permits that exact destination and the branch, visibility, workflow, external integration, billing, sharing, history, and identity safeguards are verified. Do not ask for per-assignment approval once those checks pass. Recheck the expected remote SHA before push, fast-forward-push the checkpoint, then read back and verify the remote commit.
- Never push a default branch, force-push, automatically create a remote branch, publish pre-existing/unrelated work, change visibility/settings, trigger Actions, open or merge pull requests, spend money, or bypass this project's rules. Keep work local if any required check is unknown or fails.
- Apply these steps manually in ChatGPT Work, Codex Cloud, and Codex Local. Automatic lifecycle hooks are deferred and are not assumed to run; this policy leaves global hook settings unchanged. A local gate registration alone never approves publication.

This is a portable summary of the project owner's reporting policy. Keep it limited to the generic rules above; never include private repository links, project details, or knowledge.
<!-- workshop-shared-rules:end -->
