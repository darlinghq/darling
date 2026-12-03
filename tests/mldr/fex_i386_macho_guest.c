/* A freestanding i386 program that is wrapped into a Mach-O executable (make-i386-macho.py) and started by
 * fex_i386_macho_run, which loads it with mldr's loader and stack code. It checks what a Darwin i386 process finds when
 * its entry point runs: the stack mldr built (Mach header address, argc, argv, envp, the apple vector, all of it in
 * memory below 4 GiB) and the commpage at 0xffff0000. It needs no libc and no dyld: it ends with Linux `int $0x80`
 * calls, which the shim translates. Prints one line per step and exits 0 when all is as expected. */
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

static long sys3(long n, long a, long b, long c)
{
	long r;
	__asm__ volatile("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c) : "memory");
	return r;
}

static int g_failed;

static u32 len(const char* s)
{
	u32 n = 0;
	while (s[n])
		n++;
	return n;
}

static void out(const char* s)
{
	sys3(4, 1, (long)s, len(s));
}

static int same(const char* a, const char* b)
{
	while (*a && *a == *b) {
		a++;
		b++;
	}
	return *a == *b;
}

static int starts(const char* s, const char* prefix)
{
	while (*prefix && *s == *prefix) {
		s++;
		prefix++;
	}
	return *prefix == 0;
}

static void check(int ok, const char* what)
{
	out(ok ? "PASS: " : "FAIL: ");
	out(what);
	out("\n");
	if (!ok)
		g_failed = 1;
}

#define COMMPAGE 0xffff0000u

void start_c(u32* sp)
{
	/* The entry stack of a Mach-O process: the Mach header, argc, argv[], NULL, envp[], NULL, apple[], NULL. */
	u32 mh = sp[0];
	u32 argc = sp[1];
	const char** argv = (const char**)&sp[2];
	const char** envp = argv + argc + 1;
	const char** apple = envp;
	u32 envc = 0;
	while (*apple) {
		apple++;
		envc++;
	}
	apple++;

	check(mh != 0 && *(u32*)mh == 0xfeedface, "the first word of the stack is the address of the Mach header");
	check(argc == 3 && same(argv[1], "one") && same(argv[2], "two") && argv[3] == 0, "argc and argv");
	int hello = 0;
	for (u32 i = 0; i < envc; i++)
		hello |= same(envp[i], "HELLO=world");
	check(envc == 2 && hello, "envp holds the two variables the loader was given");

	int exepath = 0, kernfd = 0;
	u32 napple = 0;
	for (const char** a = apple; *a; a++) {
		exepath |= starts(*a, "executable_path=");
		kernfd |= same(*a, "kernfd=77");
		napple++;
	}
	check(exepath && kernfd, "the apple vector has executable_path and kernfd");

	/* Every string lies above the stack pointer the guest started with (the stack grows down from them) and below
	 * the commpage: copies in guest memory, not pointers into the host's stack. */
	u32 sp0 = (u32)sp;
	int inside = 1;
	for (u32 i = 0; i < argc; i++)
		inside &= (u32)argv[i] > sp0 && (u32)argv[i] < COMMPAGE;
	for (u32 i = 0; i < envc; i++)
		inside &= (u32)envp[i] > sp0 && (u32)envp[i] < COMMPAGE;
	for (const char** a = apple; *a; a++)
		inside &= (u32)*a > sp0 && (u32)*a < COMMPAGE;
	check(inside, "all strings are on the guest stack, below the commpage");
	check((sp0 & 3) == 0, "the stack pointer is word aligned");

	/* The commpage: the x86 layout (signature, version 14, ncpus, page shifts) at 0xffff0000. */
	const char* sig = (const char*)COMMPAGE;
	check(same(sig, "commpage 32-bit"), "the commpage signature");
	check(*(u16*)(COMMPAGE + 0x1e) == 14, "the commpage version is 14");
	check(*(u8*)(COMMPAGE + 0x22) > 0, "the commpage ncpus is set");
	check(*(u8*)(COMMPAGE + 0x4d) == 12 && *(u8*)(COMMPAGE + 0x4e) == 12, "the commpage page shifts are those of a 4 KiB host");

	out(g_failed ? "FAILED\n" : "all steps ok\n");
	sys3(252, g_failed, 0, 0);
}

__asm__(".globl _start\n_start:\n\tmov %esp, %eax\n\tand $-16, %esp\n\tpush %eax\n\tcall start_c\n");
