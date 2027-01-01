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
   or  difftree.py --age DIR   (gives each entry its own fixed old time with a fraction of a second, the fixture copy of a run)
   or  difftree.py --clean DIR   (makes DIR removable by rm -rf, see Cleaner; exit 2: refused, nothing may be removed; 3: done, but entries are named on stderr; run as python3 -I -B)"""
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

def time_row(mtime, before, is_dir, start, end):
    """The text after "mtime" in an entry's row, or None. BEFORE is the entry's time in the snapshot (None for a new
    entry). A time set explicitly is listed with its value (the fixture copy has fixed old times, see age(), so a time
    copied from a fixture entry, by cp -p or mv, is the same in every run), and a file that was in the snapshot and
    changed without that (it was written, and not restored) as "changed"."""
    if mtime == before:
        return None
    if set_explicitly(mtime, before, start, end):
        return str(mtime)
    if before is not None and not is_dir:
        return "changed"
    return None

AGE_BASE = 1000000000  # 2001-09-09 01:46:40 UTC: the first of the fixed old times of age()

def age(root):
    """Gives every entry under ROOT its own fixed old time, a whole second plus a fraction (odd nanoseconds, so no multiple
    of a microsecond: a program that drops or rounds the fraction is seen), by the order of its path: files and links first, then
    directories from the deepest, so a directory's time is the last thing set. The same fixture always gets the same times,
    however long ago it was made, so a time a guest copies from one entry to another is the same value in every run."""
    entries = sorted(walk(root), key=lambda e: e[1])
    times = {rel: (AGE_BASE + i) * 10**9 + 123456701 + 2 * i for i, (p, rel, st) in enumerate(entries)}
    isdir = lambda e: stat.S_ISDIR(e[2].st_mode)
    for p, rel, st in sorted(entries, key=lambda e: (isdir(e), -e[1].count("/"))):
        os.utime(p, ns=(times[rel], times[rel]), follow_symlinks=False)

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
        t = snap and time_row(st.st_mtime_ns, before.get(rel), stat.S_ISDIR(st.st_mode), start, end)
        if t:
            rows.append("%s\tmtime\t%s" % (rel, t))
    for nlink, names in inodes.values():
        names.sort()
        if len(names) > 1:
            rows += ["%s\thardlink\t%s" % (n, names[0]) for n in names]
        if nlink > len(names):  # a fixture copy has one name per file, so this counts links the run made
            rows += ["%s\textlinks\t%d" % (n, nlink - len(names)) for n in names]
    for r in sorted(rows):
        print(r)

BLOCKING = 0x6  # UF_IMMUTABLE | UF_APPEND: the only flags that keep rm from removing a file; UF_COMPRESSED and the rest stay
DIR_OPEN = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC
HOOK = None  # diff_test.sh sets it: HOOK(dirfd, name) runs after an entry was seen to be a directory and before it is opened
DEV_HOOK = None  # diff_test.sh sets it: DEV_HOOK(stat_result) gives the device to use, so another device can be made without a mount
def devof(st):
    return DEV_HOOK(st) if DEV_HOOK else st.st_dev

libc.fchflags.argtypes = [ctypes.c_int, ctypes.c_uint32]
libc.fchflags.restype = ctypes.c_int
def fchflags(fd, flags):  # Python has no os.fchflags
    if libc.fchflags(fd, flags) != 0:
        e = ctypes.get_errno(); raise OSError(e, os.strerror(e))

class CleanRefused(Exception):
    pass

class Cleaner:
    """Makes a tree removable by rm -rf without touching anything outside it. Works on directory descriptors only: a
    directory is opened relative to its parent with O_NOFOLLOW|O_DIRECTORY, compared (device, inode) with what the scan
    saw, and changed with fchmod/fchflags on that descriptor; scandir reads the descriptor. Nothing is followed, so a
    directory swapped for a link, or for another directory, between the scan and the open is not entered. Files are
    never opened unless they carry uchg or uappnd (O_NOFOLLOW|O_NONBLOCK, O_SYMLINK for a link); the modes of files are
    never changed, as a hard link shares them with names outside; a file that cannot be opened (mode 000) has its flags
    cleared by name from inside its directory, and so has a directory that cannot be opened and has such flags. A directory on another
    device is a mount point: the clean exits 2 (refused) before it has changed anything it could see, and again when it meets one
    later, so that rm -rf is never run over another volume. A directory whose ACL denies its owner is reported, not changed."""
    def __init__(self):
        self.bad = 0
        self.named = set()
        self.seen = {}  # (device, inode) of each non-directory -> [names inside the tree]
        self.dirs = {}  # path -> (device, inode) as pass 1 saw it: pass 2 enters nothing else
    def err(self, path, msg):
        if path in self.named:  # the second pass meets the same entry again: named once
            return
        self.named.add(path)
        print("difftree: clean: %s: %s" % (path, msg), file=sys.stderr)
        self.bad += 1
    def find_mounts(self, fd, path, dev):
        """read-only pass 0: a directory on another device anywhere that can be read refuses the whole clean"""
        for e in list(os.scandir(fd)):
            try:
                st = os.stat(e.name, dir_fd=fd, follow_symlinks=False)
                if not stat.S_ISDIR(st.st_mode):
                    continue
                if devof(st) != dev:
                    raise CleanRefused("%s/%s: on another device (a mount point): nothing is cleaned or removed" % (path, e.name))
                sub = os.open(e.name, DIR_OPEN, dir_fd=fd)
            except OSError:
                continue  # unreadable now: pass 1 looks again once it has made it readable
            try:
                self.find_mounts(sub, path + "/" + e.name, dev)
            finally:
                os.close(sub)
    def open_dir(self, pfd, name, st, path):
        try:
            return os.open(name, DIR_OPEN, dir_fd=pfd)
        except PermissionError:  # no access: give the owner rwx (lchmod of this name, which follows nothing), retry once
            cur = os.stat(name, dir_fd=pfd, follow_symlinks=False)  # what the name is now: a gap remains between this and the chmod
            if (cur.st_dev, cur.st_ino) != (st.st_dev, st.st_ino):
                self.err(path, "is not the directory the scan saw (swapped while cleaning), not entered, mode not changed")
                return None
            if cur.st_flags & BLOCKING:  # uchg or uappnd on it forbids the chmod: cleared by name from inside the parent
                self.flags_by_name(pfd, name, st)
            os.chmod(name, 0o700, dir_fd=pfd, follow_symlinks=False)
            return os.open(name, DIR_OPEN, dir_fd=pfd)
    def enter(self, pfd, name, path, st, dev, first):
        if devof(st) != dev:
            raise CleanRefused("%s: on another device (a mount point): nothing is removed" % path)
        if first:
            self.dirs[path] = (st.st_dev, st.st_ino)
            if HOOK:
                HOOK(pfd, name)
        elif self.dirs.get(path) != (st.st_dev, st.st_ino):
            self.err(path, "is not the directory the first pass saw, not entered")
            return
        try:
            fd = self.open_dir(pfd, name, st, path)
            if fd is None:
                return
        except OSError as e:
            if first:
                self.err(path, "cannot be opened (%s); an ACL that denies the owner is not removed" % e.strerror)
            return
        try:
            now = os.fstat(fd)
            if (now.st_dev, now.st_ino) != (st.st_dev, st.st_ino):
                self.err(path, "is not the directory the scan saw (swapped while cleaning), not entered")
                return
            if now.st_flags & BLOCKING:
                fchflags(fd, now.st_flags & ~BLOCKING)
            if stat.S_IMODE(now.st_mode) & 0o700 != 0o700:
                os.fchmod(fd, stat.S_IMODE(now.st_mode) | 0o700)
            self.walk(fd, path, dev, first)
        except OSError as e:
            self.err(path, e.strerror)
        finally:
            os.close(fd)
    def walk(self, fd, path, dev, first):
        for e in list(os.scandir(fd)):
            p = path + "/" + e.name
            try:
                st = os.stat(e.name, dir_fd=fd, follow_symlinks=False)
                if stat.S_ISDIR(st.st_mode):
                    self.enter(fd, e.name, p, st, dev, first)
                elif first:
                    self.seen.setdefault((st.st_dev, st.st_ino), [0])[0] += 1
                elif st.st_flags & BLOCKING:
                    self.file(fd, e.name, p, st)
            except OSError as ex:
                self.err(p, ex.strerror)
    def file(self, fd, name, path, st):
        """uchg or uappnd on a non-directory: cleared when every name of the inode is inside the tree"""
        if st.st_nlink != self.seen.get((st.st_dev, st.st_ino), [0])[0]:
            self.err(path, "has flags and a name outside the tree: left as it is, rm will fail on it")
            return
        flags = os.O_RDONLY | os.O_NONBLOCK | os.O_CLOEXEC | (os.O_SYMLINK if stat.S_ISLNK(st.st_mode) else os.O_NOFOLLOW)
        try:
            ffd = os.open(name, flags, dir_fd=fd)
        except PermissionError:  # mode 000: it cannot be opened and its mode stays; the flags are cleared by name from inside
            self.flags_by_name(fd, name, st)
            return
        try:
            now = os.fstat(ffd)
            if (now.st_dev, now.st_ino) != (st.st_dev, st.st_ino):
                raise OSError(errno.ESTALE, "swapped while cleaning")
            fchflags(ffd, now.st_flags & ~BLOCKING)
        finally:
            os.close(ffd)
    def flags_by_name(self, fd, name, st):
        here = os.open(".", DIR_OPEN)
        try:
            os.fchdir(fd)
            now = os.lstat(name)  # the identity is checked again; a link is never followed (lchflags)
            if (now.st_dev, now.st_ino) != (st.st_dev, st.st_ino):
                raise OSError(errno.ESTALE, "swapped while cleaning")
            os.chflags(name, now.st_flags & ~BLOCKING, follow_symlinks=False)
        finally:
            os.fchdir(here); os.close(here)
    def repair_root(self, root, st):
        if st.st_flags & BLOCKING:
            os.chflags(root, st.st_flags & ~BLOCKING, follow_symlinks=False)
        if stat.S_IMODE(st.st_mode) & 0o700 != 0o700:
            os.chmod(root, stat.S_IMODE(st.st_mode) | 0o700, follow_symlinks=False)
    def run(self, root):
        root = root.rstrip("/")
        if not root or os.path.basename(root) in (".", ".."):
            raise CleanRefused("%r: the root of the file system, or a name ending in . or .., is not a directory to clean" % root)
        st = os.lstat(root)
        if not stat.S_ISDIR(st.st_mode):  # a link is refused, with or without a slash (which is removed above)
            raise CleanRefused("%s: not a real directory (a symlink or a file)" % root)
        try:
            fd = os.open(root, DIR_OPEN)
        except PermissionError:  # the search needs to read the root: repair it first (it is a real directory, see above)
            self.repair_root(root, st)
            fd = os.open(root, DIR_OPEN)
        try:
            self.find_mounts(fd, root, devof(st))
        finally:
            os.close(fd)
        for first in (True, False):  # pass 1 counts each inode's names inside the tree and fixes directories, pass 2 files
            self.repair_root(root, st)
            fd = os.open(root, DIR_OPEN)
            try:
                now = os.fstat(fd)
                if (now.st_dev, now.st_ino) != (st.st_dev, st.st_ino):
                    raise CleanRefused("%s: swapped while cleaning" % root)
                self.walk(fd, root, devof(st), first)
            finally:
                os.close(fd)
            st = os.lstat(root)
        return self.bad

def clean(root):
    """See Cleaner. Returns the number of entries it could not handle (each named on stderr); raises CleanRefused."""
    return Cleaner().run(root)

def clean_status(root):
    """the exit status of --clean: 0 clean, 3 finished but some entries are named on stderr, 2 refused (nothing may be
    removed). 1 is what an uncaught error gives, 127 a missing python3: wipe.sh goes on for 0 and 3 only"""
    try:
        return 3 if clean(root) else 0
    except CleanRefused as e:
        print("difftree: clean refused: %s" % e, file=sys.stderr); return 2
    except OSError as e:
        print("difftree: clean: %s" % e, file=sys.stderr); return 1

if __name__ == "__main__":  # diff_test.sh imports the module to test set_explicitly and content_digest
    if sys.argv[1] == "--snapshot":
        snapshot(sys.argv[2])
    elif sys.argv[1] == "--age":
        age(sys.argv[2])
    elif sys.argv[1] == "--clean":
        sys.exit(clean_status(sys.argv[2]))
    else:
        main(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
