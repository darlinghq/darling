#!/usr/bin/python3 -I
# jdiff.py FILE...: for each jpeg: pixels from the Mac's ImageIO (drawn into 8-bit premultiplied DeviceRGB context), the guest's ImageIO (same), and Homebrew djpeg -ppm; prints max/mean and count of bytes differing by more than 2 for each pair (RGB only).
import os, subprocess, sys
def need(name, what):
    v = os.environ.get(name)
    if not v:
        sys.exit("%s: set %s to %s" % (os.path.basename(__file__), name, what))
    return v
HERE = os.path.dirname(os.path.abspath(__file__))
# Same environment as cmp_fixed.py: FW_ROOT, ENGINES, GUEST_RUNNER, WORK.
RT = need("FW_ROOT", "a private guest root"); ENG = need("ENGINES", "the folder of the guest launcher"); FW = need("GUEST_RUNNER", "the script that starts a guest"); WORK = os.environ.get("WORK", HERE); H = RT + "/home"
env = dict(os.environ, HOME=H, CFFIXED_USER_HOME=H, TMPDIR=RT + "/tmp", IMG_FIXED="1")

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


def ppm(path):
    d = subprocess.run(["djpeg", "-ppm", path], capture_output=True).stdout
    parts = d.split(b"\n", 3) if d[:2] == b"P6" else None
    if parts is None:  # P5
        parts = d.split(b"\n", 3)
    kind = parts[0]; w, h = map(int, parts[1].split()); px = parts[3]
    if kind == b"P5": px = b"".join(bytes([v, v, v]) for v in px)
    return w, h, px
def rgb(rgba): return b"".join(rgba[i:i + 3] for i in range(0, len(rgba), 4))
def stat(a, b):
    if len(a) != len(b): return "different sizes: %d and %d bytes" % (len(a), len(b))
    mx = s = big = 0
    for x, y in zip(a, b):
        d = abs(x - y); s += d; mx = max(mx, d); big += d > 2
    return "max %d mean %.3f >2: %d of %d (%.1f%%)" % (mx, s / len(a), big, len(a), 100.0 * big / len(a))
for f in sys.argv[1:]:
    clean(); cmd = guest_cmd(f)
    rm = subprocess.run([WORK + "/img_dump_mac", "-fixed", WORK + "/fm", f], capture_output=True, env=env)
    r = subprocess.run(cmd, capture_output=True, env=dict(os.environ, IMG_FIXED="1"), timeout=120)  # the guest's runner makes its own home and temp folder
    if rm.returncode or r.returncode or not os.path.exists(WORK + "/fm/cur.0.rgba") or not os.path.exists(RT + "/fgout/cur.0.rgba"):
        sys.exit("%s: the Mac dump (status %d) or the guest (status %d) failed or wrote no picture; nothing is compared" % (os.path.basename(f), rm.returncode, r.returncode))
    mac = rgb(open(WORK + "/fm/cur.0.rgba", "rb").read()); gst = rgb(open(RT + "/fgout/cur.0.rgba", "rb").read()); w, h, dj = ppm(f)
    print(os.path.basename(f))
    print("  guest vs Mac   :", stat(gst, mac)); print("  guest vs djpeg :", stat(gst, dj)); print("  Mac vs djpeg   :", stat(mac, dj))
