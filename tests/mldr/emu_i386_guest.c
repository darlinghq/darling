/* A freestanding static i386 Linux program (no libc, raw `int $0x80`) that uses the syscalls the shim translates for
 * 32-bit guests: files, mmap2 (including the page at 0xffff0000), brk, clock_gettime, nanosleep, uname,
 * set_thread_area with a %gs segment, and one call that is not translated (iopl), which must return -ENOSYS.
 * Run with tests/mldr/emu_i386_run (see build-emu-i386-run.sh). It prints one line per step and exits 0 when all went
 * as expected. */
typedef unsigned int u32;
typedef int i32;
typedef unsigned char u8;

static long sys6(long n, long a, long b, long c, long d, long e, long f)
{
	long r;
	__asm__ volatile("pushl %7; pushl %%ebp; movl 4(%%esp), %%ebp; int $0x80; popl %%ebp; addl $4, %%esp"
	                 : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c), "S"(d), "D"(e), "m"(f) : "memory", "cc");
	return r;
}
#define sys3(n, a, b, c) sys6((n), (long)(a), (long)(b), (long)(c), 0, 0, 0)

#define NR_EXIT_GROUP 252
#define NR_FORK 2
#define NR_READ 3
#define NR_WRITE 4
#define NR_OPEN 5
#define NR_CLOSE 6
#define NR_WAITPID 7
#define NR_UNLINK 10
#define NR_EXECVE 11
#define NR_LSEEK 19
#define NR_GETPID 20
#define NR_KILL 37
#define NR_PIPE 42
#define NR_BRK 45
#define NR_GETPPID 64
#define NR_MUNMAP 91
#define NR_IOPL 110
#define NR_WAIT4 114
#define NR_UNAME 122
#define NR_MPROTECT 125
#define NR_NANOSLEEP 162
#define NR_MREMAP 163
#define NR_RT_SIGACTION 174
#define NR_RT_SIGPROCMASK 175
#define NR_RT_SIGPENDING 176
#define NR_PREAD64 180
#define NR_PWRITE64 181
#define NR_RT_SIGSUSPEND 179
#define NR_SIGALTSTACK 186
#define NR_UGETRLIMIT 191
#define NR_FSTAT64 197
#define NR_MADVISE 219
#define NR_GETDENTS64 220
#define NR_GETTID 224
#define NR_FUTEX 240
#define NR_SET_THREAD_AREA 243
#define NR_GET_THREAD_AREA 244
#define NR_EPOLL_CTL 255
#define NR_EPOLL_WAIT 256
#define NR_CLOCK_GETTIME 265
#define NR_STATFS64 268
#define NR_TGKILL 270
#define NR_EPOLL_CREATE1 329
#define NR_PIPE2 331
#define NR_MMAP2 192
#define NR_HARNESS_NESTED_START 0x46455831 /* answered by emu_i386_run, not by a kernel */
#define NR_HARNESS_CALLBACK32   0x46455832
#define NR_HARNESS_RET_EDX      0x46455833
#define NR_HARNESS_RET_X87      0x46455834

#define SA_SIGINFO_I386  0x00000004u
#define SA_RESTORER_I386 0x04000000u
#define SA_ONSTACK_I386  0x08000000u
#define SIGUSR1_I386 10
#define SIGSEGV_I386 11
#define SIGUSR2_I386 12

struct __attribute__((packed)) i386_ksigaction {
	u32 handler;
	u32 flags;
	u32 restorer;
	u32 mask_lo;
	u32 mask_hi;
};

struct i386_siginfo_prefix {
	i32 si_signo;
	i32 si_errno;
	i32 si_code;
	u32 field0; /* si_pid (KILL) or si_addr (FAULT) */
	u32 field1;
};

struct i386_ucontext_prefix {
	u32 uc_flags;
	u32 uc_link;
	u32 ss_sp;
	i32 ss_flags;
	u32 ss_size;
	u32 gregs[19]; /* 11=EAX, 14=EIP */
};

