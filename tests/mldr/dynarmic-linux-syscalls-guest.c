/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Linux AArch64 system calls of each class the ARM64 backend forwards through
// its generic table or handles itself: extended attributes, vectored and
// zero-copy I/O, event descriptors, timers, process identity and limits,
// scheduling, memory, System V IPC, sockets, ioctl and fcntl commands,
// new processes, and the calls that fail by design. A freestanding static
// program: it uses Linux system calls only (x8 and svc #0) and exits with the
// number of the first failed check, or 0 after printing PASS.

typedef unsigned long u64;
typedef unsigned int u32;
typedef unsigned short u16;

void* memset(void* d, int c, unsigned long n)
{
	unsigned char* p = d;
	while (n--)
		*p++ = (unsigned char)c;
	return d;
}

void* memcpy(void* d, const void* s, unsigned long n)
{
	unsigned char* p = d;
	const unsigned char* q = s;
	while (n--)
		*p++ = *q++;
	return d;
}

static int same(const void* a, const void* b, unsigned long n)
{
	const unsigned char *p = a, *q = b;
	while (n--)
		if (*p++ != *q++)
			return 0;
	return 1;
}

static long sc(long n, long a, long b, long c, long d, long e, long f)
{
	register long x8 __asm__("x8") = n;
	register long x0 __asm__("x0") = a;
	register long x1 __asm__("x1") = b;
	register long x2 __asm__("x2") = c;
	register long x3 __asm__("x3") = d;
	register long x4 __asm__("x4") = e;
	register long x5 __asm__("x5") = f;
	__asm__ volatile("svc #0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5) : "memory");
	return x0;
}

#define S0(n) sc(n, 0, 0, 0, 0, 0, 0)
#define S1(n, a) sc(n, (long)(a), 0, 0, 0, 0, 0)
#define S2(n, a, b) sc(n, (long)(a), (long)(b), 0, 0, 0, 0)
#define S3(n, a, b, c) sc(n, (long)(a), (long)(b), (long)(c), 0, 0, 0)
#define S4(n, a, b, c, d) sc(n, (long)(a), (long)(b), (long)(c), (long)(d), 0, 0)
#define S5(n, a, b, c, d, e) sc(n, (long)(a), (long)(b), (long)(c), (long)(d), (long)(e), 0)
#define S6(n, a, b, c, d, e, f) sc(n, (long)(a), (long)(b), (long)(c), (long)(d), (long)(e), (long)(f))

enum {
	NR_setxattr = 5, NR_getxattr = 8, NR_listxattr = 11, NR_removexattr = 14, NR_getcwd = 17,
	NR_epoll_create1 = 20, NR_epoll_ctl = 21, NR_inotify_init1 = 26, NR_inotify_add_watch = 27,
	NR_inotify_rm_watch = 28, NR_fcntl = 25, NR_ioctl = 29, NR_openat = 56, NR_close = 57, NR_pipe2 = 59,
	NR_read = 63, NR_write = 64, NR_readv = 65, NR_writev = 66, NR_preadv = 69, NR_pwritev = 70,
	NR_sendfile = 71, NR_pselect6 = 72, NR_timerfd_create = 85, NR_timerfd_settime = 86,
	NR_timerfd_gettime = 87, NR_capget = 90, NR_personality = 92, NR_exit = 93, NR_waitid = 95,
	NR_set_tid_address = 96, NR_set_robust_list = 99, NR_io_setup = 0, NR_io_destroy = 1,
	NR_timer_create = 107, NR_timer_gettime = 108, NR_timer_settime = 110, NR_timer_delete = 111,
	NR_clock_getres = 114, NR_ptrace = 117, NR_sched_getscheduler = 120, NR_sched_getaffinity = 123,
	NR_sched_get_priority_max = 125, NR_sched_rr_get_interval = 127, NR_getresuid = 148, NR_times = 153,
	NR_getgroups = 158, NR_getrlimit = 163, NR_setrlimit = 164, NR_prctl = 167, NR_getuid = 174,
	NR_gettid = 178, NR_msgget = 186, NR_msgctl = 187, NR_msgrcv = 188, NR_msgsnd = 189, NR_semget = 190,
	NR_semctl = 191, NR_semop = 193, NR_shmget = 194, NR_shmctl = 195, NR_shmat = 196, NR_shmdt = 197,
	NR_socketpair = 199, NR_brk = 214, NR_munmap = 215, NR_mremap = 216, NR_clone = 220, NR_mmap = 222,
	NR_msync = 227, NR_mlock = 228, NR_munlock = 229, NR_mincore = 232, NR_recvmmsg = 243,
	NR_sendmmsg = 269, NR_sched_getattr = 275, NR_execveat = 281, NR_membarrier = 283,
	NR_copy_file_range = 285, NR_pkey_mprotect = 288, NR_pkey_alloc = 289, NR_memfd_create = 279,
	NR_statx = 291, NR_rseq = 293, NR_close_range = 436, NR_faccessat2 = 439, NR_epoll_pwait2 = 441,
	NR_nanosleep = 101, NR_tgkill = 131, NR_rt_sigaction = 134, NR_rt_sigprocmask = 135, NR_rt_sigpending = 136,
	NR_rt_sigtimedwait = 137, NR_getpid = 172, NR_wait4 = 260,
};

#define ENOENT 2
#define EPERM 1
#define EINTR 4
#define EAGAIN 11
#define EFAULT 14
#define EINVAL 22
#define ENOTTY 25
#define ENOSPC 28
#define ENOSYS 38
#define EOPNOTSUPP 95
#define AT_FDCWD (-100)

struct timespec { long sec, nsec; };
struct itimerspec { struct timespec interval, value; };
struct iovec { void* base; u64 len; };

static void say(const char* text)
{
	u64 n = 0;
	while (text[n])
		n++;
	S3(NR_write, 1, text, n);
}

static int failed;
#define CHECK(id, c) do { if (!failed && !(c)) failed = (id); } while (0)

static int memfd(void)
{
	return (int)S2(NR_memfd_create, "guest", 0);
}

static void files(void)
{
	char cwd[512];
	long n = S2(NR_getcwd, cwd, sizeof(cwd));
	CHECK(1, n > 1 && cwd[0] == '/');

	// extended attributes on a file (a file system without user attributes may decline)
	const char* path = "/tmp/arm64-linux-syscalls";
	int fd = (int)S4(NR_openat, AT_FDCWD, path, 0102 /* O_CREAT | O_RDWR */, 0600);
	CHECK(2, fd >= 0);
	long r = S5(NR_setxattr, path, "user.arm64", "value", 5, 0);
	if (r != -EOPNOTSUPP) {
		char value[16] = { 0 }, names[64] = { 0 };
		CHECK(3, r == 0);
		CHECK(4, S4(NR_getxattr, path, "user.arm64", value, sizeof(value)) == 5 && same(value, "value", 5));
		CHECK(5, S3(NR_listxattr, path, names, sizeof(names)) == 11 && same(names, "user.arm64", 11));
		CHECK(6, S2(NR_removexattr, path, "user.arm64") == 0);
	}
	S1(NR_close, fd);
	S3(35 /* unlinkat */, AT_FDCWD, path, 0);

	// statx's layout is the same in every ABI: the mode at offset 28
	unsigned char stx[256];
	memset(stx, 0xff, sizeof(stx));
	CHECK(7, S5(NR_statx, AT_FDCWD, "/", 0, 0x7ff, stx) == 0 && (*(u16*)(stx + 28) & 0170000) == 0040000);
	CHECK(8, S4(NR_faccessat2, AT_FDCWD, "/", 4 /* R_OK */, 0) == 0);
}

static void vectored(void)
{
	int fds[2];
	CHECK(10, S2(NR_pipe2, fds, 0) == 0);
	struct iovec out[2] = { { "abc", 3 }, { "defgh", 5 } };
	CHECK(11, S3(NR_writev, fds[1], out, 2) == 8);
	char a[4] = { 0 }, b[8] = { 0 };
	struct iovec in[2] = { { a, 4 }, { b, 8 } };
	CHECK(12, S3(NR_readv, fds[0], in, 2) == 8 && same(a, "abcd", 4) && same(b, "efgh", 4));

	// positioned vectors on a memory file, then sendfile and copy_file_range from it
	int m = memfd(), m2 = memfd();
	CHECK(13, m >= 0 && m2 >= 0);
	CHECK(14, S4(NR_pwritev, m, out, 2, 0) == 8);
	memset(a, 0, 4);
	struct iovec one = { a, 3 };
	CHECK(15, S4(NR_preadv, m, &one, 1, 3) == 3 && same(a, "def", 3));
	long offset = 2;
	CHECK(16, S4(NR_sendfile, fds[1], m, &offset, 4) == 4 && offset == 6);
	memset(b, 0, 8);
	CHECK(17, S3(NR_read, fds[0], b, 8) == 4 && same(b, "cdef", 4));
	long from = 0, to = 0;
	CHECK(18, S6(NR_copy_file_range, m, &from, m2, &to, 8, 0) == 8 && from == 8 && to == 8);

	// pselect6 sees the readable end; the timespec is untouched on a ready set
	u64 set[1] = { 1ul << fds[0] };
	struct timespec timeout = { 1, 0 };
	CHECK(19, S3(NR_write, fds[1], "x", 1) == 1);
	CHECK(20, S6(NR_pselect6, fds[0] + 1, set, 0, 0, &timeout, 0) == 1 && set[0] == 1ul << fds[0]);

	// epoll_pwait2 with a zero timespec
	int ep = (int)S1(NR_epoll_create1, 0);
	struct { u32 events; u32 pad; u64 data; } ev = { 1 /* EPOLLIN */, 0, 77 }, got[2];
	CHECK(21, ep >= 0 && S4(NR_epoll_ctl, ep, 1 /* ADD */, fds[0], &ev) == 0);
	struct timespec zero = { 0, 0 };
	CHECK(22, S6(NR_epoll_pwait2, ep, got, 2, &zero, 0, 8) == 1 && got[0].data == 77);

	// fcntl and ioctl commands
	CHECK(23, S3(NR_fcntl, fds[0], 1032 /* F_GETPIPE_SZ */, 0) > 0);
	struct { short type, whence; long start, len; int pid; } lock = { 1 /* F_WRLCK */, 0, 0, 4, 0 };
	CHECK(24, S3(NR_fcntl, m, 6 /* F_SETLK */, &lock) == 0);
	lock.type = 1;
	lock.pid = 12345;
	CHECK(25, S3(NR_fcntl, m, 5 /* F_GETLK */, &lock) == 0 && lock.type == 2 /* F_UNLCK: our own lock */);
	int on = 1;
	CHECK(26, S3(NR_ioctl, fds[0], 0x5421 /* FIONBIO */, &on) == 0);
	CHECK(27, S3(NR_read, fds[0], b, 8) == 1 && S3(NR_read, fds[0], b, 8) == -11 /* EAGAIN */);
	unsigned short winsize[4];
	CHECK(28, S3(NR_ioctl, m, 0x5413 /* TIOCGWINSZ */, winsize) == -ENOTTY);

	CHECK(29, S3(NR_close_range, ep, ep, 0) == 0 && S1(NR_close, ep) == -9 /* EBADF */);
	S1(NR_close, m);
	S1(NR_close, m2);
	S1(NR_close, fds[0]);
	S1(NR_close, fds[1]);
}

static void events(void)
{
	int in = (int)S1(NR_inotify_init1, 02000000 /* IN_CLOEXEC */);
	CHECK(30, in >= 0);
	int watch = (int)S3(NR_inotify_add_watch, in, "/", 0x100 /* IN_CREATE */);
	CHECK(31, watch >= 0 && S2(NR_inotify_rm_watch, in, watch) == 0);
	S1(NR_close, in);

	int t = (int)S2(NR_timerfd_create, 1 /* CLOCK_MONOTONIC */, 0);
	struct itimerspec set = { { 0, 0 }, { 100, 0 } }, now;
	CHECK(32, t >= 0 && S4(NR_timerfd_settime, t, 0, &set, 0) == 0);
	CHECK(33, S2(NR_timerfd_gettime, t, &now) == 0 && now.value.sec > 90 && now.value.sec <= 100);
	S1(NR_close, t);

	struct timespec res = { 0, 0 };
	CHECK(34, S2(NR_clock_getres, 1, &res) == 0 && res.sec == 0 && res.nsec > 0);
	// a POSIX timer that signals nothing (SIGEV_NONE)
	struct { u64 value; int signo, notify; char pad[48]; } sev = { 0, 0, 1, { 0 } };
	int id = -1;
	CHECK(35, S3(NR_timer_create, 1, &sev, &id) == 0 && id >= 0);
	CHECK(36, S4(NR_timer_settime, id, 0, &set, 0) == 0);
	CHECK(37, S2(NR_timer_gettime, id, &now) == 0 && now.value.sec > 90);
	CHECK(38, S1(NR_timer_delete, id) == 0);
}

static void identity(void)
{
	u32 r = 1, e = 1, s = 1;
	const long uid = S0(NR_getuid);
	CHECK(40, S3(NR_getresuid, &r, &e, &s) == 0 && r == (u32)uid);
	CHECK(41, S2(NR_getgroups, 0, 0) >= 0);
	long tms[4];
	CHECK(42, S1(NR_times, tms) >= 0);
	unsigned long limit[2] = { 0, 0 };
	CHECK(43, S2(NR_getrlimit, 7 /* RLIMIT_NOFILE */, limit) == 0 && limit[0] > 0);
	CHECK(44, S2(NR_setrlimit, 7, limit) == 0);
	char name[16] = { 0 };
	CHECK(45, S2(NR_prctl, 15 /* PR_SET_NAME */, "arm64-guest") == 0);
	CHECK(46, S2(NR_prctl, 16 /* PR_GET_NAME */, name) == 0 && same(name, "arm64-guest", 12));
	CHECK(47, S1(NR_personality, 0xffffffff) >= 0);
	u32 header[2] = { 0x20080522 /* _LINUX_CAPABILITY_VERSION_3 */, 0 }, caps[6];
	CHECK(48, S2(NR_capget, header, caps) == 0);
	unsigned long mask[16] = { 0 };
	CHECK(49, S3(NR_sched_getaffinity, 0, sizeof(mask), mask) > 0 && mask[0] != 0);
	CHECK(50, S1(NR_sched_getscheduler, 0) >= 0 && S1(NR_sched_get_priority_max, 1 /* SCHED_FIFO */) == 99);
	struct timespec quantum;
	CHECK(51, S2(NR_sched_rr_get_interval, 0, &quantum) == 0);
	u32 attr[14];
	CHECK(52, S4(NR_sched_getattr, 0, attr, sizeof(attr), 0) == 0 && attr[0] == sizeof(attr));
	CHECK(53, S1(NR_membarrier, 0 /* QUERY */) >= 0);
	unsigned long ctx = 0;
	CHECK(54, S2(NR_io_setup, 1, &ctx) == 0 && ctx && S1(NR_io_destroy, ctx) == 0);
}

static void memory(void)
{
	const long page = 4096;
	char* p = (char*)S6(NR_mmap, 0, 4 * page, 3 /* RW */, 0x22 /* PRIVATE | ANONYMOUS */, -1, 0);
	CHECK(60, (long)p > 0);
	p[0] = 1;
	CHECK(61, S2(NR_mlock, p, page) == 0 && S2(NR_munlock, p, page) == 0);
	CHECK(62, S3(NR_msync, p, page, 4 /* MS_SYNC */) == 0);
	unsigned char vec[4] = { 9, 9, 9, 9 };
	CHECK(63, S3(NR_mincore, p, 4 * page, vec) == 0 && (vec[0] & 1));
	CHECK(64, S5(NR_mremap, p, 4 * page, 2 * page, 0, 0) == (long)p);
	CHECK(65, S5(NR_mremap, p, 2 * page, 8 * page, 0, 0) == -12 /* ENOMEM */);
	CHECK(66, S4(NR_pkey_mprotect, p, page, 1 /* PROT_READ */, -1) == 0);
	CHECK(67, S2(NR_pkey_alloc, 0, 0) == -ENOSPC);
	CHECK(68, S2(NR_munmap, p, 2 * page) == 0);
	// unmapped ranges are refused
	CHECK(69, S2(NR_mlock, p, page) == -12);

	// System V shared memory, semaphores and messages
	int shm = (int)S3(NR_shmget, 0 /* IPC_PRIVATE */, 8192, 01600);
	CHECK(70, shm >= 0);
	char* a = (char*)S3(NR_shmat, shm, 0, 0);
	char* b = (char*)S3(NR_shmat, shm, 0, 0);
	CHECK(71, (long)a > 0 && (long)b > 0 && a != b);
	a[100] = 42;
	CHECK(72, b[100] == 42);
	CHECK(73, S1(NR_shmdt, a) == 0 && S1(NR_shmdt, b) == 0 && S1(NR_shmdt, b) == -22 /* EINVAL */);
	CHECK(74, S3(NR_shmctl, shm, 0 /* IPC_RMID */, 0) == 0);
	int sem = (int)S3(NR_semget, 0, 1, 01600);
	struct { u16 num; short op, flags; } up = { 0, 2, 0 }, down = { 0, -1, 0 };
	CHECK(75, sem >= 0 && S3(NR_semop, sem, &up, 1) == 0 && S3(NR_semop, sem, &down, 1) == 0);
	CHECK(76, S3(NR_semctl, sem, 0, 12 /* GETVAL */) == 1);
	CHECK(77, S3(NR_semctl, sem, 0, 0 /* IPC_RMID */) == 0);
	int q = (int)S2(NR_msgget, 0, 01600);
	struct { long type; char text[8]; } msg = { 3, "message" }, back = { 0, { 0 } };
	CHECK(78, q >= 0 && S4(NR_msgsnd, q, &msg, 8, 0) == 0);
	CHECK(79, S5(NR_msgrcv, q, &back, 8, 0, 0) == 8 && back.type == 3 && same(back.text, "message", 8));
	CHECK(80, S3(NR_msgctl, q, 0, 0) == 0);
}

static void sockets(void)
{
	int sv[2];
	CHECK(90, S4(NR_socketpair, 1 /* AF_UNIX */, 2 /* SOCK_DGRAM */, 0, sv) == 0);
	struct iovec parts[2] = { { "one", 3 }, { "three", 5 } };
	struct mmsg { void* name; u32 namelen, pad0; struct iovec* iov; u64 iovlen; void* control; u64 controllen;
		int flags, pad1; u32 len, pad2; } out[2], in[2];
	memset(out, 0, sizeof(out));
	out[0].iov = &parts[0];
	out[0].iovlen = 1;
	out[1].iov = &parts[1];
	out[1].iovlen = 1;
	CHECK(91, sizeof(struct mmsg) == 64);
	CHECK(92, S4(NR_sendmmsg, sv[0], out, 2, 0) == 2 && out[0].len == 3 && out[1].len == 5);
	char r0[8] = { 0 }, r1[8] = { 0 };
	struct iovec back[2] = { { r0, 8 }, { r1, 8 } };
	memset(in, 0, sizeof(in));
	in[0].iov = &back[0];
	in[0].iovlen = 1;
	in[1].iov = &back[1];
	in[1].iovlen = 1;
	CHECK(93, S5(NR_recvmmsg, sv[1], in, 2, 0x40 /* MSG_DONTWAIT */, 0) == 2 && in[1].len == 5 &&
		same(r0, "one", 3) && same(r1, "three", 5));
	S1(NR_close, sv[0]);
	S1(NR_close, sv[1]);
}

static void processes(void)
{
	// a new process, waited for with waitid
	long child = S5(NR_clone, 17 /* SIGCHLD */, 0, 0, 0, 0);
	if (child == 0)
		S1(NR_exit, 7);
	CHECK(100, child > 0);
	unsigned char info[128];
	memset(info, 0, sizeof(info));
	CHECK(101, S5(NR_waitid, 1 /* P_PID */, child, info, 4 /* WEXITED */, 0) == 0);
	// siginfo: si_signo 0, si_code 8 (int at 8: CLD_EXITED = 1), si_pid 16, si_status 24
	CHECK(102, *(int*)(info + 0) == 17 && *(int*)(info + 8) == 1 && *(int*)(info + 16) == (int)child &&
		*(int*)(info + 24) == 7);
	char* const none[] = { 0 };
	CHECK(103, S5(NR_execveat, AT_FDCWD, "/nonexistent-arm64", none, none, 0) == -ENOENT);

	// the calls that cannot apply fail as documented
	CHECK(104, S4(NR_rseq, 0, 0, 0, 0) == -ENOSYS);
	CHECK(105, S2(NR_set_robust_list, 0, 24) == -ENOSYS);
	CHECK(106, S4(NR_ptrace, 0, 0, 0, 0) == -EPERM);
	CHECK(107, S1(NR_brk, 0) == 0);
	CHECK(108, S1(NR_set_tid_address, 0) == S0(NR_gettid));
}

static volatile int handler_runs;

static void on_signal(int signum)
{
	(void)signum;
	handler_runs++;
}

// a child that sends its parent the signal a moment later
static long send_later(int signum)
{
	const long parent = S0(NR_getpid);
	const long child = S5(NR_clone, 17 /* SIGCHLD */, 0, 0, 0, 0);
	if (child == 0) {
		const struct timespec wait = { 0, 200000000 };
		S2(NR_nanosleep, &wait, 0);
		S3(NR_tgkill, parent, parent, signum);
		S1(NR_exit, 0);
	}
	return child;
}

static void signals(void)
{
#define BIT(signum) (1ul << ((signum) - 1))
	enum { USR1 = 10, SEGV = 11, USR2 = 12 };
	const struct timespec now = { 0, 0 }, ten_seconds = { 10, 0 }, bad = { 0, -1 };
	const u64 set = BIT(USR1) | BIT(SEGV);
	const long self = S0(NR_getpid);
	unsigned char info[128];
	u64 pending = 0;
	CHECK(110, S4(NR_rt_sigprocmask, 0 /* SIG_BLOCK */, &set, 0, 8) == 0);

	// nothing pending, and calls that are wrong
	CHECK(111, S4(NR_rt_sigtimedwait, &set, 0, &now, 8) == -EAGAIN);
	CHECK(112, S4(NR_rt_sigtimedwait, &set, 0, &bad, 8) == -EINVAL);
	CHECK(113, S4(NR_rt_sigtimedwait, &set, 0, &now, 4) == -EINVAL);
	CHECK(114, S4(NR_rt_sigtimedwait, 8, 0, &now, 8) == -EFAULT);

	// a pending signal is taken without its handler, and is not pending any more
	S3(NR_tgkill, self, self, USR1);
	memset(info, 0, sizeof(info));
	CHECK(115, S4(NR_rt_sigtimedwait, &set, info, &now, 8) == USR1 && *(int*)info == USR1 && *(int*)(info + 16) == (int)self);
	CHECK(116, S2(NR_rt_sigpending, &pending, 8) == 0 && !(pending & BIT(USR1)));
	// SIGSEGV is one the backend keeps itself
	S3(NR_tgkill, self, self, SEGV);
	memset(info, 0, sizeof(info));
	CHECK(117, S4(NR_rt_sigtimedwait, &set, info, 0, 8) == SEGV && *(int*)info == SEGV);
	CHECK(118, S4(NR_rt_sigtimedwait, &set, 0, &now, 8) == -EAGAIN);

	// signals that come during the wait
	CHECK(119, send_later(USR1) > 0 && S4(NR_rt_sigtimedwait, &set, 0, &ten_seconds, 8) == USR1);
	CHECK(120, send_later(SEGV) > 0 && S4(NR_rt_sigtimedwait, &set, 0, 0, 8) == SEGV);

	// one outside the set runs its handler and ends the wait, also with SA_RESTART
	struct { void (*handler)(int); u32 flags, pad; u64 restorer, mask; } action = { on_signal, 0x10000000, 0, 0, 0 };
	CHECK(121, S4(NR_rt_sigaction, USR2, &action, 0, 8) == 0);
	CHECK(122, send_later(USR2) > 0 && S4(NR_rt_sigtimedwait, &set, 0, &ten_seconds, 8) == -EINTR && handler_runs == 1);
	while (S4(NR_wait4, -1, 0, 0, 0) > 0)
		;
	S4(NR_rt_sigprocmask, 1 /* SIG_UNBLOCK */, &set, 0, 8);
}

__attribute__((noreturn)) void _start(void)
{
	files();
	vectored();
	events();
	identity();
	memory();
	sockets();
	processes();
	signals();
	if (!failed)
		say("PASS\n");
	S1(94 /* exit_group */, failed);
	__builtin_unreachable();
}
