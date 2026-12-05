/* A freestanding i386 program that is wrapped into a Mach-O executable (make-i386-macho.py) and started by
 * emu_i386_macho_run, which loads it with mldr's loader and stack code. It checks what a Darwin i386 process finds when
 * its entry point runs: the stack mldr built (Mach header address, argc, argv, envp, the apple vector, all of it in
 * memory below 4 GiB), the commpage at 0xffff0000, and the elf_calls table named in the apple vector: it calls through
 * it as libsystem_kernel does and leaves through its exit entry. It needs no libc and no dyld; the rest of its calls
 * are Linux `int $0x80`, which the shim translates. Prints one line per step and exits 0 when all is as expected. */
/* struct elf_calls, compiled for i386, is the layout of the table the guest is given (4-byte pointers), as it is for
 * Darwin's libsystem_kernel. */
#include "elfcalls/elfcalls.h"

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

	/* elf_calls: a table of pointers to stubs in guest memory, called with the C calling convention. */
	u32 table = 0;
	for (const char** a = apple; *a; a++) {
		if (starts(*a, "elf_calls=")) {
			for (const char* h = *a + 10; *h; h++)
				table = table * 16 + (u32)(*h <= '9' ? *h - '0' : *h - 'a' + 10);
		}
	}
	check(table != 0, "the apple vector has elf_calls");
	const struct elf_calls* ec = (const struct elf_calls*)table;
	check(ec->sysconf(30 /* _SC_PAGESIZE */) == 4096, "elf_calls sysconf(_SC_PAGESIZE)");
	u32* block = (u32*)ec->malloc(100);
	check(block != 0 && ((u32)block & 15) == 0, "elf_calls malloc returns aligned memory (and this pointer fits 32 bits)");
	block[0] = 0x1234abcd;
	block[24] = 0x5a5a5a5a;
	block = (u32*)ec->realloc(block, 20000);
	check(block != 0 && block[0] == 0x1234abcd && block[24] == 0x5a5a5a5a, "elf_calls realloc keeps the contents");
	block[4999] = 7;
	ec->free(block);
	const struct sockaddr_un_prefix { u16 family; char path[20]; }* sa = ec->dserver_socket_address();
	check(sa != 0 && sa->family == 1 && same(sa->path, "/guest-test-socket"), "elf_calls dserver_socket_address: a guest copy of the host's address");
	check(ec->dserver_per_thread_socket() == 41, "elf_calls dserver_per_thread_socket");
	int child = ec->native_fork();
	if (child == 0) {
		ec->postfork_child();
		ec->exit(17);
	}
	int wst = 0;
	long reaped = sys3(7 /* waitpid */, child, (long)&wst, 0);
	check(child > 0 && reaped == child && (wst & 0x7f) == 0 && ((wst >> 8) & 0xff) == 17,
		"elf_calls native_fork + postfork_child + waitpid");
	check(ec->sem_open("x", 0, 0, 0) == 0, "an elf_calls entry that is not implemented returns NULL (and is named on stderr)");
	check(ec->dlopen("libx_nonexistent.so") == 0, "elf_calls dlopen returns NULL on missing library");
	const char* dlerr = ec->dlerror();
	check(dlerr != 0 && (u32)dlerr < COMMPAGE && ec->dlerror() == 0, "elf_calls dlerror returns one-shot <4 GiB error string");
	void* hm = ec->dlopen(0);
	check(hm != 0, "elf_calls dlopen(0) returns non-zero 32-bit main handle");
	unsigned long (*fn_strlen)(const char*) = (unsigned long (*)(const char*))ec->dlsym(hm, "strlen");
	long long (*fn_atoll)(const char*) = (long long (*)(const char*))ec->dlsym(hm, "atoll");
	double (*fn_hypot)(double, double) = (double (*)(double, double))ec->dlsym(hm, "hypot");
	check(fn_strlen != 0 && fn_strlen("darling-i386") == 12ul, "dlsym32 strlen marshals cdecl pointer to host AAPCS64");
	check(fn_atoll != 0 && fn_atoll("-9876543210123") == -9876543210123LL, "dlsym32 atoll returns 64-bit edx:eax");
	check(fn_hypot != 0 && fn_hypot(3.0, 4.0) == 5.0, "dlsym32 hypot marshals cdecl doubles and returns x87 ST(0)");
	check(ec->dlsym(hm, "printf") == 0 && ec->dlerror() != 0, "dlsym32 rejects unregistered variadic printf");
	check(ec->dlclose(hm) == 0, "elf_calls dlclose releases 32-bit handle");

	out(g_failed ? "FAILED\n" : "all steps ok\n");
	ec->exit(g_failed); /* through the table: the stub ends in the host's exit, which does not return */
	out("FAIL: elf_calls exit returned\n");
	sys3(252, 1, 0, 0);
}

__asm__(".globl _start\n_start:\n\tmov %esp, %eax\n\tand $-16, %esp\n\tpush %eax\n\tcall start_c\n");