__asm__(
	".globl guest_rt_restorer\n"
	"guest_rt_restorer:\n"
	"\tmovl $173, %eax\n"
	"\tint $0x80\n"
);
extern void guest_rt_restorer(void);
extern char segv_fault_insn[];
extern char segv_after_insn[];
extern char ro_fault_insn[];
extern char ro_after_insn[];

static u8 g_altstack[16384] __attribute__((aligned(16)));
static volatile int g_usr1_hits, g_usr1_ok, g_usr2_hits, g_segv_hits, g_segv_ok, g_ro_hits;
static volatile u32 g_expected_pid, g_ro_addr;

static void on_usr1(int sig, const struct i386_siginfo_prefix* info, const struct i386_ucontext_prefix* uc)
{
	u32 sp_var = 0;
	u32 sp_addr = (u32)&sp_var;
	u32 lo = (u32)g_altstack;
	u32 hi = lo + sizeof(g_altstack);
	g_usr1_hits++;
	g_usr1_ok = (sig == SIGUSR1_I386 && info && info->si_signo == SIGUSR1_I386 &&
		info->field0 == g_expected_pid && uc && sp_addr >= lo && sp_addr < hi);
}

static void on_usr2(int sig)
{
	if (sig == SIGUSR2_I386)
		g_usr2_hits++;
}

extern char spin_until_eax_edited_end[];
__asm__(
	".globl spin_until_eax_edited\n"
	"spin_until_eax_edited:\n"
	"\tcmpl $0x22222222, %eax\n"
	"\tjne spin_until_eax_edited\n"
	"\tret\n"
	".globl spin_until_eax_edited_end\n"
	"spin_until_eax_edited_end:\n"
);
extern void spin_until_eax_edited(void);

static volatile int g_jit_usr1_hits;
static void on_jit_usr1(int sig, const struct i386_siginfo_prefix* info, struct i386_ucontext_prefix* uc)
{
	(void)info;
	if (sig == SIGUSR1_I386 && uc &&
	    uc->gregs[14] >= (u32)spin_until_eax_edited && uc->gregs[14] < (u32)spin_until_eax_edited_end) {
		g_jit_usr1_hits++;
		uc->gregs[11] = 0x22222222u; /* edit EAX only, leave EIP unchanged */
	}
}

static void on_segv(int sig, const struct i386_siginfo_prefix* info, struct i386_ucontext_prefix* uc)
{
	if (sig != SIGSEGV_I386 || !info || !uc)
		return;
	if (uc->gregs[14] == (u32)segv_fault_insn) {
		g_segv_hits++;
		g_segv_ok = (info->si_signo == SIGSEGV_I386 && info->field0 == 0);
		uc->gregs[14] = (u32)segv_after_insn;
		uc->gregs[11] = 0x1337c0deu;
	} else if (uc->gregs[14] == (u32)ro_fault_insn) {
		g_ro_hits += (info->field0 == g_ro_addr) ? 1 : 0;
		uc->gregs[14] = (u32)ro_after_insn;
	}
}

static u32 trigger_segv_read(volatile u32* ptr)
{
	u32 out = 0;
	__asm__ volatile(
		".globl segv_fault_insn\n"
		"segv_fault_insn:\n"
		"\tmovl (%1), %0\n"
		".globl segv_after_insn\n"
		"segv_after_insn:\n"
		: "=a"(out) : "c"(ptr) : "memory");
	return out;
}

static void trigger_ro_write(volatile u8* ptr)
{
	__asm__ volatile(
		".globl ro_fault_insn\n"
		"ro_fault_insn:\n"
		"\tmovb $0x90, (%0)\n"
		".globl ro_after_insn\n"
		"ro_after_insn:\n"
		:: "c"(ptr) : "memory");
}

static int __attribute__((noinline)) smc_target_a(void) { return 111; }
static int __attribute__((noinline)) smc_target_b(void) { return 222; }

