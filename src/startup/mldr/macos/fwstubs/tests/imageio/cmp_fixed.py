#!/usr/bin/python3 -I
# cmp_fixed.py FILE...: each file is dumped on the Mac and in the guest (one picture at a time into the SAME two files fm/cur.N.rgba and FW_ROOT/fgout/cur.N.rgba, so no disk is used) and
# compared. Tolerance, named before the run: GIF exact (every byte, every page, and the properties: count, size, DPI, orientation, delay, loop count);
# PNG, TIFF, BMP: exact (every byte). JPEG per channel at most 2 steps for every pixel; a JPEG with subsampled colour (component 0 has sampling factors h*v > 1) at most 8 steps for every pixel and a mean absolute
# difference below 1.0 over all channel bytes. TIFF files that hold JPEG: the JPEG tolerance (plain). Outside is reported with a reason, the tolerance is not widened afterwards.
import os, subprocess, sys, struct
def need(name, what):
    v = os.environ.get(name)
    if not v:
        sys.exit("%s: set %s to %s" % (os.path.basename(__file__), name, what))
    return v
HERE = os.path.dirname(os.path.abspath(__file__))
# FW_ROOT: a private root for the guest (copies of the libraries, ImageIO and Onyx2D included); ENGINES: the guest launcher; GUEST_RUNNER: the script that starts a
# guest program in that root (see README.md of fwstubs); WORK: a folder with the built img_dump_mac and img_dump_guest (default: beside this file).
RT = need("FW_ROOT", "a private guest root"); ENG = need("ENGINES", "the folder of the guest launcher"); FW = need("GUEST_RUNNER", "the script that starts a guest"); WORK = os.environ.get("WORK", HERE); H = RT + "/home"
# The guest gets its own home and temp folder from GUEST_RUNNER; the three variables are set only for the Mac-side img_dump_mac.
env = dict(os.environ, HOME=H, CFFIXED_USER_HOME=H, TMPDIR=RT + "/tmp", IMG_FIXED="1")


def kind_of(p):
    """(format, subsampled)"""
    d = open(p, "rb").read()
    if d[:3] == b"\xff\xd8\xff":
        i = 2
        while i + 4 < len(d) and d[i] == 0xFF:
            m = d[i + 1]; n = struct.unpack(">H", d[i + 2:i + 4])[0]
            if 0xC0 <= m <= 0xCF and m not in (0xC4, 0xC8, 0xCC):
                nc = d[i + 9]; hv = d[i + 11] if nc else 0
                return "jpeg", (hv >> 4) * (hv & 15) > 1
            i += 2 + n
        return "jpeg", False
    if d[:3] == b"GIF":
        return "gif", False
    if d[:8] == b"\x89PNG\r\n\x1a\n":
        return "png", False
    if d[:2] == b"BM":
        return "bmp", False
    if d[:4] in (b"II*\x00", b"MM\x00*"):
        e = "<" if d[:2] == b"II" else ">"
        try:
            off = struct.unpack(e + "I", d[4:8])[0]; n = struct.unpack(e + "H", d[off:off + 2])[0]
            for i in range(n):  # tag 259, compression: 6 and 7 are JPEG inside TIFF and get the JPEG tolerance
                t, ty, cnt, v = struct.unpack(e + "HHIH", d[off + 2 + 12 * i:off + 2 + 12 * i + 10])
                if t == 259 and v in (6, 7): return "jpeg-in-tiff", False
        except struct.error:
            pass
        return "tiff", False
    return "other", False


import shutil
# GUEST_RUNNER runs the guest sandboxed with the root as its only visible folder, its own home and temp folder, a memory watch and a time limit


def clean():
    """Removes the pictures of the last run, so that a failed run cannot leave an old one that looks like a result."""
    os.makedirs(RT + "/fgout", exist_ok=True); os.makedirs(WORK + "/fm", exist_ok=True)
    for d in (RT + "/fgout", WORK + "/fm"):
        for old in os.listdir(d):
            if old.startswith("cur."): os.remove(d + "/" + old)


def guest_cmd(f):
    """Copy the program and the picture into the root (the sandboxed guest reads only its root) and return the command. Output pictures go to RT/fgout.
    An img_dump_guest in the root that differs from WORK's is replaced."""
    os.makedirs(RT + "/in", exist_ok=True); os.makedirs(RT + "/fgout", exist_ok=True); os.makedirs(WORK + "/fm", exist_ok=True)
    if not os.path.exists(RT + "/img_dump_guest") or open(RT + "/img_dump_guest", "rb").read() != open(WORK + "/img_dump_guest", "rb").read():
        shutil.copy2(WORK + "/img_dump_guest", RT + "/img_dump_guest")
    shutil.copyfile(f, RT + "/in/pic")
    return [FW, "--no-window", "--engines", ENG, "--root", RT, "--limit", "100", RT + "/img_dump_guest", "-fixed", "/fgout", "/in/pic"]


