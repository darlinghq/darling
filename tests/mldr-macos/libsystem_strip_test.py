# SPDX-License-Identifier: GPL-3.0-only
# libsystem_strip_test.py STRIP_DEP.PY: crafted inputs for strip_dep.py; each rejection names its reason.
import os, struct, subprocess, sys, tempfile
script = sys.argv[1]
NAME = b'/usr/lib/libSystem.dylib'

def dylib_cmd(cmd, name=NAME, size=None, nameoff=24):
    body = struct.pack('<4I', cmd, 0, nameoff, 0) + struct.pack('<II', 0, 0) + name + b'\0'
    body += bytes(-len(body) % 8)
    return struct.pack('<2I', cmd, size if size is not None else len(body)) + body[8:]

def image(cmds, sizeofcmds=None, ncmds=None, trunc=0):
    blob = b''.join(cmds)
    hdr = struct.pack('<8I', 0xfeedfacf, 0x0100000c, 0, 6, len(cmds) if ncmds is None else ncmds,
                      len(blob) if sizeofcmds is None else sizeofcmds, 0, 0)
    return (hdr + blob + bytes(64))[:len(hdr + blob + bytes(64)) - trunc]

def dyld_info(bind):
    return struct.pack('<2I', 0x80000022, 48) + struct.pack('<10I', 0, 0, 0, bind, 0, 0, 0, 0, 0, 0)

def run(data):
    with tempfile.TemporaryDirectory() as t:
        p = os.path.join(t, 'f'); open(p, 'wb').write(data)
        r = subprocess.run([sys.executable, '-I', script, p, NAME.decode()], capture_output=True, text=True)
        return r.returncode, r.stderr, open(p, 'rb').read()

other = dylib_cmd(0xc, b'/usr/lib/libother.dylib')
rc, err, out = run(image([other, dylib_cmd(0xc)]))
assert rc == 0, err
n, sz = struct.unpack_from('<2I', out, 16)
orig = image([other, dylib_cmd(0xc)])
end = 32 + sz
assert n == 1 and sz == len(other) and out[32:end] == other and NAME not in out, 'good image not stripped'
assert len(out) == len(orig) and out[end:] == bytes(len(orig) - end), 'file size or freed space changed'
short_info = struct.pack('<2I', 0x80000022, 40) + bytes(32)
def bind_at(o):  # dyld info with a nonzero size at byte offset o of the command (20 bind, 28 weak, 36 lazy)
    c = bytearray(dyld_info(0)); struct.pack_into('<I', c, o, 8); return bytes(c)
cases = [
    ('file shorter than a header', b'\0' * 16, 'file too short'),
    ('bad magic', b'\xce\xfa\xed\xfe' + image([dylib_cmd(0xc)])[4:], 'not a thin 64-bit'),
    ('short dyld info', image([short_info, dylib_cmd(0xc)]), 'image has binds'),
    ('weak binds present', image([bind_at(28), dylib_cmd(0xc)]), 'image has binds'),
    ('lazy binds present', image([bind_at(36), dylib_cmd(0xc)]), 'image has binds'),
    ('name offset inside the command header', image([dylib_cmd(0xc, nameoff=16)]), 'bad dylib name offset'),
    ('weak form', image([dylib_cmd(0x80000018)]), 'not a plain LC_LOAD_DYLIB'),
    ('reexport form', image([dylib_cmd(0x8000001f)]), 'not a plain LC_LOAD_DYLIB'),
    ('upward form', image([dylib_cmd(0x80000023)]), 'not a plain LC_LOAD_DYLIB'),
    ('cmdsize below 8', image([struct.pack('<2I', 0xc, 4) + bytes(8)]), 'bad load command size'),
    ('cmdsize past the commands', image([dylib_cmd(0xc, size=4096)]), 'bad load command size'),
    ('sizeofcmds past the file', image([dylib_cmd(0xc)], sizeofcmds=1 << 20), 'extend past the file'),
    ('ncmds past sizeofcmds', image([dylib_cmd(0xc)], ncmds=9), 'truncated load command header'),
    ('name offset out of range', image([dylib_cmd(0xc, nameoff=4000)]), 'bad dylib name offset'),
    ('binds present', image([dyld_info(8), dylib_cmd(0xc)]), 'image has binds'),
    ('no such dependency', image([other]), 'found 0'),
    ('twice', image([dylib_cmd(0xc), dylib_cmd(0xc)]), 'found 2'),
]
for name, data, want in cases:
    rc, err, out = run(data)
    assert rc != 0 and want in err, '%s: rc=%d stderr=%r' % (name, rc, err)
    assert out == data, '%s: file modified on rejection' % name
print('  ok: strip_dep.py strips one plain dependency and rejects %d crafted inputs' % len(cases))
