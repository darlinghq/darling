<!-- Copyright (C) 2026 Lubos Dolezel -->

# Launcher host tests

Run the prefix classification and named profile tests without root or a Darling
container:

```sh
cc -std=gnu11 -Wall -Wextra -Werror tests/launcher/prefix-state.c -o /tmp/prefix-state-test
/tmp/prefix-state-test
cc -std=gnu11 -Wall -Wextra -Werror tests/launcher/profile-prefix.c -o /tmp/profile-prefix-test
/tmp/profile-prefix-test
```

The missing-init harness compiles the launcher startup branch with a mocked
process scan and verifies that a live server or inspection error causes no
prefix mutations:

```sh
python3 tests/launcher/test-missing-init.py src/startup/darling.c --run
```

The stale pid file harness compiles the launcher's `findInitProcess()` and checks
that a darlingserver that exited but was not reaped (a zombie) counts as no
server and its pid file is removed:

```sh
python3 tests/launcher/stale-init-pid.py src/startup
```

## Overlay work directory

```sh
cc -std=gnu11 -Wall -Wextra -Werror -D_GNU_SOURCE -Isrc/startup tests/launcher/workdir.c src/startup/launcher-workdir.c -o /tmp/workdir-test
/tmp/workdir-test
```

covers `darling remove-workdir` without root: the work directory is found next to the prefix (also with a trailing
slash, and after the prefix was deleted), a link or a file in its place is refused and never followed, links inside
it are removed as links, directories without permissions of the user's own are removed, and the root step leaves a
`private` directory that is not root's to the user. With the test's own uid standing in for root, the root step removes
only overlayfs's root-only `work` and `index` directories (in an older launcher's work directory of root's, and in a
`private` that holds nothing else), and leaves the contents of any other directory of root's named `<something>.workdir`.

## Modes

```sh
cc -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -Isrc/startup tests/launcher/mode.c src/startup/launcher-mode.c src/startup/launcher-server.c -o /tmp/mode-test
/tmp/mode-test
```

covers how the launcher tells it is privileged (effective uid 0, a secure exec or any capability; privileged
without uid 0 is refused), the mode selection (a privileged launcher ignores `DARLING_NONROOT`/`DARLING_ROOTLESS`), the install
prefix taken from the executable's path in the unprivileged modes only, the user name rules, the filesystem mode tried next when a prefix cannot be assembled without anyone to ask
(overlayfs, then fuse-overlayfs where it runs, then the copy) and the process
tree walk used by the non-root shutdown, and the namespace test that makes an unprivileged launcher refuse a container started in another mode.

Manual checks in an installed Darling (not part of the automated tests):

- `DARLING_ROOTLESS=1 darling shell true` with a non-setuid `darling`, then `darling shutdown`.
- `DARLING_NONROOT=1 darling shell true` likewise; the prefix's `/proc` is a link to `/Volumes/SystemRoot/proc`.
- With the setuid `darling`, `DARLING_NONROOT=1 darling shell true` still runs in the root mode.

For a cold NonRoot bootstrap check, use an unprivileged launcher as an ordinary
user in a disposable Linux VM. Set `DPREFIX` to a fresh prefix before each run.
Full `id` must finish with the caller's name resolved; numeric `id -u` alone
can succeed while per-user bootstrap clients are still waiting. The `/proc`
link check ensures that a privileged launcher did not select another mode.
Run the same check before and after the change, using a fresh prefix each time.

```sh
(
    set -eu
    : "${DPREFIX:?set DPREFIX to a fresh test prefix}"
    test ! -e "$DPREFIX"
    test ! -L "$DPREFIX"
    test "$(id -u)" != 0
    export DPREFIX DARLING_NONROOT=1
    output=$(mktemp)
    trap 'status=$?
          timeout -s KILL 35 darling shutdown </dev/null || status=1
          if [ "$status" -ne 0 ]; then cat "$output" >&2; fi
          rm -f "$output"
          exit "$status"' EXIT
    timeout -s KILL 100 darling shell /usr/bin/id </dev/null >"$output" 2>&1
    test "$(readlink "$DPREFIX/proc")" = /Volumes/SystemRoot/proc
    grep -F "uid=$(id -u)($(id -un)) gid=$(id -g)(" "$output"
)
```

## Default locale

```sh
cc -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -Isrc/startup tests/launcher/locale.c src/startup/launcher-locale.c -o /tmp/locale-test
/tmp/locale-test
```

covers the mapping from `LANGUAGE`, `LC_ALL`, `LC_MESSAGES`, `LC_TIME` and `LANG` to the `AppleLocale` and `AppleLanguages` a new prefix gets in its
`/Library/Preferences/.GlobalPreferences.plist`, and that existing values there are never changed.

## Host paths in the guest

```sh
cc -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -Isrc/startup -Ibuild/src/include tests/launcher/path.c src/startup/launcher-path.c -o build/launcher-path-test
build/launcher-path-test
```

covers how `darling open <file>...` and `darling <program-path>` name a host file in the guest: its real path (relative
paths, `.`/`..` and symbolic links resolved, names kept byte for byte) under `/Volumes/SystemRoot`, `/` as
`/Volumes/SystemRoot` itself, and `ENOENT` for a missing file or a dangling link.
