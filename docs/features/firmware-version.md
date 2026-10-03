# Firmware version (GIT)

The githash module (`make config` → Githash, `CONFIG_MOD_GITHASH`) shows the
git commit the firmware was built from. Since 2026-10-02 it is updated on
every build (commit 5da8741), checked on the watch on 2026-10-03.

## Usage

Menu → **GIT**: 7 characters of the short commit hash, upper case, split
over both lines, e.g. `5FF` / `C303` for commit `5ffc303`. On the 7-segment
display some characters look different (5 looks like S, D like d).

If the last character is **`-`**, tracked files had uncommitted changes when
the firmware was built (e.g. `5DA874-` = commit `5da8741` plus local
changes). Commit, then flash again to get a clean hash.

Compare with `git log --oneline -1` on the computer.

## How it works

- `tools/githash.py` runs on every build (CMake target `githash`) and
  writes `githash.h` into the build directory with the hash from
  `git rev-parse --short=7 HEAD`, plus `-` if `git status --porcelain
  --untracked-files=no` is not empty.
- The header is only rewritten when the value changes, so `githash.c` is
  only recompiled when needed.
- Before, CMake took the hash only when `cmake .` ran, so after new commits
  a plain `make` kept an old hash (the watch showed `C21F2D0` long after).
- Without git or Python the hash is `-------`.

Not wanted (decided 2026-10-02): build date, printing the hash during
`make radio-install`.
