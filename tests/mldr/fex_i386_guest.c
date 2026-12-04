/* A freestanding static i386 Linux program (no libc, raw `int $0x80`) that uses the syscalls the shim translates for
 * 32-bit guests: files, mmap2 (including the page at 0xffff0000), brk, clock_gettime, nanosleep, uname,
 * set_thread_area with a %gs segment, and one call that is not translated (futex), which must return -ENOSYS.
 * Run with tests/mldr/fex_i386_run (see build-fex-i386-run.sh). It prints one line per step and exits 0 when all went
 * as expected. */
typedef unsigned int u32;
typedef int i32;

static long sys6(long n, long a, long b, long c, long d, long e, long f)
{
	long r;
	__asm__ volatile("push %%ebp; mov %7, %%ebp; int $0x80; pop %%ebp"
	                 : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c), "S"(d), "D"(e), "m"(f) : "memory");
	return r;
}
#define sys3(n, a, b, c) sys6((n), (long)(a), (long)(b), (long)(c), 0, 0, 0)

#define NR_EXIT_GROUP 252
#define NR_READ 3
#define NR_WRITE 4
#define NR_OPEN 5
#define NR_CLOSE 6
#define NR_UNLINK 10
#define NR_LSEEK 19
#define NR_GETPID 20
#define NR_BRK 45
#define NR_MUNMAP 91
#define NR_UNAME 122
#define NR_NANOSLEEP 162
#define NR_FSTAT64 197
#define NR_FUTEX 240
#define NR_SET_THREAD_AREA 243
#define NR_GET_THREAD_AREA 244
#define NR_CLOCK_GETTIME 265
#define NR_MMAP2 192
#define NR_HARNESS_NESTED_START 0x46455831 /* answered by fex_i386_run, not by a kernel */

static int g_failed;

static int is_err(long r)
{
	return (u32)r >= 0xfffff001u; /* -4095..-1 */
}

static void out(const char* s)
{
	long n = 0;
	while (s[n])
		n++;
	sys3(NR_WRITE, 1, s, n);
}

static void hex(u32 v)
{
	char b[11] = "0x00000000";
	for (int i = 0; i < 8; i++)
		b[9 - i] = "0123456789abcdef"[(v >> (4 * i)) & 15];
	out(b);
}

static void dec(long v)
{
	char b[16];
	int i = 15;
	b[i] = 0;
	int neg = v < 0;
	if (neg)
		v = -v;
	do {
		b[--i] = '0' + v % 10;
		v /= 10;
	} while (v);
	if (neg)
		b[--i] = '-';
	out(b + i);
}

static void check(int ok, const char* what)
{
	out(ok ? "ok: " : "FAIL: ");
	out(what);
	out("\n");
	if (!ok)
		g_failed = 1;
}

static int same(const char* a, const char* b, int n)
{
	for (int i = 0; i < n; i++)
		if (a[i] != b[i])
			return 0;
	return 1;
}

static u32 g_tls[4] = { 0x12345678, 0x9abcdef0, 0, 0 };
static u32 g_tls2[2] = { 0x0badf00d, 0x600df00d };

