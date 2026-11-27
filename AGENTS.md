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

- At assignment start, record the exact project, branch, local HEAD, canonical origin without credentials, default branch, and exact remote branch SHA using a read-only lookup. Preserve active work and dirty files. If the repository identity or SHA cannot be confirmed, record that and keep work local.
- Use an isolated branch or managed worktree when available. Never switch or clean an active checkout to create a branch. Do not stage unrelated or pre-existing changes.
- At closeout, compare local HEAD and current remote SHA with the start snapshot. Update concise `STATUS.md` and `HANDOFF.md` with the branch, commit, artifacts, evidence, sync state, blocker, and next task. Report exactly one state: `SYNCED`, `LOCAL ONLY`, `BLOCKED`, or `NO CHANGES`.
- Before publication, review the complete outgoing history and changed files for secrets, private data, sharing rights, generated assets, large files, author identity, and unrelated content. Recheck the expected remote SHA and destination branch.
- Publish only an exact reviewed commit on an explicitly approved non-default branch after the repository's branch, visibility, workflow, external integration, billing, sharing, history, and identity safeguards are verified. The expected remote SHA must still match and the worktree must be clean. Never force-push or automatically create remote branches. The synchronization gate does not authorize starting workflows, opening or merging pull requests, or spending money; those need separate explicit owner authorization and checks. Keep changes local when any required check is unknown or fails.
- Apply these steps manually in ChatGPT Work and Codex Cloud; local hooks are not assumed to run there. Registering a project in a local synchronization gate never approves publication.

This is a portable summary of the project owner's reporting policy. Keep it limited to the generic rules above; never include private repository links, project details, or knowledge.
<!-- workshop-shared-rules:end -->
