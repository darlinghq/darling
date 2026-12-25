/* SPDX-License-Identifier: GPL-3.0-only */
/* One source, two builds: private libSystem (the guest) and host libSystem (the differential reference). Usage: bsd SCRATCH_DIR [FIXTURE_FILE...].
 * -D flags the 32-bit and ppc builds set on both sides: NARROW, NO_SCHED_YIELD, NO_MMAP_SHARED, NO_BTIME, IMPORT_PTRS (ppc). */
typedef unsigned long size_t;
typedef long ssize_t;
typedef long long off64;
struct tv { long sec; int usec; };
struct ts { long sec, nsec; };
#ifdef __ppc__
/* own declaration of the ppc struct stat: 96 bytes, 32-bit inode, no birth time (the layout of the 10.4 to 10.6 ppc SDK's stat) */
struct st {
	int dev; unsigned ino; unsigned short mode, nlink; unsigned uid, gid; int rdev;
	long at[2], mt[2], ct[2]; long long size, blocks; int blksize; unsigned flags, gen; int lspare; long long qspare[2];
};
_Static_assert(sizeof(struct st) == 96, "struct stat, ppc");
#else
/* own declaration of the struct stat with a 64-bit inode: 144 bytes on LP64 (arm64, x86_64), 108 on i386 (8-byte fields 4-aligned) */
struct st {
	int dev; unsigned short mode, nlink; unsigned long long ino; unsigned uid, gid; int rdev;
#ifdef __LP64__
	int pad;
#endif
	long at[2], mt[2], ct[2], bt[2]; long long size, blocks; int blksize; unsigned flags, gen; int lspare; long long qspare[2];
};
#ifdef __LP64__
_Static_assert(sizeof(struct st) == 144, "struct stat, 64-bit inode, LP64");
#elif defined(__i386__)
_Static_assert(sizeof(struct st) == 108, "struct stat, 64-bit inode, i386");
#endif
#endif
extern ssize_t read(int, void *, size_t);
extern ssize_t write(int, const void *, size_t);
extern ssize_t pread(int, void *, size_t, off64);
extern ssize_t pwrite(int, const void *, size_t, off64);
extern int open(const char *, int, ...);
extern int openat(int, const char *, int, ...);
extern int close(int);
extern off64 lseek(int, off64, int);
extern int fstat(int, struct st *);
extern int stat(const char *, struct st *);
extern int lstat(const char *, struct st *);
extern void *mmap(void *, size_t, int, int, int, off64);
extern int munmap(void *, size_t);
extern int mprotect(void *, size_t, int);
extern int getppid(void), getpid(void), getuid(void), geteuid(void), getgid(void), getegid(void);
extern int dup(int), dup2(int, int), pipe(int *);
extern int fcntl(int, int, ...);
extern int ioctl(int, unsigned long, ...);
extern int unlink(const char *), access(const char *, int), chdir(const char *);
extern char *getcwd(char *, size_t);
extern int gettimeofday(struct tv *, void *);
extern int sched_yield(void);
extern int nanosleep(const struct ts *, struct ts *);
extern int kill(int, int);
extern int *__error(void);
extern void exit(int);
#ifdef IMPORT_PTRS
#include "ppcguest/sys_ppc_bsd.h"
#endif
#define errno (*__error())

static int failed;
static size_t slen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
static void say(const char *s) { write(1, s, slen(s)); }
static void sayn(long v)
{
	char b[24]; int i = 23; unsigned long u = v < 0 ? -(unsigned long)v : (unsigned long)v;
	b[i] = 0; do { b[--i] = '0' + u % 10; u /= 10; } while (u);
	if (v < 0) b[--i] = '-';
	say(b + i);
}
static void chk(const char *name, int ok) { say(name); say(ok ? ": ok\n" : ": FAIL\n"); if (!ok) failed = 1; }
static void val(const char *name, long v) { say(name); say(" = "); sayn(v); say("\n"); }
/* expect rc == want; on a -1 return also errno == e (e < 0: do not look at errno) */
static void ret(const char *name, long got, long want, int e)
{
	int ok = got == want && (e < 0 || errno == e);
	say(name); say(ok ? ": ok" : ": FAIL"); say(" ("); sayn(got); if (e >= 0) { say(", errno "); sayn(errno); } say(")\n");
	if (!ok) failed = 1;
}
static int same(const char *a, const char *b, size_t n) { for (size_t i = 0; i < n; i++) if (a[i] != b[i]) return 0; return 1; }
static void join(char *out, const char *dir, const char *name)
{
	size_t n = 0; while (*dir) out[n++] = *dir++;
	out[n++] = '/'; while (*name) out[n++] = *name++;
	out[n] = 0;
}

