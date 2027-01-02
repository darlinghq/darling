# first_window: one guest with a real window

`first_window.sh [OPTIONS] GUEST` starts dh-run, the host provider and one arm64 guest, waits for its window, and can take a picture,
click, close it and check the guest's status. `make_root.sh` makes a fresh root and prints the hash of every library in it.

- `--no-window` starts a guest without dh-run and provider, in the same sandbox; its output and status are the script's. Start guests through
  one of the two ways: a guest started directly with dmac has the user's real home folder.
- `--offscreen` is a dry run: the provider draws, nothing comes on the screen, and the guest's output and status are the script's.
- `--emulated` (no window) and `--emulated-window` start a small x86_64, i386 or ppc program of our own that lies in the root. Add `--vchroot` to pass `--root` and `--vchroot` to `dmac` when the engine maps guest paths into the root.
- The first start from a fresh root takes 10 to 60 s (measured), the next one from the same root about 2 s. The guest waits in `fcntl`
  while dyld registers the code signature of each new library; that macOS checks the new files there is our reading. The script prints the seconds.
- Two things keep the guest away from the user's files. `--vchroot` maps the paths of calls that go through the guest's libSystem; it is
  a compatibility layer. `guest.sb`, a macOS sandbox profile around dmac and the guest, is what holds: it also refuses direct system calls
  and a folder swapped for a link. The guest reads and writes the run's own folders, reads the engines and the Mac's system libraries
  (`/usr/lib`, `/System/Library`), and learns the names of the folders above its own. Nothing else: no terminal, no network, no other
  programs, no signals to others, no Mach services of the Mac.
- The host provider and dh-run stand outside the sandbox, so what the provider accepts from a guest is part of the wall.
- The guest gets a short list of variables and nothing of the caller's environment (`--env` adds one), no open files but input, output and
  errors, and with `--no-window` pipes for these. It runs in a session of its own, without a terminal, and can neither leave it nor make a
  child. A watcher in another session ends it above the limits for memory and time, and when the script is gone; the guest starts only when
  the watcher is there. Ctrl-C ends the script, and the script ends the session.
- The guest's libSystem normally tries the layout of Mach messages in a child. `first_window.sh` lets a program that does nothing try it once for
  each libSystem and build of macOS, notes that in the engines folder, and tells the guest with two variables that it was done.
  This one start may make a child. It uses the root's own libSystem, which an earlier guest could have changed, but the same sandbox, session
  and limits hold for it.
- An earlier guest could write in its root. The script stops when a folder it needs there is a link, and does its own work in the root under a
  profile that lets it write nowhere else. A path to the
  guest that leads out of the root over a link is refused. Two starts in one root at the same time are not tested.
- With `--network` only IP is open, no unix socket; names of hosts are looked up through one, so a guest finds none. Apple events are
  refused by the profile but have no row in the test.
- Known limit: a guest can read the arguments of any process of the same user, and the environment where macOS gives it, by a direct
  `sysctl(KERN_PROCARGS2)`; macOS 26.1 asks no profile rule about that call. The guest's libSystem may refuse it, a direct call passes. So
  do not start a guest while a secret stands in the arguments or environment of a running program.
- `escape.c` tries all this by direct system calls. Without the profile the tries reach the outside, with it they are refused.
  It is a guard against mistakes of harmless programs, tested with these tries; do not run hostile programs in it.
- `sandbox_test.py` is the test of this wall and of the memory limit (`--memory`), `sandbox_probes.py` plants defects in `guest.sb` and
  expects the test to fail. Both open no window and need a root with a libSystem that knows `--vchroot`, dmac, the engines, dh-run and dh-provider.
- On a Mac in use, do not use `--click`, and `--close` was not checked for this: a click in a window makes the provider the active program.
