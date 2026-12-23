# Repository Guidelines

- **Follow local conventions.** Preserve unrelated edits and user data. See [design/README.md](design/README.md) for the design and [game/README.md](game/README.md) for build and test commands.
- **Verify your changes.** Run the checks relevant to the files you changed and use `git diff --check` to catch whitespace errors.

## Git workflow

- **Pull before editing.** On a clean branch with a configured upstream, use `git pull --rebase` to get the latest changes.
- **Commit each completed change.** Run its checks, stage only the files that belong to it, and use a short, descriptive commit subject. Keep secrets, sessions, and local generated state out of version control.
- **Resolve conflicts during rebase.** Inspect both sides, stage the resolved files, and run `git rebase --continue`. Use `git rebase --abort` if you need to restore the branch. Rerun the relevant checks after resolving conflicts.
- **Push to the intended upstream.** Run `git pull --rebase` before pushing. If the push is rejected because the remote advanced, pull with rebase and retry. Get explicit approval before force-pushing. In pull requests, summarize the change and the checks run.