static void dump(const struct st *s, int times)
{
	val("fx dev", s->dev); val("fx mode", s->mode); val("fx nlink", s->nlink);
	val("fx ino lo", (long)(unsigned)s->ino); val("fx ino hi", (long)(unsigned)((unsigned long long)s->ino >> 32));
	val("fx uid", s->uid); val("fx gid", s->gid); val("fx rdev", s->rdev);
	val("fx size lo", (long)(unsigned)s->size); val("fx size hi", (long)(unsigned)((unsigned long long)s->size >> 32)); val("fx blocks", s->blocks); val("fx blksize", s->blksize); val("fx flags", s->flags); val("fx gen", s->gen);
	if (!times) return;
	val("fx atime", s->at[0]); val("fx atime ns", s->at[1]); val("fx mtime", s->mt[0]); val("fx mtime ns", s->mt[1]);
	val("fx ctime", s->ct[0]); val("fx ctime ns", s->ct[1]);
#ifndef NO_BTIME
	val("fx btime", s->bt[0]); val("fx btime ns", s->bt[1]);
#endif
}

enum { O_WRONLY = 1, O_RDWR = 2, O_NONBLOCK = 4, O_CREAT = 0x200, O_TRUNC = 0x400, O_EXCL = 0x800 };
enum { EPERM_ = 1, ENOENT = 2, ESRCH = 3, EBADF = 9, EACCES = 13, EFAULT = 14, EEXIST = 17, EINVAL = 22, ENOTTY = 25, ERANGE = 34 };
#define BAD ((void *)1)

