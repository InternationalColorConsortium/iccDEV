# Linear Stack Workflow

This workflow is for maintainers who need to refresh a feature branch on top of
current `master`, then stack a squash commit or another feature commit above it
without creating a merge commit.

Use it for branch updates such as:

- rebase `pip-install-iccdev` on `origin/master`;
- cherry-pick a reviewed feature commit on top;
- resolve overlaps with a stated preference;
- build and test locally;
- update the remote branch with an exact force-with-lease.

## Principles

1. Keep history linear. Use `git rebase` and `git cherry-pick`, not merge.
2. Work in a clean clone or disposable worktree. Do not rewrite from a dirty
   development checkout.
3. Set repository-local Git defaults that make accidental merge commits fail.
4. Fetch immediately before rewriting and immediately before pushing.
5. Treat conflict preference as explicit. If a maintainer says to prefer the
   stacked commit, `git cherry-pick -X theirs <commit>` makes `theirs` mean the
   commit being picked.
6. Review the rewritten stack with `git range-diff`.
7. Build locally and run the relevant command line tool on a tracked input.
8. Push with an exact `--force-with-lease`; never use plain `--force`.

## Recommended Local Git Configuration

Maintainers should set these defaults once in each iccDEV clone used for branch
grooming. Keep them local to the repository so they do not surprise unrelated
projects.

```bash
git config --local pull.rebase true
git config --local rebase.autoStash true
git config --local rebase.updateRefs true
git config --local branch.autosetuprebase always
git config --local merge.ff only
git config --local fetch.prune true
git config --local rerere.enabled true
git config --local core.hooksPath .githooks
```

These settings make normal `git pull` rebase, make future tracking branches
prefer rebase, reject non-fast-forward `git merge`, prune deleted remote refs on
fetch, remember repeated conflict resolutions, and enable the repository hook.
`rebase.autoStash` is a convenience for small local edits; PR finalization still
requires a clean worktree before rewrite, validation, and push.

For branches protected by signed-commit rules, also configure commit signing in
the maintainer's normal Git identity before amending or pushing:

```bash
git config --global gpg.format ssh
git config --global user.signingkey <path-to-public-signing-key>
git config --global commit.gpgsign true
```

Use the maintainer's actual signing key and verify the result before handoff:

```bash
git log --show-signature -1
gh api "repos/InternationalColorConsortium/iccDEV/commits/$(git rev-parse HEAD)" \
  --jq '.commit.verification | {verified, reason, verified_at}'
```

Do not use a merge commit to synchronize a PR branch. If a branch moved after
local validation, fetch, rebase or reset to the exact remote head, rerun the
changed evidence, and push with an exact lease.

## Example: Rebase and Stack One Commit

Set variables:

```bash
repo=/home/h02332/work/copilot/iccdev-linear-stack
remote=git@github.com:InternationalColorConsortium/iccDEV.git
target=pip-install-iccdev
extra_commit=7fb0b2087e66946173cd49ad3289d435ba13a8e1
build_dir=/tmp/iccdev-linear-stack-build
```

Prepare the clean clone:

```bash
mkdir -p "$(dirname "$repo")"
if [ -d "$repo/.git" ]; then
  cd "$repo"
  git remote set-url origin "$remote"
  git fetch --prune origin master "$target"
else
  git clone "$remote" "$repo"
  cd "$repo"
  git fetch --prune origin master "$target"
fi
git checkout -B "$target" "origin/$target"
# Apply the repository-local config block above in new maintainer clones.
git status --short --branch
```

Rebase the target branch:

```bash
git rebase origin/master
```

If conflicts occur:

```bash
git status --short --branch
git diff --cc
git add <resolved-files>
git -c core.editor=true rebase --continue
```

Stack the extra commit without a merge commit:

```bash
git fetch origin add-icc-connect
git cherry-pick -X theirs "$extra_commit"
```

If conflicts remain after the strategy option, inspect and resolve them
manually:

```bash
git status --short --branch
git diff --cc
git add <resolved-files>
git -c core.editor=true cherry-pick --continue
```

## Review Before Testing

Check the stack and whitespace:

```bash
git status --short --branch
git log --oneline --decorate --graph --boundary "origin/master..HEAD"
git range-diff origin/master "origin/$target" HEAD
git diff --check origin/master..HEAD
```

The expected shape is:

```text
<extra commit>    Refactor: add IccConnect library
<target commit>   ci: tighten XML and package guardrails
<target commit>   feat: add installable iccDEV bindings and MCP tools
<master commit>   origin/master
```

## Local Validation

Use a fresh build directory:

```bash
rm -rf "$build_dir"
cmake -S Build/Cmake -B "$build_dir" -DCMAKE_BUILD_TYPE=Debug -DENABLE_TOOLS=ON
cmake --build "$build_dir" -j"$(nproc)"
"$build_dir/Tools/IccDumpProfile/iccDumpProfile" -v 1 Testing/sRGB_v4_ICC_preference.icc
```

If profile generation rewrites tracked files, restore only those generated
artifacts after checking the tool output:

```bash
git status --short
git restore -- Testing/mcs/Flexo-CMYKOGP/*.icc
git status --short --branch
```

## Push Safely

Fetch and use the exact remote SHA as the force-with-lease value:

```bash
git fetch --prune origin master "$target"
lease=$(git rev-parse "origin/$target")
git push --force-with-lease="refs/heads/$target:$lease" origin "$target"
git fetch origin "$target"
git log --oneline --decorate --graph --boundary "origin/master..origin/$target"
```

If the branch moved after your last review, the lease protects the remote from
being overwritten. Stop, fetch, run `git range-diff` again, and re-test if the
stack changed.

## Troubleshooting

| Symptom | Cause | Action |
|---------|-------|--------|
| Git prompts for an HTTPS username | Remote URL is HTTPS but only SSH auth is configured | `git remote set-url origin git@github.com:InternationalColorConsortium/iccDEV.git` |
| Rebase creates a merge commit | `git pull` or merge was used | Abort, reset the disposable clone, and use `git rebase origin/master` |
| `-X theirs` keeps the wrong side | The command was not a cherry-pick | Remember: in cherry-pick, `theirs` is the picked commit; in other operations, inspect before assuming |
| CMake sees stale generated headers | Reused build directory | Delete the build directory and configure again |
| Profile generation changes tracked `.icc` files | The script rewrote committed examples | Restore generated artifacts after review |
