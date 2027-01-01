#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Lists the file tree under DIR, one line per entry sorted by path: path, type, permission bits, then for a file
its size and content digest, for a symlink its target. Extra lines follow an entry, sorted in with the rest:
  PATH hardlink FIRST   entries sharing an inode inside the tree (not directories), FIRST = first path in that group
                        in sorted order
  PATH extlinks N       N names of that inode outside the tree (st_nlink minus the names inside), when N > 0: a
                        guest that links a file out of the tree, or does not, leaves a different count
  PATH xattr NAME SIZE SHA256   extended attribute of a file, directory or symlink (never followed)
  PATH flags HEX        st_flags & FLAGS_MASK when nonzero
  PATH mtime NS         with a snapshot: modification time in nanoseconds, only where the run set it explicitly
  PATH mtime changed    with a snapshot: a file or symlink that was in it and now has another time, not one a run
                        would set explicitly (it was written; a guest that should restore the old time did not)
Directory sizes and atimes/ctimes are left out: they differ between two runs that did the same thing (an access time
a guest sets is therefore not checked).
Usage: difftree.py DIR [SNAPSHOT]   or   difftree.py --snapshot DIR   (prints the snapshot)
   or  difftree.py --clean DIR   (makes DIR removable by rm -rf, see clean(); run all as python3 -I -B)"""
import ctypes, errno, hashlib, os, stat, struct, sys, time

# UF_NODUMP|UF_IMMUTABLE|UF_APPEND|UF_OPAQUE|UF_HIDDEN. The other flags are not set by a program asking for them:
# UF_COMPRESSED, UF_TRACKED and UF_DATAVAULT are set by the file system or the kernel, SF_* (restricted, dataless,
# firmlink) by the system; listing them would report differences no guest caused.
FLAGS_MASK = 0x800F
# attributes macOS adds to files by itself (listed in known-issues.md), not by the program under test
SYSTEM_XATTRS = {"com.apple.provenance"}
BLOCK = 1 << 20
# an mtime within this many seconds of the run's start or end counts as "the run wrote it"
SLACK_NS = 5 * 10**9

libc = ctypes.CDLL("/usr/lib/libSystem.B.dylib", use_errno=True)
libc.listxattr.argtypes = [ctypes.c_char_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_int]
libc.listxattr.restype = ctypes.c_ssize_t
libc.getxattr.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_uint32, ctypes.c_int]
libc.getxattr.restype = ctypes.c_ssize_t
XATTR_NOFOLLOW = 1

def xcall(fn):
    """fn(buf, size) twice (size, then data) until the size holds; raises OSError on any error"""
    for _ in range(8):
        n = fn(None, 0)
        if n < 0:
            e = ctypes.get_errno(); raise OSError(e, os.strerror(e))
        buf = ctypes.create_string_buffer(max(n, 1))
        m = fn(buf, n)
        if m >= 0:
            return buf.raw[:m]
        e = ctypes.get_errno()
        if e != errno.ERANGE:  # the attribute grew between the two calls: ask again
            raise OSError(e, os.strerror(e))
    raise OSError(errno.ERANGE, "extended attribute keeps changing size")

def xattrs(p):
    """sorted (name, size, sha256) of p's attributes; None when p may not be read (listed as unreadable)"""
    bp = os.fsencode(p)
    try:
        raw = xcall(lambda b, s: libc.listxattr(bp, b, s, XATTR_NOFOLLOW))
    except OSError as e:
        if e.errno == errno.EACCES:
            return None
        raise OSError(e.errno, "listxattr %s: %s" % (p, e.strerror))
    out = []
    for name in sorted(x for x in raw.split(b"\0") if x):
        if name.decode("utf-8", "surrogateescape") in SYSTEM_XATTRS:
            continue
        try:
            val = xcall(lambda b, s: libc.getxattr(bp, name, b, s, 0, XATTR_NOFOLLOW))
        except OSError as e:
            raise OSError(e.errno, "getxattr %s %r: %s" % (p, name, e.strerror))
        out.append((name.decode("utf-8", "backslashreplace"), len(val), hashlib.sha256(val).hexdigest()))
    return out