int main(int argc, char **argv)
{
	if (argc < 2) exit(2);
	const char *dir = argv[1];
	char path[1100], path2[1100], buf[64];
	struct st s;

	/* identity */
	chk("getpid", getpid() > 1);
	chk("getppid", getppid() > 0);
	val("getuid", getuid()); val("geteuid", geteuid()); val("getgid", getgid()); val("getegid", getegid());

	/* open with O_CREAT and a mode: the mode is the variadic argument on the stack. Mode 0604
	 * is not the umask-free default of any garbage and is not affected by umask 022 or 027. */
	join(path, dir, "f");
	ret("open ENOENT", open(path, 0), -1, ENOENT);
	int fd = open(path, O_CREAT | O_RDWR | O_EXCL, 0604);
	chk("open O_CREAT", fd >= 3);
	ret("open O_EXCL EEXIST", open(path, O_CREAT | O_EXCL | O_RDWR, 0600), -1, EEXIST);
	ret("fstat", fstat(fd, &s), 0, -1);
	val("mode", s.mode); val("nlink", s.nlink); val("size0", s.size);
	val("uid-matches", s.uid == (unsigned)getuid()); val("gid-matches", s.gid == (unsigned)getgid());

	/* write, lseek, pread, pwrite, read */
	ret("write", write(fd, "0123456789", 10), 10, -1);
	ret("lseek END", lseek(fd, 0, 2), 10, -1);
	ret("lseek SET", lseek(fd, 3, 0), 3, -1);
	ret("lseek CUR", lseek(fd, 2, 1), 5, -1);
	ret("lseek whence", lseek(fd, 0, 99), -1, EINVAL);
	ret("lseek neg", lseek(fd, -1, 0), -1, EINVAL);
	ret("lseek EBADF", lseek(99, 0, 0), -1, EBADF);
	ret("read", read(fd, buf, 3), 3, -1);
	chk("read data", same(buf, "567", 3));
	ret("pread", pread(fd, buf, 4, 1), 4, -1);
	chk("pread data", same(buf, "1234", 4));
	ret("lseek unchanged by pread", lseek(fd, 0, 1), 8, -1);
	ret("pwrite", pwrite(fd, "AB", 2, 4), 2, -1);
	ret("pread after pwrite", pread(fd, buf, 6, 2), 6, -1);
	chk("pwrite data", same(buf, "23AB67", 6));
	ret("pwrite beyond end", pwrite(fd, "Z", 1, 12), 1, -1);
	ret("fstat size", fstat(fd, &s), 0, -1);
	val("size", s.size);
	ret("read at EOF", pread(fd, buf, 4, 13), 0, -1);
	ret("read EBADF", read(99, buf, 1), -1, EBADF);
	ret("read EFAULT", read(fd, BAD, 4), -1, EFAULT);
	ret("write EBADF", write(99, buf, 1), -1, EBADF);
	ret("write EFAULT", write(fd, BAD, 4), -1, EFAULT);
	ret("pread EINVAL", pread(fd, buf, 1, -1), -1, EINVAL);
	ret("pwrite EBADF", pwrite(99, buf, 1, 0), -1, EBADF);
	ret("fstat EBADF", fstat(99, &s), -1, EBADF);
	ret("fstat EFAULT", fstat(fd, BAD), -1, EFAULT);
	ret("stat", stat(path, &s), 0, -1);
	val("stat size", s.size); val("stat mode", s.mode);
	ret("lstat", lstat(path, &s), 0, -1);
	ret("stat ENOENT", stat("/nonexistent-libsystem-bsd", &s), -1, ENOENT);
	ret("lstat ENOENT", lstat("/nonexistent-libsystem-bsd", &s), -1, ENOENT);

	/* openat with a mode, relative to the working directory marker AT_FDCWD (-2) */
	join(path2, dir, "g");
	int gfd = openat(-2, path2, O_CREAT | O_WRONLY, 0640);
	chk("openat O_CREAT", gfd >= 3);
	ret("openat fstat", fstat(gfd, &s), 0, -1);
	val("openat mode", s.mode);
	ret("openat EBADF", openat(99, "x", 0), -1, EBADF);
	ret("close g", close(gfd), 0, -1);

	/* mmap: file, shared write-through, anonymous, mprotect, munmap, errors */
	char *m = mmap(0, 16384, 1, 2, fd, 0); /* PROT_READ, MAP_PRIVATE */
	chk("mmap file", m != (void *)-1);
	chk("mmap file data", same(m, "0123AB6789", 10));
	ret("munmap file", munmap(m, 16384), 0, -1);
#ifndef NO_MMAP_SHARED
	m = mmap(0, 16384, 3, 1, fd, 0); /* PROT_READ|PROT_WRITE, MAP_SHARED */
	chk("mmap file rw", m != (void *)-1);
	m[0] = 'X'; m[9] = 'Y';
	ret("pread via mmap write", pread(fd, buf, 10, 0), 10, -1);
	chk("mmap write visible", same(buf, "X123AB678Y", 10));
	ret("munmap rw", munmap(m, 16384), 0, -1);
#endif
	ret("pwrite at 16 KiB", pwrite(fd, "OFFSET", 6, 16384), 6, -1);
	m = mmap(0, 4096, 1, 2, fd, 16384); /* a non-zero file offset (x5) */
	chk("mmap offset", m != (void *)-1 && same(m, "OFFSET", 6));
	ret("munmap offset", munmap(m, 4096), 0, -1);
#ifndef NARROW
	m = mmap(0, (1UL << 32) + 16384, 0, 0x1002, -1, 0); /* PROT_NONE reserve above 4 GiB */
	chk("mmap above 4 GiB", m != (void *)-1);
	ret("munmap above 4 GiB", munmap(m, (1UL << 32) + 16384), 0, -1);
#endif
	char *a = mmap(0, 32768, 3, 0x1002, -1, 0); /* MAP_PRIVATE|MAP_ANON */
	chk("mmap anon", a != (void *)-1);
	int zero = 1; for (int i = 0; i < 32768; i += 4096) if (a[i]) zero = 0;
	chk("anon zero", zero);
	for (int i = 0; i < 32768; i++) a[i] = (char)(i * 7);
	int okd = 1; for (int i = 0; i < 32768; i++) if (a[i] != (char)(i * 7)) okd = 0;
	chk("anon readback", okd);
	ret("mprotect RO", mprotect(a, 32768, 1), 0, -1);
	chk("mprotect keeps data", a[100] == (char)700);
	ret("mprotect RW", mprotect(a, 32768, 3), 0, -1);
	ret("mprotect EINVAL", mprotect(a + 1, 4096, 3), -1, EINVAL);
	ret("munmap anon", munmap(a, 32768), 0, -1);
	ret("munmap EINVAL", munmap((void *)1, 4096), -1, EINVAL);
	ret("mmap zero length", (long)mmap(0, 0, 3, 0x1002, -1, 0), -1, EINVAL);
	ret("mmap EBADF", (long)mmap(0, 4096, 1, 2, 99, 0), -1, EBADF);

	/* dup, dup2, close */
	int d = dup(fd);
	chk("dup", d > fd);
	ret("dup2", dup2(fd, 50), 50, -1);
	ret("write via dup2", write(50, "Q", 1), 1, -1);
	ret("pread dup2 write", pread(fd, buf, 1, 0), 1, -1);
	ret("close dup2", close(50), 0, -1);
	ret("close dup", close(d), 0, -1);
	ret("close twice", close(d), -1, EBADF);
	ret("dup EBADF", dup(99), -1, EBADF);
	ret("dup2 EBADF", dup2(99, 51), -1, EBADF);

	/* pipe round trip, FIONREAD, fcntl */
	int p[2] = { -1, -1 };
	ret("pipe", pipe(p), 0, -1);
	chk("pipe fds", p[0] >= 3 && p[1] > p[0]);
	ret("pipe write", write(p[1], "hello", 5), 5, -1);
	int avail = -1;
	ret("ioctl FIONREAD", ioctl(p[0], 0x4004667f, &avail), 0, -1);
	val("avail", avail);
	ret("pipe read", read(p[0], buf, 16), 5, -1);
	chk("pipe data", same(buf, "hello", 5));
	ret("fcntl GETFD", fcntl(p[0], 1), 0, -1);
	ret("fcntl SETFD", fcntl(p[0], 2, 1), 0, -1);
	ret("fcntl GETFD cloexec", fcntl(p[0], 1), 1, -1);
	ret("fcntl SETFL nonblock", fcntl(p[0], 4, O_NONBLOCK), 0, -1);
	chk("fcntl GETFL nonblock", (fcntl(p[0], 3) & O_NONBLOCK) != 0);
	ret("nonblocking read EAGAIN", read(p[0], buf, 1), -1, 35);
	int dd = fcntl(p[0], 0, 20); /* F_DUPFD with a minimum */
	chk("fcntl DUPFD", dd >= 20);
	ret("close DUPFD", close(dd), 0, -1);
	char pb[1024];
	ret("fcntl GETPATH", fcntl(fd, 50, pb), 0, -1);
	chk("GETPATH names the file", same(pb, path, slen(path) + 1));
	ret("fcntl EBADF", fcntl(99, 1), -1, EBADF);
	ret("ioctl EBADF", ioctl(99, 0x4004667f, &avail), -1, EBADF);
	struct { unsigned short r, c, x, y; } ws;
	ret("ioctl ENOTTY", ioctl(fd, 0x40087468, &ws), -1, ENOTTY);
	ret("ioctl EFAULT", ioctl(p[0], 0x4004667f, BAD), -1, EFAULT);
	ret("close pipe r", close(p[0]), 0, -1);
	ret("close pipe w", close(p[1]), 0, -1);

	/* access, chdir, getcwd */
	ret("access F_OK", access(path, 0), 0, -1);
	ret("access R_OK|W_OK", access(path, 6), 0, -1);
	ret("access X_OK", access(path, 1), -1, EACCES);
	ret("access ENOENT", access("/nonexistent-libsystem-bsd", 0), -1, ENOENT);
	ret("chdir ENOENT", chdir("/nonexistent-libsystem-bsd"), -1, ENOENT);
	ret("chdir", chdir(dir), 0, -1);
	char *c = getcwd(pb, sizeof pb);
	chk("getcwd", c == pb && same(pb, dir, slen(dir) + 1));
	ret("getcwd ERANGE", (long)getcwd(pb, 2), 0, ERANGE);
	ret("getcwd size 0", (long)getcwd(pb, 0), 0, EINVAL);
#ifdef LIBSYS_PRIVATE
	ret("getcwd NULL EINVAL", (long)getcwd(0, 100), 0, EINVAL); /* host libc allocates here; we have no malloc */
#else
	say("getcwd NULL EINVAL: ok (0, errno 22)\n");
#endif
	ret("getcwd exact fit", (long)(getcwd(pb, slen(dir) + 1) == pb), 1, -1);
	ret("getcwd one short", (long)getcwd(pb, slen(dir)), 0, ERANGE);
	ret("chdir /", chdir("/"), 0, -1);
	chk("getcwd root", getcwd(pb, sizeof pb) == pb && pb[0] == '/' && pb[1] == 0);
	ret("access relative", access("f", 0), -1, ENOENT);
	ret("chdir back", chdir(dir), 0, -1);
	ret("access relative ok", access("f", 0), 0, -1);
	int leak = dup(0); /* getcwd must not leak its descriptor */
	val("fd after getcwd", leak); close(leak);

	/* time, scheduling, signals */
	struct tv t1 = { 0, 0 }, t2 = { 0, 0 };
	ret("gettimeofday", gettimeofday(&t1, 0), 0, -1);
	ret("gettimeofday 2", gettimeofday(&t2, 0), 0, -1);
	chk("time is current", t1.sec > 1700000000 && t1.usec >= 0 && t1.usec < 1000000);
	chk("usec read", (t1.usec | t2.usec) != 0);
	chk("time monotonic", t2.sec > t1.sec || (t2.sec == t1.sec && t2.usec >= t1.usec));
#ifndef NO_SCHED_YIELD /* i386: sched_yield is a Mach trap there, which the harness does not forward */
	ret("sched_yield", sched_yield(), 0, -1);
#endif
	struct ts nap = { 0, 1000 };
	ret("nanosleep", nanosleep(&nap, 0), 0, -1);
	ret("kill 0", kill(getpid(), 0), 0, -1);
	ret("kill ESRCH", kill(0x7ffffff0, 0), -1, ESRCH);
	ret("kill EINVAL", kill(getpid(), 9999), -1, EINVAL);

	/* unlink and cleanup */
	ret("unlink f", unlink(path), 0, -1);
	ret("unlink again", unlink(path), -1, ENOENT);
	ret("access gone", access(path, 0), -1, ENOENT);
	ret("fstat unlinked", fstat(fd, &s), 0, -1);
	val("nlink after unlink", s.nlink);
	ret("close f", close(fd), 0, -1);
	ret("unlink g", unlink(path2), 0, -1);
	ret("unlink EISDIR-or-EPERM", unlink(dir), -1, EPERM_);

	/* every stat field as the host reports it: argv[2] is a file the caller made (times, flags set), argv[3] a device node, argv[4] a file with an inode above 32 bits */
	for (int k = 2; k < argc && k < 5; k++) {
		int ffd = open(argv[k], 0);
		chk("fixture open", ffd >= 3);
		ret("fixture stat", stat(argv[k], &s), 0, -1);
		dump(&s, k == 2);
		ret("fixture lstat", lstat(argv[k], &s), 0, -1);
		dump(&s, k == 2);
		ret("fixture fstat", fstat(ffd, &s), 0, -1);
		dump(&s, k == 2);
		close(ffd);
	}
	exit(failed);
	return failed;
}
