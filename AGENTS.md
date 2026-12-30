# Repository Rules

## Git Identity & Attribution (Mandatory)

- **No AI attribution:** Never add `Co-authored-by` trailers, footers, or any AI/agent
  attribution text to commit messages or pull requests.
- **Owner identity only:** All commits must be authored and committed strictly under the
  repository owner's local/global git configuration (`git config user.name` and
  `git config user.email`, i.e., `chilmannafis5-cloud` / `chilmannafis5@gmail.com`).
- **No identity overrides:** Never run `git config --local user.name`,
  `git config --local user.email`, `--author=...`, or set `GIT_AUTHOR_*` /
  `GIT_COMMITTER_*` environment variables with an agent or bot identity (such as
  `OpenEngine Agent`). If `git config user.name` or `user.email` is missing, stop and ask
  the user rather than inventing one.

## Staging Safety

- Stage only explicit file paths. Never run `git add -A` or `git add .`.
- Never stage generated `build/` outputs (and keep `OLD-PROJECT/` deleted/ignored per `v0.4.2-archive-old-project` cleanup).
- Run `git diff --cached --check` before committing.

## Engineering Discipline & Honesty Gate (Mandatory)

- **Atomic small slices:** Break every feature or refactor into small, isolated steps
  (`one verified slice = one commit`) with clear scope and measurable acceptance criteria.
  Do not bundle unrelated architectural changes together.
- **Resonance & zero dead code:** New code must integrate cleanly with existing code through
  a single source of truth (never duplicating collision, navigation, or simulation state).
  Whenever a new system replaces a legacy path (e.g., True 3D Witness replacing legacy
  2.5D), explicitly schedule and execute clean retirement of the superseded path — never
  leave permanent dead code or silent dual-path debt.
- **Strict honesty — repeat until pass:** Never fabricate, inflate, or soften results. If
  any test, probe, performance gate, or boundary audit fails, report `FAIL` verbatim, fix
  the root cause, and re-verify until it genuinely passes without loosening thresholds.
  Never claim a build is warning-free while compiler warnings remain. Never claim outdated
  docs or partial features are complete.