ZERO = bytes(BLOCK)
def content_digest(fd, size):
    """sha256 over (block number, length, bytes) of each 1 MiB block of the file that is not all zero bytes. A hole reads
    as zeros, so the digest depends on the content only, never on how it is allocated: SEEK_DATA just skips the blocks
    inside holes without reading them. A file system that cannot report holes is read in full, with the same result."""
    h = hashlib.sha256()
    pos, dense = 0, False
    while pos < size:
        blk = pos // BLOCK
        if not dense:
            try:
                blk = max(blk, os.lseek(fd, pos, os.SEEK_DATA) // BLOCK)
            except OSError as e:
                if e.errno == errno.ENXIO:
                    break  # only a hole up to the end
                dense = True
        buf = b""
        while len(buf) < BLOCK and blk * BLOCK + len(buf) < size:
            part = os.pread(fd, BLOCK - len(buf), blk * BLOCK + len(buf))
            if not part:
                break
            buf += part
        if buf != ZERO[:len(buf)]:
            h.update(struct.pack(">QI", blk, len(buf))); h.update(buf)
        pos = (blk + 1) * BLOCK
    return h.hexdigest()

def set_explicitly(mtime_ns, before_ns, start, end):
    """True when a program set this time: the entry changed since the snapshot and the time lies outside the run's
    span [start, end] widened by SLACK_NS on each side (a write made by the run carries a time inside it)"""
    return before_ns != mtime_ns and not (start - SLACK_NS <= mtime_ns <= end + SLACK_NS)

def walk(root):
    def walk_error(e):
        raise e  # an unreadable directory: fail, never list it as empty
    for d, dirs, files in os.walk(root, onerror=walk_error):
        for n in dirs + files:
            p = os.path.join(d, n)
            yield p, os.path.relpath(p, root), os.lstat(p)

def snapshot(root):
    print("start\t%d" % time.time_ns())
    for p, rel, st in walk(root):
        print("%s\t%d" % (rel, st.st_mtime_ns))

def load_snapshot(path):
    lines = open(path).read().split("\n")[:-1]
    assert lines[0].startswith("start\t"), "bad snapshot"
    return int(lines[0].split("\t")[1]), {l.rsplit("\t", 1)[0]: int(l.rsplit("\t", 1)[1]) for l in lines[1:]}

def main(root, snap):
    end = time.time_ns()
    if snap:
        start, before = load_snapshot(snap)
    rows, inodes = [], {}
    for p, rel, st in walk(root):
        perm = "%04o" % stat.S_IMODE(st.st_mode)
        if stat.S_ISLNK(st.st_mode):
            rows.append("%s\tlink\t%s\t%s" % (rel, perm, os.readlink(p)))
        elif stat.S_ISDIR(st.st_mode):
            rows.append("%s\tdir\t%s" % (rel, perm))
        elif stat.S_ISREG(st.st_mode):
            try:
                fd = os.open(p, os.O_RDONLY)
                try:
                    digest = content_digest(fd, st.st_size)
                finally:
                    os.close(fd)
            except PermissionError:
                digest = "unreadable"  # still listed with its size and mode, so the trees can still differ
            rows.append("%s\tfile\t%s\t%d\t%s" % (rel, perm, st.st_size, digest))
        else:
            rows.append("%s\tother %o\t%s" % (rel, stat.S_IFMT(st.st_mode), perm))
        if not stat.S_ISDIR(st.st_mode):
            inodes.setdefault((st.st_dev, st.st_ino), (st.st_nlink, []))[1].append(rel)
        xs = xattrs(p)
        if xs is None:
            rows.append("%s\txattr\tunreadable" % rel)
        else:
            rows += ["%s\txattr\t%s\t%d\t%s" % ((rel,) + x) for x in xs]
        if st.st_flags & FLAGS_MASK:
            rows.append("%s\tflags\t%x" % (rel, st.st_flags & FLAGS_MASK))
        if snap and set_explicitly(st.st_mtime_ns, before.get(rel), start, end):
            rows.append("%s\tmtime\t%d" % (rel, st.st_mtime_ns))
        elif snap and not stat.S_ISDIR(st.st_mode) and rel in before and before[rel] != st.st_mtime_ns:
            rows.append("%s\tmtime\tchanged" % rel)  # the value is the time of the write: it differs between runs
    for nlink, names in inodes.values():
        names.sort()
        if len(names) > 1:
            rows += ["%s\thardlink\t%s" % (n, names[0]) for n in names]
        if nlink > len(names):  # a fixture copy has one name per file, so this counts links the run made
            rows += ["%s\textlinks\t%d" % (n, nlink - len(names)) for n in names]
    for r in sorted(rows):
        print(r)

def clean(root):
    """Clears the flags (uchg, uappnd, opaque, ...) and gives u+rwx to the directories under ROOT, so that rm -rf can
    remove what a guest left. Nothing outside ROOT is touched: symlinks are never followed, and a file is
    cleared only when every name of its inode lies inside ROOT, since chflags on one name of a hard link changes the flags
    of the others (a file with a name outside stays flagged, and rm -rf then fails loudly on it)."""
    inodes = {}
    def visit(d):
        st = os.lstat(d)
        if st.st_flags:
            os.chflags(d, 0, follow_symlinks=False)
        os.chmod(d, stat.S_IMODE(st.st_mode) | 0o700)
        for e in os.scandir(d):
            est = e.stat(follow_symlinks=False)
            if stat.S_ISDIR(est.st_mode):
                visit(e.path)
            else:
                inodes.setdefault((est.st_dev, est.st_ino), (est.st_nlink, est.st_flags, []))[2].append(e.path)
    visit(root)
    for nlink, flags, names in inodes.values():
        if flags and nlink == len(names):
            for p in names:
                os.chflags(p, 0, follow_symlinks=False)

if __name__ == "__main__":  # diff_test.sh imports the module to test set_explicitly and content_digest
    if sys.argv[1] == "--snapshot":
        snapshot(sys.argv[2])
    elif sys.argv[1] == "--clean":
        clean(sys.argv[2])
    else:
        main(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
