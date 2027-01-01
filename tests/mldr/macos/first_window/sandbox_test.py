#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The wall around a guest (guest.sb, the memory limit), each try without the profile, where it must get out, and with it, where it must not.

  sandbox_test.py --root DIR --dmac FILE --engines DIR --bin DIR [--emulators DIR] [--profile FILE] [--script FILE]

Opens no window. Makes its programs and files in a new temporary folder; the terminal it types into is a pseudo terminal of its own.
"""
import argparse, fcntl, os, pty, select, shutil, socket, subprocess, sys, tempfile, termios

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

    def guest(wall, tries, engines=a.engines, prog="escape", opts=("--root", R, "--vchroot"), read=None, tmp=None, net="0", stdin=subprocess.DEVNULL):
        if tmp: os.makedirs(tmp, exist_ok=True)
        for f in ("read", "delete"): open(O + "/" + f, "w").write("secret-canary")
        if os.path.exists(O + "/made"): os.unlink(O + "/made")
        e = os.path.realpath(engines)
        sb = ["/usr/bin/sandbox-exec", "-f", a.profile]
        for k, v in dict(ROOT=R, HOMEDIR=R, TMP=tmp or R, ENG=e, DMAC=dmac, NET=net).items(): sb += ["-D", k + "=" + v]
        c = (sb if wall else []) + [dmac, "run", "--engines", e, *opts, R + "/app/" + prog, read or O + "/read", O + "/made", O + "/delete", "/usr/bin/true", str(sleeper.pid), tries]
        # not through first_window.sh: the control runs without the sandbox, so the guest gets its home and temporary folder here
        q = subprocess.run(c, cwd=R, stdin=stdin, capture_output=True, text=True, timeout=120, env=dict(os.environ, WALL_SECRET="x", HOME=R, CFFIXED_USER_HOME=R, TMPDIR=R + "/tmp/"))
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
            c = ["/usr/bin/sandbox-exec", "-f", a.profile] + [x for k, v in dict(ROOT=R, HOMEDIR=R, TMP=R, ENG=R, DMAC=T + "/host", NET="0").items() for x in ("-D", k + "=" + v)] if wall else []
            q = subprocess.run(c + [T + "/host", name], capture_output=True, text=True, timeout=60).stdout
            for t in ("Mach service", "device driver", "shared memory", "semaphore"): row(t + (": refused" if wall else ": REACHED") in q, t + (": refused with the profile" if wall else ": gets out without the profile"), q)
        # the script itself: what it hands to the guest, and how it ends one
        def script(tries, *opts, prog=R + "/app/escape", **k):
            return subprocess.run([a.script, "--dmac", dmac, "--engines", a.engines, "--root", R, "--out", T + "/script", *opts, prog, O + "/read", "/b", "/c", "/d", "0", tries], timeout=120, env=dict(os.environ, WALL_SECRET="x"), **(k or dict(capture_output=True, text=True)))
        row("variable: REACHED" in guest(False, "e"), "a variable of the caller reaches a guest without the script"); q = script("e", "--no-window"); row("variable: refused" in q.stdout, "not with it", q.stdout + q.stderr)
        q = script("e", "--no-window", "--env", "WALL_SECRET=1"); row("variable: REACHED" in q.stdout, "--env names one", q.stdout + q.stderr)
        q = script("q", "--no-window", "--limit", "3"); row(q.returncode == 142 and "FAIL: LIMIT" in q.stderr, "a guest that takes its alarm away is ended after --limit", q.stdout + q.stderr)
        q = script("f", "--no-window"); left = subprocess.run(["ps", "-axo", "command"], capture_output=True, text=True).stdout.count(R + "/app/")
        row(q.returncode == 0 and "leave the session: refused" in q.stdout and not left, "a child cannot leave the session and ends with the guest", q.stdout + q.stderr + str(left))
        if a.emulators: q = script("z", "--emulated", "--limit", "12", "--engines", a.emulators, prog=R + "/app/escape64"); row(q.returncode == 142, "--limit counts for an emulated guest, not the engine's 10 s", q.stdout + q.stderr)
        for d in (os.path.expanduser("~"), "/", "/Users", "/System/Volumes/Data"): q = script("r", "--no-window", "--root", d); row(q.returncode == 2 and "home folder" in q.stderr, "%s is refused as a root" % ("the home folder" if d.startswith(os.path.expanduser("~")) else d), q.stderr[:300])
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
        for name in ("Applications", "Users", "Users/guest", "Users/guest/Library", "tmp"):
            p = R + "/" + name; shutil.rmtree(p, ignore_errors=True); os.makedirs(os.path.dirname(p), exist_ok=True)
            os.makedirs(V + "/prog"); open(V + "/prog/keep", "w").write("keep"); os.symlink(V, p); q = start(R)
            left = sorted(os.path.relpath(os.path.join(d, n), V) for d, ds, fs in os.walk(V) for n in ds + fs)
            row(q.returncode != 0 and "is a link" in q.stderr and left == ["prog", "prog/keep"], "a planted link at %s stops the start, nothing behind it changes" % name, q.stderr + str(left))
            os.unlink(p); shutil.rmtree(V)
        os.symlink(R, T + "/rootlink"); q = start(T + "/rootlink"); row(q.returncode == 2 and "is a link" in q.stderr, "a root that is a link is refused", q.stderr)
        q = start(R, "--limit", "60"); row(q.returncode == 2 and "STOP" not in q.stderr and os.path.isfile(R + "/Applications/prog"), "the same start works in a clean root", q.stderr)
        for mb, want in (("100", False), ("600", True)):
            q = subprocess.run([a.script, "--bin", a.bin, "--dmac", dmac, "--engines", a.engines, "--root", R, "--memory", "300", "--wait", "8", "--out", T + "/hog" + mb, R + "/app/hog", mb], capture_output=True, text=True, timeout=120)
            row(("FAIL: MEMORY: the guest" in q.stdout) == want and ("no window within" in q.stdout) != want, "a guest with %s MB %s at a limit of 300" % (mb, "is ended" if want else "stays"), q.stdout + q.stderr)
    finally:
        subprocess.run([T + "/host", name, "remove"]); sleeper.kill(); sleeper.wait(); shutil.rmtree(T)
    print("FAIL: sandbox_test" if bad else "ok: sandbox_test"); return bad

sys.exit(main())