void _start_c(u32* sp)
{
	out("argc = ");
	dec((long)sp[0]);
	out("\n");

	/* The harness starts a second guest thread from inside this syscall: refused, and this thread must go on. */
	check(sys3(NR_HARNESS_NESTED_START, 0, 0, 0) == 0, "a nested thread start is refused");

	/* Files: create, write, read back, seek, fstat64, unlink. */
	long fd = sys3(NR_OPEN, "t32guest.dat", 0101 | 01000 /* O_CREAT | O_WRONLY | O_TRUNC */, 0644);
	check(fd >= 0 && sys3(NR_WRITE, fd, "hello from i386", 15) == 15 && sys3(NR_CLOSE, fd, 0, 0) == 0, "write a file");
	fd = sys3(NR_OPEN, "t32guest.dat", 0, 0);
	char buf[32];
	check(sys3(NR_LSEEK, fd, 6, 0) == 6 && sys3(NR_READ, fd, buf, 4) == 4 && same(buf, "from", 4), "lseek and read: from");
	u32 st[24]; /* struct stat64 is 96 bytes; st_size is at offset 44 */
	check(sys3(NR_FSTAT64, fd, st, 0) == 0 && st[11] == 15 && st[12] == 0, "fstat64: size 15");
	sys3(NR_CLOSE, fd, 0, 0);
	check(sys3(NR_UNLINK, "t32guest.dat", 0, 0) == 0 && sys3(NR_OPEN, "t32guest.dat", 0, 0) == -2, "unlink, then open gives ENOENT");

	/* Memory: an anonymous page anywhere, one at the top of the 32-bit space, brk. */
	long m = sys6(NR_MMAP2, 0, 8192, 3, 0x22 /* MAP_PRIVATE | MAP_ANONYMOUS */, -1, 0);
	out("mmap2 anonymous at ");
	hex((u32)m);
	out("\n");
	check(!is_err(m) && (u32)m < 0xf0000000u && !((u32)m & 4095), "mmap2 returned a page-aligned address below 0xf0000000");
	if (!is_err(m)) {
		*(volatile char*)m = 7;
		check(*(volatile char*)m == 7 && sys3(NR_MUNMAP, m, 8192, 0) == 0, "use it and munmap it");
	}
	long top = sys6(NR_MMAP2, 0xffff0000u, 4096, 1, 0x22 | 0x100000 /* + MAP_FIXED_NOREPLACE */, -1, 0);
	out("mmap2 fixed at 0xffff0000 -> ");
	hex((u32)top);
	out("\n");
	check((u32)top == 0xffff0000u && *(volatile char*)0xffff0000u == 0, "the page at 0xffff0000 maps and reads as zero");
	u32 b0 = (u32)sys3(NR_BRK, 0, 0, 0);
	u32 b1 = (u32)sys3(NR_BRK, b0 + 8192, 0, 0);
	check(b0 != 0 && b1 == b0 + 8192, "brk grows by 8192");
	*(volatile char*)(b1 - 1) = 1;

	/* Time: two monotonic readings 20 ms apart. */
	i32 t0[2], t1[2], req[2] = { 0, 20 * 1000 * 1000 };
	sys3(NR_CLOCK_GETTIME, 1, t0, 0);
	check(sys3(NR_NANOSLEEP, req, 0, 0) == 0, "nanosleep 20 ms");
	sys3(NR_CLOCK_GETTIME, 1, t1, 0);
	long ms = (long)(t1[0] - t0[0]) * 1000 + (t1[1] - t0[1]) / 1000000;
	out("slept ");
	dec(ms);
	out(" ms\n");
	check(ms >= 19 && ms < 2000, "clock_gettime saw the sleep");

	/* uname, getpid. */
	char un[390];
	check(sys3(NR_UNAME, un, 0, 0) == 0 && same(un, "Linux", 6) && same(un + 260, "i686", 5), "uname: Linux, i686");
	check(sys3(NR_GETPID, 0, 0, 0) > 0, "getpid");

	/* set_thread_area and a %gs segment on the new TLS entry. */
	u32 desc[4] = { (u32)-1, (u32)g_tls, 0xfffff, 0x51 };
	check(sys3(NR_SET_THREAD_AREA, desc, 0, 0) == 0 && desc[0] >= 12 && desc[0] <= 14, "set_thread_area chose an entry");
	out("TLS entry ");
	dec(desc[0]);
	out("\n");
	u32 selector = desc[0] * 8 + 3;
	u32 v0, v1;
	__asm__ volatile("mov %2, %%gs; mov %%gs:0, %0; mov %%gs:4, %1" : "=r"(v0), "=r"(v1) : "r"(selector));
	out("%gs:0 = ");
	hex(v0);
	out(", %gs:4 = ");
	hex(v1);
	out("\n");
	check(v0 == 0x12345678 && v1 == 0x9abcdef0, "%gs addresses from the base set_thread_area was given");

	/* The sequence of Darwin's i386 thread_set_tsd_base: the entry the first call returned again, with the new
	 * base, then a load of %fs (not %gs) with its selector, then get_thread_area to read the descriptor back. */
	u32 desc2[4] = { desc[0], (u32)g_tls2, 0xfffff, 0x51 };
	check(sys3(NR_SET_THREAD_AREA, desc2, 0, 0) == 0 && desc2[0] == desc[0], "set_thread_area with the entry it returned before");
	u32 f0;
	__asm__ volatile("mov %1, %%fs; mov %%fs:0, %0" : "=r"(f0) : "r"(selector));
	check(f0 == 0x0badf00d, "%fs addresses from the rebased entry");
	u32 back[4] = { desc[0], 0, 0, 0 };
	check(sys3(NR_GET_THREAD_AREA, back, 0, 0) == 0 && back[0] == desc[0] && back[1] == (u32)g_tls2 && back[2] == 0xfffff &&
		back[3] == 0x51, "get_thread_area reads the entry back");
	u32 none[4] = { 15, 0, 0, 0 };
	check(sys3(NR_GET_THREAD_AREA, none, 0, 0) == -22, "get_thread_area of an entry outside the TLS range is EINVAL");

	/* A call the shim does not translate: it must say so, loudly, and return ENOSYS. */
	long r = sys6(NR_FUTEX, 0, 0, 0, 0, 0, 0);
	out("futex -> ");
	dec(r);
	out("\n");
	check(r == -38, "futex is not translated and returns -ENOSYS");

	out(g_failed ? "FAILED\n" : "all steps ok\n");
	sys3(NR_EXIT_GROUP, g_failed, 0, 0);
}

__asm__(".globl _start\n_start:\n\tmov %esp, %eax\n\tand $-16, %esp\n\tpush %eax\n\tcall _start_c\n");