static void patch_jmp32(u8* stub, int (*target)(void))
{
	u32 rel = (u32)target - ((u32)stub + 5u);
	stub[0] = 0xe9;
	stub[1] = (u8)(rel & 0xffu);
	stub[2] = (u8)((rel >> 8) & 0xffu);
	stub[3] = (u8)((rel >> 16) & 0xffu);
	stub[4] = (u8)((rel >> 24) & 0xffu);
}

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

static void call_ret_x87(u32 lo, u32 hi, u32 out_words[2])
{
	long dummy;
	__asm__ volatile("int $0x80\n\tfstpl (%%esi)"
	                 : "=a"(dummy)
	                 : "a"(NR_HARNESS_RET_X87), "b"(lo), "c"(hi), "S"(out_words)
	                 : "memory", "st");
}

static u32 g_tls[4] = { 0x12345678, 0x9abcdef0, 0, 0 };
static u32 g_tls2[2] = { 0x0badf00d, 0x600df00d };
u32 g_cb_jmp[2];

__asm__(
	".globl cb32_check_abi\n"
	"cb32_check_abi:\n"
	"\tmovl %esp, %ecx\n"
	"\tandl $15, %ecx\n"
	"\tmovl 4(%esp), %eax\n"
	"\timull $10, 8(%esp), %edx\n"
	"\taddl %edx, %eax\n"
	"\timull $100, 12(%esp), %edx\n"
	"\taddl %edx, %eax\n"
	"\timull $1000, 16(%esp), %edx\n"
	"\taddl %edx, %eax\n"
	"\tshll $4, %eax\n"
	"\torl %ecx, %eax\n"
	"\txorl %gs:0, %eax\n"
	"\tret\n"
	".globl cb32_escape\n"
	"cb32_escape:\n"
	"\tmovl g_cb_jmp, %esp\n"
	"\tjmpl *g_cb_jmp+4\n"
	".globl cb32_run_escape\n"
	"cb32_run_escape:\n"
	"\tpushl %ebx\n"
	"\tmovl %esp, g_cb_jmp\n"
	"\tmovl $1f, g_cb_jmp+4\n"
	"\tmovl $0x46455832, %eax\n"
	"\tmovl $2, %ebx\n"
	"\tmovl $cb32_escape, %ecx\n"
	"\tint $0x80\n"
	"\tmovl $99, %eax\n"
	"\tpopl %ebx\n"
	"\tret\n"
	"1:\n"
	"\tmovl $77, %eax\n"
	"\tpopl %ebx\n"
	"\tret\n"
);
extern u32 cb32_check_abi(u32 a, u32 b, u32 c, u32 d);
extern u32 cb32_run_escape(void);

static u32 cb32_nested(u32 x) { return (u32)sys6(NR_HARNESS_CALLBACK32, 0, (long)cb32_check_abi, x, 2, 3, 4) + x; }
static u32 cb32_host_th(u32 x)
{
	u32 d[4] = { (u32)-1, (u32)g_tls, 0xfffff, 0x51 }, g = 0;
	if (sys3(NR_SET_THREAD_AREA, d, 0, 0) != 0) return 0;
	__asm__ volatile("mov %1, %%gs; mov %%gs:0, %0" : "=r"(g) : "r"(d[0] * 8 + 3));
	return g ^ x;
}