def run(which, f):
    if which == "mac":
        cmd = [WORK + "/img_dump_mac", "-fixed", WORK + "/fm", f]
    else:
        cmd = guest_cmd(f)
    r = subprocess.run(cmd, capture_output=True, text=True, env=env if which == "mac" else dict(os.environ, IMG_FIXED="1"), timeout=120)  # the guest's runner makes its own home and temp folder
    return r.returncode, [l.split() for l in r.stdout.splitlines() if l.strip()], r.stderr


files = [f for f in sys.argv[1:] if os.path.isfile(f)]
if not sys.argv[1:] or len(files) != len(sys.argv[1:]):
    sys.exit("%s: give picture files; %d given, %d are files (an empty folder or a wrong glob compares nothing)" % (os.path.basename(__file__), len(sys.argv[1:]), len(files)))
good = 0  # files whose pages were all really compared
for f in files:
    name = os.path.basename(f); fmt, sub = kind_of(f)
    try:
        clean(); rm, lm, _ = run("mac", f)
        if rm != 0:
            print("%s | %s | MAC PROGRAM ENDED rc=%d (nothing compared)" % (name, fmt, rm), flush=True); continue
        rg, lg, eg = run("guest", f)
    except subprocess.TimeoutExpired:
        print(name, "| TIMEOUT", flush=True); continue
    if rg != 0:
        print("%s | %s | GUEST ENDED rc=%d %s" % (name, fmt, rg, eg.strip()[-80:].replace("\n", " ")), flush=True); continue
    exact = fmt not in ("jpeg", "jpeg-in-tiff") or os.environ.get("EXACT") == "1"  # named tolerances: only JPEG (and JPEG inside TIFF) may differ; PNG, TIFF, BMP, GIF are exact
    tol = "exact" if exact else "<=8,mean<1" if sub else "<=2"
    worst, tot, cnt, notes, compared = 0, 0, 0, [], 0
    if len(lm) != len(lg):
        notes.append("pages mac %d guest %d" % (len(lm), len(lg)))
    for a, b in zip(lm, lg):
        if a[2] != b[2]:
            notes.append("status %s/%s" % (a[2], b[2])); continue
        if a[2] != "ok":
            # both sides refuse the picture: the same answer, but no pixel was compared
            continue
        if a[3:6] != b[3:6]:
            notes.append("size/count %s %s" % (a[3:6], b[3:6]))
        if a[6:] != b[6:]:
            notes.append("props mac %s guest %s" % (" ".join(a[6:]), " ".join(b[6:])))
        if not (os.path.exists(WORK + "/fm/cur.%s.rgba" % a[1]) and os.path.exists(RT + "/fgout/cur.%s.rgba" % b[1])):
            notes.append("dump file missing"); continue
        da = open(WORK + "/fm/cur.%s.rgba" % a[1], "rb").read(); db = open(RT + "/fgout/cur.%s.rgba" % b[1], "rb").read()
        if len(da) != len(db):
            notes.append("dump size"); continue
        mx = 0; s = 0
        for x, y in zip(da, db):
            d = x - y if x > y else y - x
            s += d
            if d > mx: mx = d
        worst = max(worst, mx); tot += s; cnt += len(da); compared += 1
    mean = tot / cnt if cnt else 0.0
    ok = not notes and ((exact and worst == 0) or (not exact and not sub and worst <= 2) or (not exact and sub and worst <= 8 and mean < 1.0))
    cat = "equal" if not notes and worst == 0 else "within" if ok else "outside"
    if not lm:
        cat = "NOTHING COMPARED (the Mac program printed no page)"
    elif compared == 0 and not notes:
        cat = "both refuse (no pixel compared)"
    elif compared != len(lm) and not notes:
        cat = "outside"; notes.append("compared %d of %d pages" % (compared, len(lm)))
    elif cat in ("equal", "within"):
        good += 1
    print("%s | %s%s | tol %s | pages %d | max %d mean %.3f | %s | %s" % (name, fmt, " subsampled" if sub else "", tol, len(lm), worst, mean, cat, "; ".join(notes)), flush=True)
print("files compared with pixels: %d of %d asked" % (good, len(files)), flush=True)
sys.exit(0 if good == len(files) and good > 0 else 1)
