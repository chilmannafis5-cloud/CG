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
- Never stage generated `build/` outputs or anything under `OLD-PROJECT/`.
- Run `git diff --cached --check` before committing.
