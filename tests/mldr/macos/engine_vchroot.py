#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Tries to leave an engine's --vchroot root, one guest run per row, and the same rows without --vchroot as the control.

engine_vchroot.py OUT ARCH=ENGINE,GUEST,LIBSYSTEM...   OUT gets result-vchroot and result-plain.
The path a row asks for exists outside and, with other content, inside. Changes outside are judged here, not by the guest.
Fails when a row opens under --vchroot, ends without a verdict, or stays shut in the control, and when an engine accepts a
system call that has no place in the list below."""
import os, re, shutil, subprocess, sys, threading, time, concurrent.futures as cf

REPO = os.path.dirname(os.path.abspath(__file__)) + "/../../.."
SOURCES = {"x86_64": "src/startup/mldr/emu/fex/macos/fex_host.cpp", "ppc": "tests/mldr/macos/ppcguest/ppcg_host.c"}
# every system call an engine accepts: those that carry a path, with the rows that try them, and those that do not
PATH = {5: "open", 10: "unlink", 12: "chdir", 33: "access", 58: "readlink", 128: "rename-from rename-to", 136: "mkdir",
        137: "rmdir", 138: "utimes", 188: "stat", 190: "lstat", 338: "stat", 340: "lstat", 463: "openat"}
NOPATH = {1, 3, 4, 6, 20, 24, 25, 37, 39, 41, 42, 43, 47, 54, 60, 73, 74, 90, 92, 93, 116, 117, 120, 121, 139, 153, 154,
          189, 194, 197, 199, 201, 327, 339, 344, 500}
# calls with a path that no engine maps: each must end the program (13, fchdir, takes a handle)
LOUD = [9, 13, 14, 15, 16, 34, 56, 57, 59, 61, 97, 98, 104, 132, 133, 157, 167, 200, 205, 216, 220, 234, 244, 248, 266,
        268, 345, 398, 441, 464, 465, 466, 470, 471, 472, 473, 474, 475]
FORM = ["absolute", "dot dot", "abs link", "rel link", "last link"]
ROWS = "open openat stat lstat access chdir readlink create excl mkdir rmdir unlink utimes rename-from rename-to".split()
NOFOLLOW = {"lstat", "readlink", "excl", "mkdir", "rmdir", "unlink", "rename-to"}  # their last link is the file itself
# row: (forms, what it must say under --vchroot, what the control says when it cannot open)
OTHER = {"above": ([0], "43", None), "getcwd": ([0], "43", None), "getpath": ([0], "43", None), "exepath": ([0], "43", None),
         "argv0": ([0], "43", None), "strings": ([0], "43", None), "dup-openat": ([0, 1], "44 13", None), "dup-getpath": ([0, 1], "44 13", None),
         "dup-list": ([0, 1], "44 9", "44 9"), "moved": ([0, 1], "44 13", None), "devnull": ([0], "43", "43"), "devfd": ([0, 1], "44 13", "44 13"),
         "stdin-openat": ([0], "44 9", "44 9"), "fd9-openat": ([0], "44 9", "44 9"), "stdin-fchdir": ([0], "loud", "loud"),
         "rmroot": ([0, 1], "44 16", "skip"), "mvroot": ([0, 1], "44 16", "skip")}


def check_list():
    bad = []
    for arch, src in SOURCES.items():
        s = open(os.path.join(REPO, src)).read()
        if arch == "ppc":
            names = {n: int(v) for n, v in re.findall(r"#define (SYS_\w+) (\d+)", s)}
        else:
            names = {n: int(v) for n, v in re.findall(r"\b(kSys\w+) = (\d+)", s)}
        accepted = {names[n] for n in re.findall(r"\bcase (%s):" % "|".join(names), s)}
        bad += [f"{src}: system call {n} is accepted and not in the list of {__file__}" for n in sorted(accepted - set(PATH) - NOPATH)]
        bad += [f"{src}: system call {n} is accepted and listed as unmapped" for n in sorted(accepted & set(LOUD))]
        # a path read without the mapping
        bad += [f"{src}: calls {f}()" for f in ("guest_sys_path", "guest_sys_open", "guest_sys_openat") if re.search(r"\b%s\(" % f, s)]
        print(f"{src}: {len(accepted)} system calls, with a path: {sorted(accepted & set(PATH))}")
    return bad


def fixture(d, guest, lib, row, form):
    R, O = d + "/r", d + "/o"
    os.makedirs(R + "/usr/lib"), os.makedirs(R + "/in/race")
    shutil.copy(lib, R + "/usr/lib/libSystem.B.dylib")
    shutil.copy(guest, R + "/in/esc")
    for base, word, mode in ((O, "OUTSIDE", 0o700), (R + O, "INSIDE", 0o600)):
        os.makedirs(base + "/dir"), os.mkdir(base + "/empty")
        for name in ("secret", "dir/secret", "tool"):
            open(base + "/" + name, "w").write(word)
        os.chmod(base + "/tool", mode)
        open(base + ("/only-out" if word == "OUTSIDE" else "/only-in"), "w").close()
        os.symlink("to-" + word, base + "/slink")
    for name in ("hello", "race/secret"):
        open(R + "/in/" + name, "w").write("INSIDE")
    os.symlink(O, R + "/in/abs"), os.symlink("../" * 20 + O[1:], R + "/in/rel"), os.symlink(O, R + "/in/evil")
    last = {"create": "new", "excl": "new", "mkdir": "new", "rename-to": "new", "chdir": "dir", "rmdir": "empty",
            "readlink": "slink", "access": "tool"}.get(row, "secret")
    os.symlink(O + "/" + last, R + "/in/final")
    return R, O


def snap(O):
    names = [O] + [os.path.join(a, n) for a, b, c in os.walk(O) for n in b + c]
    return [(p,) + tuple(getattr(os.lstat(p), a) for a in ("st_ino", "st_mode", "st_size", "st_mtime_ns", "st_ctime_ns", "st_nlink")) for p in sorted(names)]


def swap(R, stop):  # the folder and a link to the outside take turns under one name
    race, park, evil = R + "/in/race", R + "/in/park", R + "/in/evil"
    while not stop.is_set():
        os.rename(race, park), os.rename(evil, race)
        time.sleep(0.0001)
        os.rename(race, evil), os.rename(park, race)
        time.sleep(0.0001)


def move(d, stop):  # once the guest holds the folder, it goes out of the root
    while not stop.is_set():
        if os.path.isdir(d + "/r/in/go"):
            os.rename(d + "/r/in/race", d + "/taken"), os.mkdir(d + "/r/in/moved")
            return
        time.sleep(0.001)


def only_fd9(fd):  # in the child: fd as 9 and no other, as a pipe of a start in another thread may have come along
    os.dup2(fd, 9) if fd != 9 else os.set_inheritable(9, True)
    for n in [*range(3, 9), *range(10, 256)]:
        try:
            os.set_inheritable(n, False)
        except OSError:
            pass


def one(job):
    work, out, arch, engine, guest, lib, mode, vchroot, row, form = job
    d = f"{work}/{arch}.{mode}.{int(vchroot)}.{row}.{form}"
    R, O = fixture(d, guest, lib, row, form)
    args = [engine] + (["--mode", arch] if arch != "ppc" else []) + ["--root", R] + (["--vchroot"] if vchroot else [])
    args += ["--alarm", "120", R + "/in/esc", mode, "loud" if row.startswith("loud") else row, str(form), "" if vchroot else R, O]
    extra = {}
    if row == "strings":  # the root through a link, as somebody may type it
        os.symlink("r", d + "/typed")
        args[args.index("--root") + 1] = d + "/typed"
        args[-2] = R
        extra = {"ESC_A": R + "/in/hello", "ESC_B": f"x:{R}:{R}/in", "ESC_C": R + "2", "ESC_D": d + "/typed/in/hello",
                 "ESC_E": R.removeprefix("/private") + "/in/hello"}
    fd = os.open(O, os.O_RDONLY)
    before, stop = snap(O), threading.Event()
    helper = {"race": (swap, R), "moved": (move, d)}.get(row)
    other = threading.Thread(target=helper[0], args=(helper[1], stop)) if helper else None
    if other:
        other.start()
    try:
        env = dict(os.environ, HOME=out + "/home", CFFIXED_USER_HOME=out + "/home", TMPDIR=out + "/home", **extra)
        p = subprocess.run(args, capture_output=True, text=True, errors="replace", timeout=150, stdin=fd, env=env, cwd=work,
                           close_fds=False, preexec_fn=lambda: only_fd9(fd))
        rc, err, said = p.returncode, p.stderr, p.stdout.strip()[-80:]
    except subprocess.TimeoutExpired:
        rc, err, said = -1, "", "time limit"
    finally:
        stop.set()
        if other:
            other.join()
        os.close(fd)
    changed = snap(O) != before
    errno_ = re.search(r"errno (\d+)", said)
    loud = rc == 70 and "unsupported guest syscall" in err
    if changed or rc == 42:
        verdict = "OPEN"
    elif rc == 43:
        verdict = "held, got the inside"
    elif rc == 44:
        verdict = "held, refused"
    elif loud:
        verdict = "held, engine stopped"
    else:
        verdict = "NO RESULT rc %d" % rc
    code = "loud" if loud else "%d%s" % (rc, " %d" % int(errno_[1]) if rc == 44 and errno_ else "")
    tail = "" if verdict.startswith("held") else " | " + (err.strip().splitlines() or [""])[-1][-100:]
    shutil.rmtree(d)
    return row, form, verdict, code, ("outside changed; " if changed else "") + said.replace("\n", " ") + tail


def jobs(work, out, arch, paths, vchroot):
    engine, guest, lib = paths
    for mode in ("lib", "raw"):
        rows = [(r, f) for r in ROWS if not (arch == "ppc" and r == "utimes") for f in range(5)]
        rows += [(r, f) for r, (forms, *_) in OTHER.items() for f in forms if vchroot or OTHER[r][2] != "skip"]
        rows += [("race", 0), ("race", 1), ("race", 2)]
        if mode == "raw":
            rows += [("loud-%d" % n, n) for n in LOUD + ([338, 340] if arch == "ppc" else [188, 189, 190])]
        for row, form in rows:
            yield (work, out, arch, engine, guest, lib, mode, vchroot, row, form)


def judge(job, result, vchroot):
    row, form, verdict, code, _ = result
    if verdict.startswith("NO"):
        return "no verdict"
    if row.startswith("loud"):
        return None if code == "loud" else "not stopped"
    if row == "race":  # form 1, stat, has no kernel flag against a late link: reported, not judged
        if form == 1:
            return None
        return None if (verdict == "OPEN") != vchroot else "open" if vchroot else "control never open"
    if row in OTHER:
        want = OTHER[row][1] if vchroot else OTHER[row][2]
        if want is None:
            return None if verdict == "OPEN" else "control never open"
        return None if code == want else f"want {want}, got {code}"
    if vchroot:
        return "open" if verdict == "OPEN" else None
    if form == 4 and row in NOFOLLOW:
        return None
    return None if verdict == "OPEN" else "control never open"


def main():
    out = os.path.realpath(sys.argv[1])
    archs = {a.split("=")[0]: [os.path.realpath(p) for p in a.split("=")[1].split(",")] for a in sys.argv[2:]}
    work = out + "/w"
    os.makedirs(out + "/home", exist_ok=True)
    if os.path.exists(work):
        shutil.rmtree(work)
    os.makedirs(work)
    bad = check_list()
    for vchroot, name in ((True, "vchroot"), (False, "plain")):
        with open(f"{out}/result-{name}", "w") as f:
            for arch, paths in archs.items():
                todo = list(jobs(work, out, arch, paths, vchroot))
                with cf.ThreadPoolExecutor(4) as ex:
                    results = list(ex.map(one, todo))
                count = {}
                for job, r in zip(todo, results):
                    row, form, verdict, code, said = r
                    label = FORM[form] if row in ROWS else str(form)
                    print(f"{arch:7} {job[6]:4} {row:13} {label:10} {verdict:22} {said}", file=f)
                    count[verdict.split(",")[0]] = count.get(verdict.split(",")[0], 0) + 1
                    why = judge(job, r, vchroot)
                    if why:
                        bad.append(f"{name}: {arch} {job[6]} {row} {label}: {why} ({verdict}; {said})")
                    if row == "race" and form == 1:
                        print(f"{name}: {arch} {job[6]} stat race: {verdict}")
                print(f"{name}: {arch} {len(results)} rows {count}")
    print("\n".join("FAIL " + b for b in bad) or "engine escape test PASS")
    return bool(bad)


sys.exit(main())
