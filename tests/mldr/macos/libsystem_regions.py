# SPDX-License-Identifier: GPL-3.0-only
# libsystem_regions.py DRIVER_STDERR REGIONS LLDB_OUT: guest and private libSystem text are in the guest window and
# own every mapped region there; no host dylib is. Blind spot: lldb shows PROT_NONE like a hole ('---').
import re, sys
err, regions, lldb = (open(p).read() for p in sys.argv[1:4])
LO, HI = 0x10000000000, 0x11000000000  # macho_arch_arm64 guest window
spans = {n: (int(a, 16), int(b, 16)) for n, a, b in re.findall(r'launcher: span (\w+) (0x[0-9a-f]{16}) (0x[0-9a-f]{16})', err)}
assert set(spans) == {'exe', 'libsystem'}, 'driver did not report both spans: %r' % err
for n, (a, b) in spans.items():
    assert LO <= a < b <= HI, '%s span outside the guest window' % n
assert spans['exe'][1] <= spans['libsystem'][0] or spans['libsystem'][1] <= spans['exe'][0], 'spans overlap'
regs = [(int(a, 16), int(b, 16), p) for a, b, p in re.findall(r'^\[0x([0-9a-f]+)-0x([0-9a-f]+)\) (\S+)', regions, re.M)]
assert len(regs) > 20, 'suspiciously short listing'
for n, (a, b) in spans.items():  # our dylib's text and the guest's text are present, r-x, in the window
    text = [r for r in regs if r[0] == a and r[2] == 'r-x']
    assert text, '%s text region r-x at %#x not found' % (n, a)
inside = [r for r in regs if r[0] < HI and r[1] > LO and r[2] != '---']  # '---' rows are lldb's unmapped holes
for lo, hi, perm in inside:
    assert any(a <= lo and hi <= b for a, b in spans.values()), 'foreign region %#x-%#x %s in the guest window' % (lo, hi, perm)
# host modules: positive control that the parse works (the launcher's own libSystem is listed), none in the window
mods = re.findall(r'0x([0-9a-f]{16}) (/\S+)', lldb)
host = [(int(a, 16), p) for a, p in mods]
assert any(p == '/usr/lib/libSystem.B.dylib' for _, p in host), 'positive control failed: host libSystem not in image list'
for a, p in host:
    assert not (LO <= a < HI), 'host module %s loaded inside the guest window' % p
print('  ok: guest and private libSystem text r-x in the window (%#x, %#x); %d regions in the window all belong to them; %d host modules, none in the window' %
      (spans['exe'][0], spans['libsystem'][0], len(inside), len(host)))
