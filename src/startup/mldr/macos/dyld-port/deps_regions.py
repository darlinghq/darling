# SPDX-License-Identifier: GPL-3.0-only
"""deps_regions.py LLDB_OUT LAUNCHER FILE...: each executable region is the launcher's, in the host cache range (accepted unchecked: a host dylib
mapped there would pass), or starts like one of the FILEs; any other is foreign text. --selftest checks the checker."""
import hashlib, os, re, sys

CACHE_LO, CACHE_HI = 0x180000000, 0x300000000  # where the host maps its shared cache in a process; guest dylibs go above


def check(out, launcher, files):
    rx = [(int(a, 16), int(b, 16), h) for a, b, h in re.findall(r"^RX ([0-9a-f]+) ([0-9a-f]+) (\w+)$", out, re.M)]
    mods = [(int(a, 16), p) for a, p in re.findall(r"^MOD ([0-9a-f]+) (\S.*)$", out, re.M)]
    assert len(rx) > 10 and len(mods) > 20, "suspiciously short listing (%d regions, %d modules)" % (len(rx), len(mods))
    own = [a for a, p in mods if os.path.realpath(p) == os.path.realpath(launcher)]
    assert len(own) == 1, "launcher module not found exactly once"
    host = [(a, p) for a, p in mods if a != own[0]]
    assert any(p == "/usr/lib/libSystem.B.dylib" for _, p in host), "positive control failed: host libSystem is not listed"
    for a, p in host:
        assert CACHE_LO <= a < CACHE_HI, "host module %s at %#x is outside the cache range" % (p, a)
    heads = {f: open(f, "rb").read(0x4000) for f in files}
    seen = {f: 0 for f in files}
    for base, end, h in rx:
        n = min(0x4000, end - base)
        hit = [f for f, d in heads.items() if len(d) >= n and hashlib.sha256(d[:n]).hexdigest() == h]
        if hit:
            seen[hit[0]] += 1
        elif base == own[0] or CACHE_LO <= base < CACHE_HI:
            pass
        else:
            raise AssertionError("foreign executable region %#x-%#x (%s)" % (base, end, h))
    for f, c in seen.items():
        assert c >= 1, "no executable region holds the start of %s" % f
    return len(rx), seen


def selftest():
    import tempfile
    d = tempfile.mkdtemp()
    f = os.path.join(d, "ours")
    open(f, "wb").write(os.urandom(0x4000))
    lau = os.path.join(d, "launch")
    sha = hashlib.sha256(open(f, "rb").read()).hexdigest()
    cache = "".join("RX %x %x %s\n" % (0x190000000 + i * 0x10000, 0x190000000 + i * 0x10000 + 0x4000, "0" * 64) for i in range(25))
    modl = "".join("MOD %x /usr/lib/m%d.dylib\n" % (0x190000000 + i * 0x10000, i) for i in range(25)) + "MOD 190800000 /usr/lib/libSystem.B.dylib\n"
    good = cache + "RX 300000000 300004000 %s\nRX 100000000 100008000 %s\n" % (sha, "1" * 64) + modl + "MOD 100000000 %s\n" % lau
    check(good, lau, [f])
    bad = {
        "foreign text": good + "RX 300010000 300014000 %s\n" % ("2" * 64),
        "missing file": good.replace(sha, "3" * 64),
        "host module outside cache": good + "MOD 400000000 /usr/lib/x.dylib\n",
        "no launcher": good.replace("MOD 100000000 " + lau, ""),
        "no positive control": good.replace("MOD 190800000 /usr/lib/libSystem.B.dylib\n", ""),
        "empty": "",
    }
    for name, text in bad.items():
        try:
            check(text, lau, [f])
        except AssertionError:
            continue
        raise SystemExit("selftest: %s was accepted" % name)
    print("  ok: the region checker rejects %d crafted listings" % len(bad))


if __name__ == "__main__":
    if sys.argv[1:] == ["--selftest"]:
        selftest()
    else:
        n, seen = check(open(sys.argv[1]).read(), sys.argv[2], sys.argv[3:])
        print("  ok: %d executable regions; guest-side text is only %s" % (n, ", ".join(os.path.basename(f) for f in seen)))