void _start_c(u32* sp)
{
	out("argc = ");
	dec((long)sp[0]);
	out("\n");

	/* The harness starts a second guest thread from inside this syscall: refused, and this thread must go on. */
	check(sys3(NR_HARNESS_NESTED_START, 0, 0, 0) == 0, "a nested thread start is refused");

	/* Optional edx and x87 ST(0) return channels for 32-bit host bridges. */
	u32 pid_eax = 0, pid_edx = 0x55aa1234u;
	__asm__ volatile("int $0x80" : "=a"(pid_eax), "+d"(pid_edx) : "a"(NR_GETPID) : "memory");
	check((i32)pid_eax > 0 && pid_edx == 0x55aa1234u, "plain int $0x80 preserves %edx");
	u32 r_lo = 0, r_hi = 0xdeadbeefu;
	__asm__ volatile("int $0x80" : "=a"(r_lo), "+d"(r_hi) : "a"(NR_HARNESS_RET_EDX) : "memory");
	check(r_lo == 0x89abcdefu && r_hi == 0x01234567u, "EMU_I386_RET_EDX returns edx:eax 64-bit pair");
	static const u32 x87_vecs[][2] = {
		{ 0x00000000u, 0x00000000u }, { 0x00000000u, 0x80000000u },
		{ 0x00000000u, 0x3ff80000u }, { 0x00000000u, 0xc0452000u },
		{ 0x00000001u, 0x00000000u }, { 0x00000000u, 0x7ff00000u },
	};
	int x87_ok = 1;
	for (int i = 0; i < 12; i++) {
		u32 got_f64[2] = { 0xaaaaaaaaU, 0x55555555U };
		const u32* w = x87_vecs[i % 6];
		call_ret_x87(w[0], w[1], got_f64);
		x87_ok &= (got_f64[0] == w[0] && got_f64[1] == w[1]);
	}
	check(x87_ok, "EMU_I386_RET_X87_F64 pushes ST(0) read back by fstpl across 12 stack wraps");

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
	u32 gs;
	__asm__ volatile("mov %%gs, %0" : "=r"(gs));
	check((gs & 0xffff) == 0, "set_thread_area leaves %gs for the guest to load");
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
	 * base. %gs still holds its selector, as Darwin loads it; %fs is loaded here to test that register as well.
	 * Then get_thread_area reads the descriptor back. */
	u32 desc2[4] = { desc[0], (u32)g_tls2, 0xfffff, 0x51 };
	check(sys3(NR_SET_THREAD_AREA, desc2, 0, 0) == 0 && desc2[0] == desc[0], "set_thread_area with the entry it returned before");
	u32 f0, g2;
	__asm__ volatile("mov %2, %%fs; mov %%fs:0, %0; mov %%gs:0, %1" : "=r"(f0), "=r"(g2) : "r"(selector));
	check(f0 == 0x0badf00d && g2 == 0x0badf00d, "%fs and the loaded %gs address from the rebased entry");

	u32 want_cb = (((1u + 20u + 300u + 4000u) << 4) | 12u) ^ 0x0badf00du;
	u32 got_cb = (u32)sys6(NR_HARNESS_CALLBACK32, 0, (long)cb32_check_abi, 1, 2, 3, 4);
	check(got_cb == want_cb, "32-bit callback receives cdecl args with esp%16==12 and %gs:0 intact");
	u32 got_nested = (u32)sys6(NR_HARNESS_CALLBACK32, 1, (long)cb32_nested, 1, 0, 0, 0);
	check(got_nested == want_cb + 1u, "nested 32-bit callbacks return cleanly");
	check(cb32_run_escape() == 77u && sys6(NR_HARNESS_CALLBACK32, 3, 0, 0, 0, 0, 0) == 0 &&
		(u32)sys6(NR_HARNESS_CALLBACK32, 1, (long)cb32_nested, 1, 0, 0, 0) == want_cb + 1u &&
		(u32)sys6(NR_HARNESS_CALLBACK32, 4, (long)cb32_host_th, 0x55u, 0, 0, 0) == (0x12345678u ^ 0x55u),
		"longjmp escape and fresh-host-thread callback stack + %gs:0 work");
	u32 back[4] = { desc[0], 0, 0, 0 };
	check(sys3(NR_GET_THREAD_AREA, back, 0, 0) == 0 && back[0] == desc[0] && back[1] == (u32)g_tls2 && back[2] == 0xfffff &&
		back[3] == 0x51, "get_thread_area reads the entry back");
	u32 none[4] = { 15, 0, 0, 0 };
	check(sys3(NR_GET_THREAD_AREA, none, 0, 0) == -22, "get_thread_area of an entry outside the TLS range is EINVAL");

	/* Signals: altstack + default restorer (SIGUSR1), synchronous SIGSEGV with ucontext EIP/EAX edit,
	 * and blocked SIGUSR2 delivered via rt_sigpending + rt_sigsuspend. */
	g_expected_pid = (u32)sys3(NR_GETPID, 0, 0, 0);
	u32 alt[3] = { (u32)g_altstack, 0, sizeof(g_altstack) };
	check(sys3(NR_SIGALTSTACK, alt, 0, 0) == 0, "sigaltstack installs a 16 KiB guest alternate stack");
	struct i386_ksigaction sa1 = { (u32)on_usr1, SA_SIGINFO_I386 | SA_ONSTACK_I386, 0, 0, 0 };
	check(sys6(NR_RT_SIGACTION, SIGUSR1_I386, (long)&sa1, 0, 8, 0, 0) == 0, "rt_sigaction SIGUSR1 without SA_RESTORER");
	check(sys3(NR_TGKILL, g_expected_pid, sys3(NR_GETTID, 0, 0, 0), SIGUSR1_I386) == 0, "tgkill SIGUSR1 to self");
	check(g_usr1_hits == 1 && g_usr1_ok, "SIGUSR1 ran on altstack with siginfo32 and returned via default restorer");

	struct i386_ksigaction sa_segv = { (u32)on_segv, SA_SIGINFO_I386 | SA_RESTORER_I386, (u32)guest_rt_restorer, 0, 0 };
	check(sys6(NR_RT_SIGACTION, SIGSEGV_I386, (long)&sa_segv, 0, 8, 0, 0) == 0, "rt_sigaction SIGSEGV with SA_RESTORER");
	u32 recovered = trigger_segv_read((volatile u32*)0);
	check(g_segv_hits == 1 && g_segv_ok && recovered == 0x1337c0deu, "SIGSEGV handler edited ucontext EIP and EAX and rt_sigreturn resumed");

	u32 usr2_mask[2] = { 1u << (SIGUSR2_I386 - 1), 0 };
	u32 pend_mask[2] = { 0, 0 };
	u32 empty_mask[2] = { 0, 0 };
	struct i386_ksigaction sa2 = { (u32)on_usr2, SA_RESTORER_I386, (u32)guest_rt_restorer, 0, 0 };
	check(sys6(NR_RT_SIGACTION, SIGUSR2_I386, (long)&sa2, 0, 8, 0, 0) == 0, "rt_sigaction SIGUSR2");
	check(sys6(NR_RT_SIGPROCMASK, 0 /* SIG_BLOCK */, (long)usr2_mask, 0, 8, 0, 0) == 0, "block SIGUSR2");
	check(sys3(NR_KILL, g_expected_pid, SIGUSR2_I386, 0) == 0 && g_usr2_hits == 0, "kill SIGUSR2 stays pending while blocked");
	check(sys3(NR_RT_SIGPENDING, pend_mask, 8, 0) == 0 && (pend_mask[0] & usr2_mask[0]) != 0, "rt_sigpending reports SIGUSR2");
	check(sys3(NR_RT_SIGSUSPEND, empty_mask, 8, 0) == -4 /* -EINTR */ && g_usr2_hits == 1, "rt_sigsuspend delivers SIGUSR2 and returns -EINTR");

	/* Self-modifying code: RWX jump-table patch in place (MTrack) and W^X mprotect patch. */
	long smc = sys6(NR_MMAP2, 0, 4096, 7 /* PROT_READ|WRITE|EXEC */, 0x22, -1, 0);
	check(!is_err(smc), "mmap2 RWX page for SMC jump stub");
	if (!is_err(smc)) {
		u8* stub = (u8*)(u32)smc;
		int (*call_stub)(void) = (int (*)(void))stub;
		patch_jmp32(stub, smc_target_a);
		check(call_stub() == 111, "initial RWX jump stub reaches target A");
		patch_jmp32(stub, smc_target_b);
		check(call_stub() == 222, "in-place RWX jump-stub patch invalidates JIT and reaches target B");
		check(sys3(NR_MPROTECT, smc, 4096, 5 /* RX */) == 0 && call_stub() == 222, "mprotect RX keeps target B");
		check(sys3(NR_MPROTECT, smc, 4096, 3 /* RW */) == 0, "mprotect RW for W^X patch");
		patch_jmp32(stub, smc_target_a);
		check(sys3(NR_MPROTECT, smc, 4096, 5 /* RX */) == 0 && call_stub() == 111, "W^X mprotect patch invalidates JIT and reaches target A");
		sys3(NR_MUNMAP, smc, 4096, 0);
	}
	long smc2 = sys6(NR_MMAP2, 0, 4096, 7 /* PROT_READ|WRITE|EXEC */, 0x22, -1, 0);
	if (!is_err(smc2)) {
		u8* stub = (u8*)(u32)smc2;
		patch_jmp32(stub, smc_target_a);
		check(((int (*)(void))stub)() == 111, "SMC page executes before mremap");
		long moved = sys6(NR_MREMAP, smc2, 4096, 8192, 1 /* MREMAP_MAYMOVE */, 0, 0);
		check(!is_err(moved), "mremap moves/expands SMC-tracked RWX page");
		if (!is_err(moved)) {
			u8* mstub = (u8*)(u32)moved;
			patch_jmp32(mstub, smc_target_b);
			check(((int (*)(void))mstub)() == 222, "mremapped SMC page stays writable and invalidates stale JIT");
			sys3(NR_MUNMAP, moved, 8192, 0);
		} else {
			sys3(NR_MUNMAP, smc2, 4096, 0);
		}
	}
	long ro = sys6(NR_MMAP2, 0, 4096, 3 /* RW */, 0x22, -1, 0);
	if (!is_err(ro)) {
		*(u8*)(u32)ro = 0xc3; /* ret */
		sys3(NR_MPROTECT, ro, 4096, 5 /* RX */);
		((void (*)(void))(u32)ro)();
		g_ro_addr = (u32)ro;
		trigger_ro_write((volatile u8*)(u32)ro);
		check(g_ro_hits == 1, "writing to a read-only RX code page still raises guest SIGSEGV");
		sys3(NR_MUNMAP, ro, 4096, 0);
	}

	/* fork + async signal interrupting JIT code (editing EAX without changing EIP) + wait4 + execve. */
	struct i386_ksigaction sa_jit = { (u32)on_jit_usr1, SA_SIGINFO_I386 | SA_RESTORER_I386, (u32)guest_rt_restorer, 0, 0 };
	check(sys6(NR_RT_SIGACTION, SIGUSR1_I386, (long)&sa_jit, 0, 8, 0, 0) == 0, "install SIGUSR1 handler for JIT EAX edit");
	int pfd[2] = { -1, -1 };
	int done_pfd[2] = { -1, -1 };
	check(sys3(NR_PIPE, pfd, 0, 0) == 0 && sys3(NR_PIPE2, done_pfd, 04000 /* O_NONBLOCK */, 0) == 0, "pipes before fork");
	long child = sys3(NR_FORK, 0, 0, 0);
	if (child == 0) {
		sys3(NR_CLOSE, done_pfd[1], 0, 0);
		long ppid = sys3(NR_GETPPID, 0, 0, 0);
		i32 nap[2] = { 0, 5 * 1000 * 1000 };
		for (int i = 0; i < 400; i++) {
			u8 stop = 0;
			if (sys3(NR_READ, done_pfd[0], &stop, 1) >= 0)
				break;
			sys3(NR_KILL, ppid, SIGUSR1_I386, 0);
			sys3(NR_NANOSLEEP, nap, 0, 0);
		}
		u8 msg = 0x5a;
		sys3(NR_WRITE, pfd[1], &msg, 1);
		sys3(NR_EXIT_GROUP, 42, 0, 0);
	}
	check(child > 0, "fork returned child pid in parent");
	if (child > 0) {
		sys3(NR_CLOSE, done_pfd[0], 0, 0);
		u32 spin_eax = 0x11111111u;
		__asm__ volatile("call spin_until_eax_edited" : "+a"(spin_eax) :: "cc", "memory");
		check(spin_eax == 0x22222222u && g_jit_usr1_hits >= 1, "async SIGUSR1 edited EAX without changing EIP and broke JIT spin");
		struct i386_ksigaction sa_ign = { 1 /* SIG_IGN */, 0, 0, 0, 0 };
		sys6(NR_RT_SIGACTION, SIGUSR1_I386, (long)&sa_ign, 0, 8, 0, 0);
		sys3(NR_CLOSE, done_pfd[1], 0, 0);
		u8 got = 0;
		i32 wst = 0;
		u32 ru[18] = { 0 };
		check(sys3(NR_READ, pfd[0], &got, 1) == 1 && got == 0x5a, "forked child wrote pipe byte");
		sys3(NR_CLOSE, pfd[0], 0, 0);
		sys3(NR_CLOSE, pfd[1], 0, 0);
		long reaped = sys6(NR_WAIT4, child, (long)&wst, 0, (long)ru, 0, 0);
		check(reaped == child && (wst & 0x7f) == 0 && ((wst >> 8) & 0xff) == 42, "wait4 reaped child with exit 42 and i386 rusage");
	}

	long child2 = sys3(NR_FORK, 0, 0, 0);
	if (child2 == 0) {
		const char* p1 = "/bin/true";
		const char* p2 = "/usr/bin/true";
		const char* ev = "EMU32_GUEST=1";
		u32 argv32[2] = { (u32)p1, 0 };
		u32 envp32[2] = { (u32)ev, 0 };
		sys3(NR_EXECVE, p1, argv32, envp32);
		argv32[0] = (u32)p2;
		sys3(NR_EXECVE, p2, argv32, envp32);
		sys3(NR_EXIT_GROUP, 99, 0, 0);
	}
	if (child2 > 0) {
		i32 wst2 = 0;
		long reaped2 = sys3(NR_WAITPID, child2, &wst2, 0);
		check(reaped2 == child2 && (wst2 & 0x7f) == 0 && ((wst2 >> 8) & 0xff) == 0, "fork + execve(/bin/true) + waitpid exited 0");
	} else {
		check(0, "second fork returned child pid in parent");
	}

	/* futex: mismatch EAGAIN (-11), short timeout ETIMEDOUT (-110), wake 0. */
	u32 fut = 5;
	i32 fts[2] = { 0, 5 * 1000 * 1000 };
	check(sys6(NR_FUTEX, (long)&fut, 128 /* FUTEX_WAIT_PRIVATE */, 6, 0, 0, 0) == -11 &&
		sys6(NR_FUTEX, (long)&fut, 128, 5, (long)fts, 0, 0) == -110 &&
		sys6(NR_FUTEX, (long)&fut, 129 /* FUTEX_WAKE_PRIVATE */, 1, 0, 0, 0) == 0,
		"futex wait/timeout/wake");

	/* pread64/pwrite64, getdents64, epoll, ugetrlimit, and statfs64. */
	long pfd64 = sys3(NR_OPEN, "t32p64.dat", 0102 | 01000 /* O_CREAT | O_RDWR | O_TRUNC */, 0600);
	char pbuf[8] = { 0 };
	check(pfd64 >= 0 && sys6(NR_PWRITE64, pfd64, (long)"p64ok", 5, 4096, 0, 0) == 5 &&
		sys6(NR_PREAD64, pfd64, (long)pbuf, 5, 4096, 0, 0) == 5 && same(pbuf, "p64ok", 5),
		"pread64 and pwrite64");
	sys3(NR_CLOSE, pfd64, 0, 0);
	sys3(NR_UNLINK, "t32p64.dat", 0, 0);

	long dfd = sys3(NR_OPEN, ".", 0200000 /* O_DIRECTORY */, 0);
	u8 dents[512];
	check(dfd >= 0 && sys3(NR_GETDENTS64, dfd, dents, sizeof(dents)) > 0, "getdents64");
	sys3(NR_CLOSE, dfd, 0, 0);

	int ep_pipe[2] = { -1, -1 };
	long epfd = sys3(NR_EPOLL_CREATE1, 02000000 /* EPOLL_CLOEXEC */, 0, 0);
	u32 epev[3] = { 1 /* EPOLLIN */, 0x11223344u, 0x55667788u }, epout[3] = { 0, 0, 0 };
	check(epfd >= 0 && sys3(NR_PIPE, ep_pipe, 0, 0) == 0 &&
		sys6(NR_EPOLL_CTL, epfd, 1 /* ADD */, ep_pipe[0], (long)epev, 0, 0) == 0 &&
		sys3(NR_WRITE, ep_pipe[1], "e", 1) == 1 &&
		sys6(NR_EPOLL_WAIT, epfd, (long)epout, 1, 50, 0, 0) == 1 &&
		epout[1] == 0x11223344u && epout[2] == 0x55667788u, "epoll_create1/ctl/wait 12-byte event");
	sys3(NR_CLOSE, ep_pipe[0], 0, 0);
	sys3(NR_CLOSE, ep_pipe[1], 0, 0);
	sys3(NR_CLOSE, epfd, 0, 0);

	u32 rlim[2] = { 0, 0 };
	u32 sfs[21] = { 0 };
	check(sys3(NR_UGETRLIMIT, 7 /* RLIMIT_NOFILE */, rlim, 0) == 0 && rlim[0] > 0, "ugetrlimit");
	check(sys3(NR_STATFS64, ".", 84, sfs) == 0 && sfs[1] > 0, "statfs64 (84-byte struct)");

	long smc_madv = sys6(NR_MMAP2, 0, 4096, 7 /* PROT_READ|WRITE|EXEC */, 0x22 /* MAP_PRIVATE|ANONYMOUS */, -1, 0);
	check(!is_err(smc_madv), "mmap2 RWX page for madvise SMC test");
	if (!is_err(smc_madv)) {
		u8* code = (u8*)(u32)smc_madv;
		int (*fn)(void) = (int (*)(void))code;
		code[0] = 0xb8; code[1] = 11; code[2] = 0; code[3] = 0; code[4] = 0; code[5] = 0xc3;
		check(fn() == 11, "SMC RWX page returns 11 before MADV_DONTNEED");
		check(sys3(NR_MADVISE, smc_madv, 4096, 4 /* MADV_DONTNEED */) == 0, "madvise MADV_DONTNEED on SMC-tracked RWX page");
		code[0] = 0xb8; code[1] = 22; code[2] = 0; code[3] = 0; code[4] = 0; code[5] = 0xc3;
		check(fn() == 22, "reclaimed RWX page stays writable and executes fresh code returning 22");
		sys3(NR_MUNMAP, smc_madv, 4096, 0);
	}

	/* A call the shim does not translate: it must say so, loudly, and return ENOSYS. */
	long r = sys6(NR_IOPL, 0, 0, 0, 0, 0, 0);
	out("iopl -> ");
	dec(r);
	out("\n");
	check(r == -38, "iopl is not translated and returns -ENOSYS");

	out(g_failed ? "FAILED\n" : "all steps ok\n");
	sys3(NR_EXIT_GROUP, g_failed, 0, 0);
}

__asm__(".globl _start\n_start:\n\tmov %esp, %eax\n\tand $-16, %esp\n\tpush %eax\n\tcall _start_c\n");
