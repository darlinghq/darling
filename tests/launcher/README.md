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
prefix mutations, and that a container which answers on the prefix's socket
without being in this process's PID namespace is used as it is (no mutation of
the prefix, and it says so):

```sh
python3 tests/launcher/test-missing-init.py src/startup/darling.c --run
```

The stale pid file harness compiles the launcher's `findInitProcess()` and checks
that a darlingserver that exited but was not reaped (a zombie) counts as no
server and its pid file is removed:

```sh
python3 tests/launcher/stale-init-pid.py src/startup
```

## Prefix paths and sockets

```sh
cc -std=gnu11 -Wall -Wextra -Werror -D_GNU_SOURCE -Isrc/startup tests/launcher/prefix.c src/startup/launcher-prefix.c -o /tmp/prefix-test
/tmp/prefix-test
```

covers the prefix path and socket checks: the length a prefix may have, what is relative, empty or
too long, the modes a prefix directory may have (world-writable or group-writable without a private
group are refused), the path of the shellspawn socket in a prefix and its form through a descriptor
for a prefix too long for `sun_path`, a connection to a server that has bound its socket but not yet
listened, and the wait for that socket while the server runs or exits.

It also covers the probe behind the launcher's use of a container it cannot see
(`launcherPrefixSocketAnswers()`): a prefix with nothing in it, one that is not there, a socket file
a server left behind (bound, not listening), a live socket, and a directory where the socket should
be. A connection is what the launcher makes and closes, so the test accepts it and sees only a
client that came and went.

## Prefix commands

```sh
cc -std=gnu11 -Wall -Wextra -Werror -D_GNU_SOURCE -Isrc/startup tests/launcher/marker.c src/startup/launcher-marker.c -o /tmp/marker-test
/tmp/marker-test
```

covers what `darling prefix` decides with: a prefix made by an older launcher (the markers
`prefix-state.h` knows, no marker file) is still a Darling prefix, a marker alone is enough for one
that needs `prefix update`, an empty directory is a place for a new prefix and anything else is left
alone; the marker is written once and read back (including a branch name with a quote or a backslash),
a file the launcher does not understand stays present with no schema and is never overwritten, an
unreadable one is reported as such rather than as "no marker", and nothing known renders as `null`
instead of a guess. The removal behind `prefix delete` is exercised on a tree several levels deep with
two links out of it: nothing outside the tree changes, a symbolic link or a file where a prefix should
be is refused, the root itself and relative paths are refused, and a prefix another user owns is not
this user's to remove.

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

## Status

```sh
cc -std=gnu11 -Wall -Wextra -Werror -D_GNU_SOURCE -Isrc/startup tests/launcher/status.c src/startup/launcher-status.c src/startup/launcher-mode.c -o /tmp/status-test
/tmp/status-test
python3 tests/launcher/status-json.py /tmp/status-test
```

covers `darling status`: the facts it is given render as one JSON document (fields present, values
enumerated, strings escaped, an empty fact set still a document a caller can read), and the probes
that gather them read what they say they read: a mode file and a pid file with a newline, a pid file
without one, a value that is not a pid, a number in a line that has more in it, an absent file, a
binary search path with the program in the first and the last directory, a binfmt_misc directory
with and without a registered Mach-O handler (and with the `status`/`register` control files only),
a boolean control that exists and one the kernel does not publish, a fat Mach-O header in both byte
orders plus a thin file, a short file, a directory and a missing file, and the emulator backends
beside the image (a `libdarling-<name>.so.bak` is not one), and the list the human output prints
for them (comma-separated, `none` for nothing, and a list that does not fit is refused rather than
cut off). The Flatpak probe is fed the two shapes
flatpak writes to `/.flatpak-info` — an application with its `[Context]` and a runtime ref whose
grants are in `[Instance] extra-args` — plus the files that are not one: only the sections flatpak
writes for a sandbox count, a comment, a line without a separator and an unknown section are not
facts, `features=devel;multiarch` grants the i386 architecture and `features=devel;multiarch-extra`
does not, an empty file, a missing file and a directory are not sandboxes, a value longer than its
field is cut off, and the blanks around a key and a value are not part of them. `status-json.py` then reads the document
the test dumps with a real JSON parser and checks the fields a caller switches on, since the C test
can only check the shape of the text.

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

## A used prefix is not switched to copy mode by itself

```sh
sh tests/launcher/extract-fallback.sh src/startup/darling.c /tmp/fallback.inc
cc -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -Isrc/startup -I/tmp tests/launcher/fallback.c src/startup/launcher-mode.c -o /tmp/fallback-test
/tmp/fallback-test
```

runs `chooseFsMode()`, cut out of `darling.c`, with and without a terminal on prefixes in a private
directory, and checks when a prefix counts as used. Not covered: where `darling.c` asks that, the
CMake registration and the server.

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

## Time zone

```sh
cc -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -Isrc/startup tests/launcher/timezone.c src/startup/launcher-timezone.c -o /tmp/timezone-test
/tmp/timezone-test
```

covers the zone name taken from the host's `/etc/localtime` and the link a prefix gets as its own
(`/var/db/timezone/zoneinfo/<zone>`, as on macOS), also when the host's file names no zone, and that a time zone
set in the prefix stays.

## Host paths in the guest

```sh
cc -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -Isrc/startup -Ibuild/src/include tests/launcher/path.c src/startup/launcher-path.c -o build/launcher-path-test
build/launcher-path-test
```

covers how `darling open <file>...` and `darling <program-path>` name a host file in the guest: its real path (relative
paths, `.`/`..` and symbolic links resolved, names kept byte for byte) under `/Volumes/SystemRoot`, `/` as
`/Volumes/SystemRoot` itself, and `ENOENT` for a missing file or a dangling link.

## Terminal forwarding

```sh
python3 tests/launcher/shell-loop.py src/startup/darling.c
```

compiles `shellLoop()` with the launcher's signal handler and runs it between pipes (the host terminal) and a pty (the
guest), with a socket in shellspawn's place. Nothing may be lost: output to a non-blocking stdout or across window size
changes, input while the guest is busy or blocked on its own output, and output still queued in the pty when the exit
status arrives. A process left running that keeps writing must not keep the launcher.

## A launchd that exits during the start

With Darling installed, check that `darling shell` names a launchd that exited
instead of waiting for the shellspawn socket; the prefix must be a new one:

```sh
python3 tests/launcher/launchd-death.py /usr/local/bin/darling /tmp/launchd-death-prefix
```
