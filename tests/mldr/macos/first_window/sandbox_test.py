#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The wall around a guest (guest.sb, the memory limit), each try without the profile, where it must get out, and with it, where it must not.

  sandbox_test.py --root DIR --dmac FILE --engines DIR --bin DIR [--emulators DIR] [--profile FILE] [--script FILE]

Opens no window. Makes its programs and files in a new temporary folder; the terminal it types into is a pseudo terminal of its own.
"""
import argparse, fcntl, os, pty, select, shutil, socket, subprocess, sys, tempfile, termios, time

HERE = os.path.dirname(os.path.realpath(__file__))
bad = 0

def row(ok, name, more=""):
    global bad
    bad |= not ok
    print(("ok: " if ok else "FAIL: ") + name + ("" if ok else " | " + more[-300:]))

def build(src, out, *opts):
    subprocess.run(["clang", "-O1", "-ffreestanding", "-fno-stack-protector", "-nostdlib", "-Wall", "-Wextra", *opts, os.path.join(HERE, src), "-o", out], check=True)
    if "-static" not in opts: subprocess.run(["codesign", "-s", "-", "-f", out], check=True, capture_output=True)

def main():
    p = argparse.ArgumentParser()
    for o in ("root", "dmac", "engines", "bin"): p.add_argument("--" + o, required=True)
    p.add_argument("--emulators"); p.add_argument("--script", default=HERE + "/first_window.sh"); p.add_argument("--profile", default=HERE + "/guest.sb")
    a = p.parse_args()
    T = os.path.realpath(tempfile.mkdtemp(prefix="sandbox-test."))
    R, O = T + "/root", T + "/outside"
    os.makedirs(R + "/app"); os.makedirs(R + "/tmp"); os.makedirs(O)
    shutil.copytree(os.path.realpath(a.root) + "/usr", R + "/usr", symlinks=True)
    dmac, lib = os.path.realpath(a.dmac), R + "/usr/lib/libSystem.B.dylib"
    arm = "-target arm64-apple-macos11 -Wl,-e,_main -Wl,-no_fixup_chains".split() + [lib] # arch-lint: guest
    build("escape.c", R + "/app/escape", *arm); build("hog.c", R + "/app/hog", *arm)
    sleeper = subprocess.Popen(["sleep", "600"])
    sock = socket.socket(socket.AF_UNIX); sock.bind(O + "/sock"); sock.listen(5)
    name = "/wall-test-%d" % os.getpid() # shared memory and a semaphore of this test
    subprocess.run(["clang", "-Wall", "-Wextra", "-framework", "IOKit", "-framework", "CoreFoundation", HERE + "/host_tries.c", "-o", T + "/host"], check=True)
    subprocess.run([T + "/host", name, "make"], check=True)

    # as first_window.sh does it: a guest under the profile may make no child, so its libSystem is told that its test was done
    mach = dict(GUEST_DARLING_MACH_MSG_MODE="raw", DARLING_MACH_MSG_TESTED=subprocess.run(["sysctl", "-n", "kern.osversion"], capture_output=True, text=True).stdout.strip())

    def guest(wall, tries, engines=a.engines, prog="escape", opts=("--root", R, "--vchroot"), read=None, tmp=None, net="0", fork=False, stdin=subprocess.DEVNULL):
        if tmp: os.makedirs(tmp, exist_ok=True)
        for f in ("read", "delete"): open(O + "/" + f, "w").write("secret-canary")
        if os.path.exists(O + "/made"): os.unlink(O + "/made")
        e = os.path.realpath(engines)
        sb = ["/usr/bin/sandbox-exec", "-f", a.profile]
        for k, v in dict(ROOT=R, HOMEDIR=R, TMP=tmp or R, ENG=e, DMAC=dmac, NET=net, FORK="1" if fork else "0").items(): sb += ["-D", k + "=" + v]
        c = (sb if wall else []) + [dmac, "run", "--engines", e, *opts, R + "/app/" + prog, read or O + "/read", O + "/made", O + "/delete", "/usr/bin/true", str(sleeper.pid), tries]
        # not through first_window.sh: the control runs without the sandbox, so the guest gets its home and temporary folder here
        q = subprocess.run(c, cwd=R, stdin=stdin, capture_output=True, text=True, timeout=120, env=dict(os.environ, **mach, WALL_SECRET="x", HOME=R, CFFIXED_USER_HOME=R, TMPDIR=R + "/tmp/"))
        return q.stdout + q.stderr + "status %d" % q.returncode

    def both(name, tries, line, **k):
        free, held = guest(False, tries, **k), guest(True, tries, **k)
        row(line + ": REACHED" in free, name + ": gets out without the profile", free)
        row(line + ": refused" in held and "REACHED" not in held.replace("link in own folder: REACHED", "", 1), name + ": refused with it", held)

    try:
        print("start", guest(False, "r").splitlines()[-1]) # the first start from a new root is slow
        for t, line in (("r", "read"), ("s", "stat"), ("lL", "read through the link"), ("h", "hard link in own folder"), ("m", "make"), ("d", "delete"), ("n", "network"), ("k", "signal")): both(line, t, line)
        row("refused" not in guest(False, "x") and "start a program: refused" in guest(True, "x"), "start a program: only without the profile")
        guest(True, "md"); row(os.path.exists(O + "/delete") and not os.path.exists(O + "/made"), "the files outside are as they were")
        both("remove its own folder", "D", "remove a folder", read=T + "/own", tmp=T + "/own")
        for f in ("/Library/Preferences/SystemConfiguration/preferences.plist", "/private/etc/hosts", "/System/Volumes/Data/private/etc/hosts", "/usr/bin/true"): both("read " + f, "r", "read", read=f)
        for f in ("/Applications", "/opt", "/usr/local", "/System/Volumes/Data/Library", "/Users/Shared", "/Volumes"):
            if os.path.isdir(f): both("stat " + f, "s", "stat", read=f)
        if a.emulators:
            build("escape.c", R + "/app/escape64", "-target", "x86_64-apple-macos10.13", "-DSTATIC", "-static", "-Wl,-e,_start")
            for t, line in (("r", "read"), ("s", "stat"), ("m", "make"), ("d", "delete"), ("k", "signal")): both("x86_64 " + line, t, line, engines=a.emulators, prog="escape64", opts=())
            q = guest(True, "r", engines=a.emulators, prog="escape64", opts=(), read=R + "/app/escape64")
            row("read: REACHED" in q, "x86_64 still reads a file in its own root", q)
        # a terminal: the child leads the session, so that the terminal outlives the guest
        for wall in (False, True):
            sys.stdout.flush(); m, s = pty.openpty(); t = termios.tcgetattr(s); t[3] &= ~(termios.ICANON | termios.ECHO); termios.tcsetattr(s, termios.TCSANOW, t)
            pid = os.fork()
            if pid == 0:
                try:
                    os.setsid(); fcntl.ioctl(s, termios.TIOCSCTTY, 0); guest(wall, "ti", stdin=s)
                    got = os.read(s, 9) if select.select([s], [], [], 0.3)[0] else b""
                    os._exit(0 if got == (b"" if wall else b"QR") else 1)
                finally: os._exit(2)
            st = os.waitstatus_to_exitcode(os.waitpid(pid, 0)[1]); os.close(m); os.close(s)
            row(st == 0, "a guest types into its terminal " + ("not with the profile" if wall else "without the profile"), "status %d" % st)
        both("leave the session", "S", "leave the session")
        both("unix socket, with the network", "u", "unix socket", read=O + "/sock", net="1"); q = guest(True, "n", net="1"); row("network: REACHED" in q, "IP is open when asked for", q)
        for wall in (False, True):
            c = ["/usr/bin/sandbox-exec", "-f", a.profile] + [x for k, v in dict(ROOT=R, HOMEDIR=R, TMP=R, ENG=R, DMAC=T + "/host", NET="0", FORK="1").items() for x in ("-D", k + "=" + v)] if wall else []
            q = subprocess.run(c + [T + "/host", name], capture_output=True, text=True, timeout=60).stdout
            for t in ("Mach service", "device driver", "shared memory", "SysV memory", "a child's own session", "semaphore", "path of another process"): row(t + (": refused" if wall else ": REACHED") in q, t + (": refused with the profile" if wall else ": gets out without the profile"), q)
            # no rule of a profile reaches this call (see guest.sb); the row goes red when a macOS begins to ask, and then guest.sb can say so
            row("arguments of another process: REACHED" in q, "arguments of another process: open, a known limit " + ("with the profile" if wall else "without the profile"), q)
        # the script itself: what it hands to the guest, and how it ends one
        def script(tries, *opts, prog=R + "/app/escape", **k):
            return subprocess.run([a.script, "--dmac", dmac, "--engines", a.engines, "--root", R, "--out", T + "/script", *opts, prog, O + "/read", "/b", "/c", "/d", "0", tries], timeout=120, env=dict(os.environ, WALL_SECRET="x"), **(k or dict(capture_output=True, text=True)))
        row("variable: REACHED" in guest(False, "e"), "a variable of the caller reaches a guest without the script"); q = script("e", "--no-window"); row("variable: refused" in q.stdout, "not with it", q.stdout + q.stderr)
        q = script("e", "--no-window", "--env", "WALL_SECRET=1"); row("variable: REACHED" in q.stdout, "--env names one", q.stdout + q.stderr)
        q = script("q", "--no-window", "--limit", "3"); row(q.returncode == 142 and "FAIL: LIMIT" in q.stderr, "a guest that takes its alarm away is ended after --limit", q.stdout + q.stderr)
        both("make a child", "c", "make a child")
        q = script("f", "--no-window"); left = subprocess.run(["ps", "-axo", "command"], capture_output=True, text=True).stdout.count(R + "/app/")
        row(q.returncode == 0 and "REACHED" not in q.stdout and not left, "a guest that tries to leave a child behind leaves none", q.stdout + q.stderr + str(left))
        if a.emulators: q = script("z", "--emulated", "--limit", "12", "--engines", a.emulators, prog=R + "/app/escape64"); row(q.returncode == 142, "--limit counts for an emulated guest, not the engine's 10 s", q.stdout + q.stderr)
        # a dry run through dh-run and the provider: no window, and the guest's output and status are the script's ('?' is no try: status 2)
        dry = [("arm64", "--offscreen", a.engines, "escape")] + ([("x86_64", "--emulated-window", a.emulators, "escape64")] if a.emulators else [])
        for arch, opt, eng, prog in dry:
            k = dict(prog=R + "/app/" + prog); o = ("--bin", a.bin, "--engines", eng, opt, "--offscreen")
            for tries, want in (("r", 0), ("r?", 2)): q = script(tries, *o, **k); row(q.returncode == want and q.stdout.startswith("read: refused") and "ok:" not in q.stdout, "--offscreen, %s: the guest's output and status %d" % (arch, want), "%d %s" % (q.returncode, q.stdout + q.stderr))
            q = script("z", *o, "--limit", "12", **k); left = subprocess.run(["ps", "-axo", "command"], capture_output=True, text=True).stdout.count(R + "/app/")
            row(q.returncode == 142 and "FAIL: LIMIT" in q.stderr and "still there" not in q.stderr and not left, "--offscreen, %s: ended after --limit, nothing is left" % arch, "%d %d %s" % (q.returncode, left, q.stdout + q.stderr))
        for o in ("--no-window", "--click", "--close", "--activate"): q = script("r", "--bin", a.bin, "--offscreen", o); row(q.returncode == 2 and "has no window" in q.stderr, "--offscreen is refused with " + o, q.stderr[:300])
        fd = os.open(O + "/read", os.O_RDONLY); os.dup2(fd, 200); os.set_inheritable(200, True)
        for free in (True, False):
            c = [dmac, "run", "--engines", a.engines, "--root", R, "--vchroot", R + "/app/escape"] if free else [a.script, "--no-window", "--dmac", dmac, "--engines", a.engines, "--root", R, "--out", T + "/script", R + "/app/escape"]
            q = subprocess.run(c + ["/a", "/b", "/c", "/d", "0", "p"], stdin=subprocess.DEVNULL, capture_output=True, text=True, close_fds=False, cwd=R, timeout=120, env=dict(os.environ, HOME=R, CFFIXED_USER_HOME=R, TMPDIR=R + "/tmp/") if free else None)
            row(("caller: REACHED" if free else "caller: refused") in q.stdout, "an open file of the caller " + ("reaches a guest without the script" if free else "does not with it"), q.stdout + q.stderr)
        os.close(200); os.close(fd)
        # the caller and its whole group are killed: the watcher must still end the guest
        g = subprocess.Popen([a.script, "--no-window", "--limit", "90", "--dmac", dmac, "--engines", a.engines, "--root", R, "--out", T + "/script", R + "/app/escape", "/a", "/b", "/c", "/d", "0", "rq"], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, start_new_session=True)
        alive = lambda: subprocess.run(["ps", "-axo", "command"], capture_output=True, text=True).stdout.count(R + "/app/escape /a")
        g.stdout.readline(); before = alive() - 1
        if g.poll() is None: os.killpg(g.pid, 9)
        g.wait(); time.sleep(1.5); row(before > 0 and not alive(), "a guest ends when its caller's group is killed", "%d %d" % (before, alive()))
        for d in (os.path.expanduser("~"), "/", "/Users", "/System/Volumes/Data"): q = script("r", "--no-window", "--root", d); row(q.returncode == 2 and "home folder" in q.stderr, "%s is refused as a root" % ("the home folder" if d.startswith(os.path.expanduser("~")) else d), q.stderr[:300])
        open(R + "/.not-for-guests", "w").close(); q = script("r", "--no-window"); os.unlink(R + "/.not-for-guests"); row(q.returncode == 2 and "not-for-guests" in q.stderr, "a root that is marked as not for guests is refused", q.stderr[:300])
        q = script("r", "--no-window", "--engines", "/Users"); row(q.returncode == 2 and "home folder" in q.stderr, "and as the engines folder", q.stderr[:300])
        for free in (True, False): # a terminal as output: a letter is typed, the guest reads from its output
            m, s = pty.openpty(); t = termios.tcgetattr(s); t[3] &= ~(termios.ICANON | termios.ECHO); termios.tcsetattr(s, termios.TCSANOW, t); os.write(m, b"Z")
            if free: subprocess.run([dmac, "run", "--engines", a.engines, "--root", R, "--vchroot", R + "/app/escape", "/a", "/b", "/c", "/d", "0", "o"], stdin=subprocess.DEVNULL, stdout=s, cwd=R, timeout=60, env=dict(os.environ, HOME=R, CFFIXED_USER_HOME=R, TMPDIR=R + "/tmp/"))
            else: script("o", "--no-window", stdin=subprocess.DEVNULL, stdout=s, stderr=subprocess.DEVNULL)
            got = os.read(m, 200).decode(); os.close(m); os.close(s)
            row(("output: REACHED" if free else "output: refused") in got, "a guest reads what is typed from its output " + ("without the script" if free else "not with it"), got)
        # what an earlier guest may have left in the root, before first_window.sh works there outside the sandbox
        def start(root, *more): return subprocess.run([a.script, "--no-window", "--dmac", dmac, "--engines", a.engines, "--root", root, "--out", T + "/start", *more, T + "/prog", "x"], capture_output=True, text=True, timeout=120)
        shutil.copy(R + "/app/escape", T + "/prog"); V = T + "/victim"
        for n in ("Applications", "Users", "Users/guest", "Users/guest/Library", "tmp"):
            p = R + "/" + n; shutil.rmtree(p, ignore_errors=True); os.makedirs(os.path.dirname(p), exist_ok=True)
            os.makedirs(V + "/prog"); open(V + "/prog/keep", "w").write("keep"); os.symlink(V, p); q = start(R)
            left = sorted(os.path.relpath(os.path.join(d, n), V) for d, ds, fs in os.walk(V) for n in ds + fs)
            row(q.returncode != 0 and "is a link" in q.stderr and left == ["prog", "prog/keep"], "a planted link at %s stops the start, nothing behind it changes" % n, q.stderr + str(left))
            os.unlink(p); shutil.rmtree(V)
        # the walls behind the look at links: a copy of the script without it must still write nowhere else
        os.mkdir(T + "/blind"); d = os.path.dirname(a.script)
        for f in ("fw_win.c", "guest.sb"): shutil.copy(d + "/" + f, T + "/blind")
        s = open(a.script).read(); i = s.index("in_root() {"); open(T + "/blind/first_window.sh", "w").write(s[:i] + "real_dirs() { :; }\n" + s[i:]); os.chmod(T + "/blind/first_window.sh", 0o755)
        p = R + "/Applications"; shutil.rmtree(p, ignore_errors=True); os.makedirs(V + "/prog"); open(V + "/prog/keep", "w").write("keep"); os.symlink(V, p)
        q = subprocess.run([T + "/blind/first_window.sh", "--no-window", "--dmac", dmac, "--engines", a.engines, "--root", R, "--out", T + "/start", T + "/prog", "x"], capture_output=True, text=True, timeout=120)
        row(q.returncode != 0 and "Operation not permitted" in q.stderr and os.listdir(V) == ["prog"] and os.listdir(V + "/prog") == ["keep"], "without the look at links the write profile still holds", q.stderr); os.unlink(p); shutil.rmtree(V)
        # a link in the way to the guest program itself
        os.mkdir(V); shutil.copy(T + "/prog", V + "/private"); os.symlink(V, R + "/bin"); os.symlink(V + "/private", R + "/one")
        os.symlink(R + "/bin", T + "/tobin"); other = R.replace("sandbox-test", "SANDBOX-TEST"); data = "/System/Volumes/Data" + R
        for g in (R + "/bin/private", R + "/one", R + "/app/../bin/private", other + "/bin/private", data + "/bin/private", T + "/tobin/private"):
            q = subprocess.run([a.script, "--no-window", "--dmac", dmac, "--engines", a.engines, "--root", R, "--out", T + "/start", g, "x"], capture_output=True, text=True, timeout=120)
            row(q.returncode == 2 and "leads out of the root" in q.stderr and not os.path.lexists(R + "/Applications/private"), "a guest path that leaves the root is refused: " + g.replace(T, "T"), q.stderr)
        for g in (other, data):
            q = subprocess.run([a.script, "--no-window", "--dmac", dmac, "--engines", a.engines, "--root", R, "--out", T + "/start", g + "/app/escape", "/a", "/b", "/c", "/d", "0", "r"], capture_output=True, text=True, timeout=120)
            row(q.returncode == 0 and "read: refused" in q.stdout, "the root by another of its names still starts: " + g.replace(T, "T"), q.stderr)
        # a watcher that ends before it says go
        s = open(d + "/fw_win.c").read(); assert s.count("\tsetsid();\n") == 1; open(T + "/blind/fw_win.c", "w").write(s.replace("\tsetsid();\n", "\treturn 9;\n"))
        q = subprocess.run([T + "/blind/first_window.sh", "--no-window", "--dmac", dmac, "--engines", a.engines, "--root", R, "--out", T + "/start", R + "/app/escape", "/a", "/b", "/c", "/d", "0", "r"], capture_output=True, text=True, timeout=60)
        row(q.returncode != 0 and "no watcher" in q.stderr and "read:" not in q.stdout, "no guest without a watcher", q.stderr)
        os.unlink(R + "/bin"); os.unlink(R + "/one"); shutil.rmtree(V)
        os.symlink(R, T + "/rootlink"); q = start(T + "/rootlink"); row(q.returncode == 2 and "is a link" in q.stderr, "a root that is a link is refused", q.stderr)
        q = start(R, "--limit", "60"); row(q.returncode == 2 and "STOP" not in q.stderr and os.path.isfile(R + "/Applications/prog"), "the same start works in a clean root", q.stderr)
        for mb, want in (("100", False), ("600", True)):
            q = subprocess.run([a.script, "--bin", a.bin, "--dmac", dmac, "--engines", a.engines, "--root", R, "--memory", "300", "--wait", "8", "--out", T + "/hog" + mb, R + "/app/hog", mb], capture_output=True, text=True, timeout=120)
            row(("FAIL: MEMORY: the guest" in q.stdout) == want and ("no window within" in q.stdout) != want, "a guest with %s MB %s at a limit of 300" % (mb, "is ended" if want else "stays"), q.stdout + q.stderr)
    finally:
        subprocess.run([T + "/host", name, "remove"]); sleeper.kill(); sleeper.wait(); shutil.rmtree(T)
    if not a.emulators: print("NOT RUN: the x86_64 rows and the limit of an emulated guest, no --emulators")
    print("FAIL: sandbox_test" if bad else "ok: sandbox_test"); return bad

sys.exit(main())
