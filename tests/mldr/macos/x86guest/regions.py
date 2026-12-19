# SPDX-License-Identifier: GPL-3.0-only
# regions.py HARNESS_STDERR REGIONS LLDB_OUT [i386]: the guest window holds only our images, stack and glue; no host module is in it.
# Blind spot: lldb shows PROT_NONE like a hole ('---').
import re, sys
err, regions, lldb = (open(p).read() for p in sys.argv[1:4])
W = int(re.search(r'fex_host: window (0x[0-9a-f]+)', err).group(1), 16)
i386 = len(sys.argv) > 4 and sys.argv[4] == 'i386'
SIZE = 1 << (32 if i386 else 36)
spans = {n: (int(a, 16), int(b, 16)) for n, a, b in re.findall(r'fex_host: span (\w+) (0x[0-9a-f]{16}) (0x[0-9a-f]{16})', err)}
assert set(spans) == {'exe', 'libsystem'}, 'harness did not report both spans: %r' % err
own = dict(spans, stack=(0xb0000000, 0xb0100000), glue=(0x7f000000, 0x7f001000)) if i386 else \
    dict(spans, stack=(0x200000000, 0x200100000), glue=(0x1f0000000, 0x1f0001000))
own = {n: (W + a & ~0x3fff, (W + b + 0x3fff) & ~0x3fff) for n, (a, b) in own.items()}
regs = [(int(a, 16), int(b, 16), p) for a, b, p in re.findall(r'^\[0x([0-9a-f]+)-0x([0-9a-f]+)\) (\S+)', regions, re.M)]
assert len(regs) > 20, 'suspiciously short listing'
text = [r for r in regs if r[0] == W + spans['libsystem'][0] and r[2].startswith('r')]
assert text, 'guest libsystem text not found readable at window + %#x' % spans['libsystem'][0]
inside = [r for r in regs if r[0] < W + SIZE and r[1] > W and r[2] != '---']
for lo, hi, perm in inside:
    assert any(a <= lo and hi <= b for a, b in own.values()), 'foreign region %#x-%#x %s in the guest window' % (lo, hi, perm)
mods = [(int(a, 16), p) for a, p in re.findall(r'0x([0-9a-f]{16}) (/\S+)', lldb)]
assert any(p == '/usr/lib/libSystem.B.dylib' for _, p in mods), 'positive control failed: host libSystem not in image list'
for a, p in mods:
    assert not (W <= a < W + SIZE), 'host module %s loaded inside the guest window' % p
print('  ok: %d regions in the window, all inside the guest images, stack and glue; libsystem text readable; %d host modules, none in the window' % (len(inside), len(mods)))
