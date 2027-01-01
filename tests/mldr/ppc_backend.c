// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of the PowerPC backend's interface (libdarling-ppc.so,
// emu/ppc/emu_ppc_backend.h): a guest program in low memory runs until a
// callback stops it; system calls hand over the registers and take changes
// back; "sc 1" and a plain sc are told apart by the instruction; a trap and an
// illegal instruction come back as program exceptions with their cause; the
// time base is the host's. A run nested in a callback (mldr calling a guest function, which returns to a stub that
// stops it) gives the outer run its registers back; a fault reaches the callback as a data exception; every thread has
// its own context; a core that does not exist is a failure. The core is the one DARLING_PPC_CORE names, so ctest runs
// the whole test once for each. Code that is rewritten is seen through darling_ppc_protect and darling_ppc_invalidate,
// as mldr reports it: a page reported read-only runs without a check that its code changed, so a core that translates
// keeps the old code until the range is invalidated. mldr's copies of guest memory (darling_ppc_copy) fail with EFAULT
// where the memory is not there or not writable, on any thread.
#include <pthread.h>
#include <signal.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "emu/ppc/emu_ppc_backend.h"

uint32_t darling_ppc_abi_version(void);
void darling_ppc_run(struct emu_ppc_cpu* cpu, const struct emu_ppc_host_ops* ops);
void darling_ppc_invalidate(uint64_t start, uint64_t length);
void darling_ppc_protect(uint64_t start, uint64_t length, int prot);
int darling_ppc_copy(void* dst, const void* src, size_t length);

#define CODE 0x30000000u

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static void put(uint32_t* at, const uint32_t* insns, size_t n)
{
	for (size_t i = 0; i < n; i++)
		at[i] = __builtin_bswap32(insns[i]);
}

#define LI(rd, v) (0x38000000u | ((rd) << 21) | ((uint16_t) (v)))
#define SC1 0x44000022u
#define SC0 0x44000002u
#define SC3 0x44000062u
#define BLR 0x4e800020u
#define MR_R4_R14 0x7dc47378u
#define LIS_R6_5000 0x3cc05000u
#define LWZ_R5_0_R6 0x80a60000u
#define TRAP 0x7fe00008u   // tw 31,0,0
#define MFTB(rd) (0x7c0c42e6u | ((rd) << 21))

static int calls;
static uint32_t seen_inst[8], seen_r0[8], seen_r3[8], seen_r8[8], seen_pc[8];
static enum emu_ppc_exception seen_kind;
static uint32_t seen_cause, seen_exc_pc, fault_address;

static enum emu_ppc_next on_sc(struct emu_ppc_cpu* cpu, uint32_t inst)
{
	seen_inst[calls] = inst;
	seen_r0[calls] = cpu->gpr[0];
	seen_r3[calls] = cpu->gpr[3];
	seen_r8[calls] = cpu->gpr[8];
	seen_pc[calls] = cpu->pc;
	calls++;
	if (cpu->gpr[0] == 252)
		return EMU_PPC_STOP;
	cpu->gpr[3] = 0x1234;   // the result
	return EMU_PPC_CONTINUE;
}

static enum emu_ppc_next on_exception(struct emu_ppc_cpu* cpu, enum emu_ppc_exception kind, uint32_t cause,
	uint32_t address)
{
	seen_kind = kind;
	seen_cause = cause;
	seen_exc_pc = cpu->pc;
	fault_address = address;
	return EMU_PPC_STOP;
}

static uint64_t time_base(void)
{
	return 0x0000000500000007ull;
}

static const struct emu_ppc_host_ops ops = { on_sc, on_exception, time_base };

static void run(uint32_t* code, const uint32_t* insns, size_t n, struct emu_ppc_cpu* cpu)
{
	put(code, insns, n);
	darling_ppc_invalidate(CODE, 4096);
	memset(cpu, 0, sizeof(*cpu));
	cpu->pc = CODE;
	calls = 0;
	seen_kind = 0;
	darling_ppc_run(cpu, &ops);
}

// A guest function that a callback calls, and where it returns to: the return stub, an "sc 3" on a read-only page
#define NESTED_FN (CODE + 0x100)
#define THREAD_PROGRAM (CODE + 0x200)
#define OUTER_PROGRAM (CODE + 0x300)
#define STUB 0x30010000u
#define UNREADABLE 0x50000000u
#define REWRITTEN 0x30020000u
#define CALL_GUEST 7

static const struct emu_ppc_host_ops ops_nested;

static enum emu_ppc_next on_nested_sc(struct emu_ppc_cpu* cpu, uint32_t inst)
{
	if (((inst >> 5) & 0x7f) == 3)
		return cpu->pc - 4 == STUB ? EMU_PPC_STOP : EMU_PPC_CONTINUE;
	if (cpu->gpr[0] == CALL_GUEST)
	{
		struct emu_ppc_cpu inner;
		memset(&inner, 0, sizeof(inner));
		inner.pc = NESTED_FN;
		inner.lr = STUB;
		inner.gpr[3] = cpu->gpr[3];
		darling_ppc_run(&inner, &ops_nested);
		cpu->gpr[3] = inner.gpr[3];
		return EMU_PPC_CONTINUE;
	}
	return EMU_PPC_STOP;
}

static enum emu_ppc_next on_nested_exception(struct emu_ppc_cpu* cpu, enum emu_ppc_exception kind, uint32_t cause,
	uint32_t address)
{
	(void) cause;
	seen_kind = kind;
	seen_exc_pc = cpu->pc;
	fault_address = address;
	return EMU_PPC_STOP;
}

static const struct emu_ppc_host_ops ops_nested = { on_nested_sc, on_nested_exception, time_base };

static void* thread_main(void* result)
{
	struct emu_ppc_cpu cpu;
	memset(&cpu, 0, sizeof(cpu));
	cpu.pc = THREAD_PROGRAM;
	darling_ppc_run(&cpu, &ops_nested);
	*(uint32_t*) result = cpu.gpr[3];
	return NULL;
}

// Makes the guest code at REWRITTEN "li r3, value; stop", as mldr sees it done: the page becomes writable, is written,
// and becomes read-only again, each reported to the backend. The old code stays in translated blocks.
static void rewrite(uint32_t* page, uint32_t value)
{
	mprotect(page, 4096, PROT_READ | PROT_WRITE);
	darling_ppc_protect(REWRITTEN, 4096, PROT_READ | PROT_WRITE);
	put(page, (const uint32_t[]) { LI(3, value), LI(0, 252), SC1 }, 3);
	mprotect(page, 4096, PROT_READ | PROT_EXEC);
	darling_ppc_protect(REWRITTEN, 4096, PROT_READ | PROT_EXEC);
}

static uint32_t run_rewritten(void)
{
	struct emu_ppc_cpu cpu;
	memset(&cpu, 0, sizeof(cpu));
	cpu.pc = REWRITTEN;
	darling_ppc_run(&cpu, &ops_nested);
	return cpu.gpr[3];
}

static int warm_rewritten(uint32_t expected)
{
	// Dolphin's JIT interprets the first three entries after a block is invalidated.
	int ok = 1;
	for (int entry = 0; entry < 4; entry++)
		ok &= run_rewritten() == expected;
	return ok;
}

// a thread that never ran guest code, as mldr's reports of mappings can come from
static void* invalidate_main(void* range)
{
	darling_ppc_invalidate(((uint64_t*) range)[0], ((uint64_t*) range)[1]);
	return NULL;
}

static void invalidate_on_other_thread(uint64_t start, uint64_t length)
{
	uint64_t range[2] = { start, length };
	pthread_t thread;
	pthread_create(&thread, NULL, invalidate_main, range);
	pthread_join(thread, NULL);
}

static int run_guest_thread(uint32_t* result)
{
	pthread_t thread;
	return pthread_create(&thread, NULL, thread_main, result) == 0 && pthread_join(thread, NULL) == 0;
}

// the process's address space, in KiB; 0 if it cannot be read
static long vm_size_kb(void)
{
	FILE* status = fopen("/proc/self/status", "r");
	char line[128];
	long kb = 0;
	while (status != NULL && fgets(line, sizeof(line), status) != NULL)
		if (sscanf(line, "VmSize: %ld kB", &kb) == 1)
			break;
	if (status != NULL)
		fclose(status);
	return kb;
}

// DARLING_PPC_CORE with a value that is no core aborts the thread's first run, with a message that names it
static void check_unknown_core(void)
{
	int fds[2];
	if (pipe(fds) != 0)
		return;
	pid_t pid = fork();
	if (pid == 0)
	{
		dup2(fds[1], 2);
		setenv("DARLING_PPC_CORE", "bogus", 1);
		struct emu_ppc_cpu cpu;
		memset(&cpu, 0, sizeof(cpu));
		darling_ppc_run(&cpu, &ops);
		_exit(0);
	}
	close(fds[1]);
	char message[256] = "";
	ssize_t n = read(fds[0], message, sizeof(message) - 1);
	close(fds[0]);
	int status = 0;
	waitpid(pid, &status, 0);
	check(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT && n > 0 && strstr(message, "bogus") != NULL,
		"an unknown DARLING_PPC_CORE aborts and names the value");
}

// The page after the guest's 4 GiB: the JIT's fastmem relies on one inaccessible host page there, so that a guest
// access that straddles the top of the guest faults instead of reaching host memory. The backend reserves it (PROT_NONE)
// when the core is the JIT, and falls back to the cached core, saying so on stderr, when the page is taken.
#define GUARD (1ull << 32)

// 1 if the page is mapped at all (mincore: ENOMEM for an unmapped page, where a PROT_NONE one is 0), 2 if
// /proc/self/maps lists it as ---p
static int guard_state(void)
{
	unsigned char vec;
	int state = mincore((void*) (uintptr_t) GUARD, 4096, &vec) == 0 ? 1 : 0;
	FILE* maps = fopen("/proc/self/maps", "r");
	char line[512];
	while (maps != NULL && fgets(line, sizeof(line), maps) != NULL)
	{
		unsigned long start, end;
		char prot[8];
		if (sscanf(line, "%lx-%lx %7s", &start, &end, prot) == 3 && start <= GUARD && GUARD < end
			&& strncmp(prot, "---p", 4) == 0)
			state |= 2;
	}
	if (maps != NULL)
		fclose(maps);
	return state;
}

// A fresh process (the parent has not run guest code yet) runs a program that stops at once, optionally with the page
// taken beforehand. Its exit status is guard_state() | 4 if the program ran; its stderr is returned in message.
static int guard_child(int pre_map, char* message, size_t size)
{
	int fds[2];
	message[0] = 0;
	if (pipe(fds) != 0)
		return -1;
	pid_t pid = fork();
	if (pid == 0)
	{
		dup2(fds[1], 2);
		if (pre_map && mmap((void*) (uintptr_t) GUARD, 4096, PROT_READ | PROT_WRITE,
			MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != (void*) (uintptr_t) GUARD)
			_exit(100);
		uint32_t* code = mmap((void*) (uintptr_t) CODE, 4096, PROT_READ | PROT_WRITE,
			MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
		if (code != (void*) (uintptr_t) CODE)
			_exit(101);
		const uint32_t stop[] = { LI(0, 252), SC1 };
		struct emu_ppc_cpu cpu;
		run(code, stop, 2, &cpu);
		_exit(guard_state() | (calls == 1 ? 4 : 0));
	}
	close(fds[1]);
	size_t used = 0;
	ssize_t n;
	while (used + 1 < size && (n = read(fds[0], message + used, size - 1 - used)) > 0)
		used += n;
	message[used] = 0;
	close(fds[0]);
	int status = 0;
	waitpid(pid, &status, 0);
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void check_guard_page(void)
{
	const char* core = getenv("DARLING_PPC_CORE");
	// Unset means DEFAULT_CORE, the JIT on the x86_64 and arm64 hosts Darling targets (CoreType.h).
	const int jit = core == NULL || strcmp(core, "jit") == 0;
	char message[1024];
	int status = guard_child(0, message, sizeof(message));
	if (jit)
	{
		check(status == (3 | 4), "the JIT reserves the page after the guest's 4 GiB as PROT_NONE");
		check(strstr(message, "guard page") == NULL, "a reserved guard page prints no fallback line");
		status = guard_child(1, message, sizeof(message));
		check(status == (1 | 4) && strstr(message, "guard page") != NULL && strstr(message, "0x100000000") != NULL,
			"a taken guard page is reported on stderr and the run still succeeds");
	}
	else
	{
		check(status == 4, "a core that is not the JIT leaves the page after the guest's 4 GiB unmapped");
		check(message[0] == 0, "a core that is not the JIT prints nothing about the guard page");
	}
}

// mldr's copies of guest memory for a system call (darling_ppc_copy): guest memory that is not there fails the copy
// with EFAULT, instead of a fault that ends the process
static void check_copies(uint32_t* guest)
{
	uint32_t value = 0x11223344u, back = 0;
	check(darling_ppc_copy(guest + 600, &value, sizeof(value)) == 0 && guest[600] == value, "a copy into guest memory");
	check(darling_ppc_copy(&back, guest + 600, sizeof(back)) == 0 && back == value, "a copy out of guest memory");
	check(darling_ppc_copy(&back, (const void*) (uintptr_t) UNREADABLE, sizeof(back)) == -EFAULT && back == value,
		"a copy out of guest memory with no access fails with EFAULT");
	check(darling_ppc_copy((void*) (uintptr_t) (UNREADABLE + 8), &value, sizeof(value)) == -EFAULT,
		"a copy into guest memory with no access fails with EFAULT");
	check(darling_ppc_copy((void*) (uintptr_t) STUB, &value, sizeof(value)) == -EFAULT,
		"a copy into read-only guest memory fails with EFAULT");
	check(darling_ppc_copy(&back, guest + 600, 0) == 0, "an empty copy");
}

static void* copies_thread(void* guest)
{
	check_copies(guest);
	return NULL;
}

// The vector registers between mldr and the backend. The processor of a thread is the one of its first run, so each of
// these has a thread of its own.
static const uint32_t vector_add[] = {
	0x10611080u,  // vadduwm v3, v1, v2
	0x10800a8cu,  // vspltw v4, v1, 0
	LI(0, 252), SC1,
};
static uint32_t* vector_code;

static void start_vectors(struct emu_ppc_cpu* cpu, uint32_t model, const uint32_t* insns, size_t n)
{
	put(vector_code, insns, n);
	darling_ppc_invalidate(CODE, 4096);
	memset(cpu, 0, sizeof(*cpu));
	cpu->pc = CODE;
	cpu->ppc_model = model;
	calls = 0;
	seen_kind = 0;
}

static void* g4_thread(void* unused)
{
	(void) unused;
	struct emu_ppc_cpu cpu;

	const uint32_t scalar[] = { LI(0, 252), SC1 };
	start_vectors(&cpu, EMU_PPC_CPU_MODEL_G4, scalar, 2);
	darling_ppc_run(&cpu, &ops);
	check(calls == 1 && cpu.vector_valid == 0, "no vector registers from a thread that has not used AltiVec");

	const uint32_t mfvscr[] = { 0x10a00604u /* mfvscr v5 */, LI(0, 252), SC1 };
	start_vectors(&cpu, EMU_PPC_CPU_MODEL_G4, mfvscr, 3);
	darling_ppc_run(&cpu, &ops);
	check(calls == 1 && cpu.vector_valid != 0 && cpu.vscr == 0x00010000u && cpu.vr[5][13] == 1 && cpu.vr[5][15] == 0,
		"a thread starts in non-Java mode");

	start_vectors(&cpu, EMU_PPC_CPU_MODEL_G4, vector_add, 4);
	cpu.vector_valid = 1;
	cpu.vscr = 1;
	for (int i = 0; i < 16; i++) {
		cpu.vr[1][i] = (uint8_t) (i + 1);
		cpu.vr[2][i] = (uint8_t) (0x10 * (i & 3));
		cpu.vr[31][i] = (uint8_t) (0xf0 + i);
	}
	darling_ppc_run(&cpu, &ops);
	int sums = 1, splats = 1, kept = 1;
	for (int i = 0; i < 16; i++) {
		sums &= cpu.vr[3][i] == (uint8_t) (i + 1 + 0x10 * (i & 3));
		splats &= cpu.vr[4][i] == (i & 3) + 1;
		kept &= cpu.vr[31][i] == 0xf0 + i;
	}
	check(calls == 1 && cpu.vector_valid != 0, "vector code runs on a G4");
	check(sums && splats && kept, "the vector registers in the byte order of the guest's memory");
	check(cpu.vscr == 1, "the VSCR that mldr gave");
	return NULL;
}

static void* g3_thread(void* unused)
{
	(void) unused;
	struct emu_ppc_cpu cpu;
	start_vectors(&cpu, EMU_PPC_CPU_MODEL_G3, vector_add, 4);
	darling_ppc_run(&cpu, &ops);
	check(calls == 0 && seen_kind == EMU_PPC_EXCEPTION_PROGRAM && (seen_cause & EMU_PPC_CAUSE_ILLEGAL) &&
		seen_exc_pc == CODE, "a vector instruction is illegal on a G3");
	return NULL;
}

static void check_vectors(uint32_t* code)
{
	pthread_t thread;
	vector_code = code;
	check(pthread_create(&thread, NULL, g4_thread, NULL) == 0 && pthread_join(thread, NULL) == 0, "the G4 thread");
	check(pthread_create(&thread, NULL, g3_thread, NULL) == 0 && pthread_join(thread, NULL) == 0, "the G3 thread");
}

int main(void)
{
	check_guard_page();
	check_unknown_core();
	check(darling_ppc_abi_version() == EMU_PPC_BACKEND_ABI_VERSION, "the backend's ABI version");

	uint32_t* code = mmap((void*) (uintptr_t) CODE, 4096, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (code != (void*) (uintptr_t) CODE)
	{
		printf("FAIL: cannot map the guest's code at 0x%x\n", CODE);
		return 1;
	}

	struct emu_ppc_cpu cpu;
	const uint32_t syscalls[] = {
		LI(0, 4), LI(3, 1), LI(8, 99), SC1,
		0x7c641b78u,  // mr r4, r3: the result
		LI(0, 252), SC1,
	};
	run(code, syscalls, sizeof(syscalls) / 4, &cpu);
	check(calls == 2, "two system calls, the second one stopping the thread");
	check(seen_inst[0] == SC1 && seen_r0[0] == 4 && seen_r3[0] == 1 && seen_r8[0] == 99,
		"the instruction and the registers of the first call");
	check(seen_pc[0] == CODE + 16, "the pc of a system call is the instruction after it");
	check(cpu.gpr[4] == 0x1234, "the result in r3 reached the guest");
	check(cpu.pc == CODE + 7 * 4, "the registers at the stop");

	const uint32_t plain_sc[] = { LI(0, 252), SC0 };
	run(code, plain_sc, 2, &cpu);
	check(calls == 1 && ((seen_inst[0] >> 5) & 0x7f) == 0, "a plain sc is handed over with LEV 0");
	seen_inst[0] = 0;

	const uint32_t trap[] = { LI(3, 1), TRAP };
	run(code, trap, 2, &cpu);
	check(seen_kind == EMU_PPC_EXCEPTION_PROGRAM && (seen_cause & EMU_PPC_CAUSE_TRAP) && seen_exc_pc == CODE + 4,
		"tw 31 is a trap at its own pc");

	const uint32_t illegal[] = { 0x00000000u };
	run(code, illegal, 1, &cpu);
	check(seen_kind == EMU_PPC_EXCEPTION_PROGRAM && (seen_cause & EMU_PPC_CAUSE_ILLEGAL) && seen_exc_pc == CODE,
		"an illegal instruction");

	const uint32_t privileged[] = { 0x7c6000a6u };  // mfmsr r3
	run(code, privileged, 1, &cpu);
	check(seen_kind == EMU_PPC_EXCEPTION_PROGRAM && (seen_cause & EMU_PPC_CAUSE_PRIVILEGED),
		"a privileged instruction");

	const uint32_t tb[] = { MFTB(3), 0x7c8d42e6u /* mftbu r4 */, LI(0, 252), SC1 };
	run(code, tb, 4, &cpu);
	check(cpu.gpr[3] == 7 && cpu.gpr[4] == 5, "mftb and mftbu read the host's time base");

	const uint32_t fault[] = { LIS_R6_5000, LWZ_R5_0_R6 };
	run(code, fault, 2, &cpu);
	check(seen_kind == EMU_PPC_EXCEPTION_DATA && seen_exc_pc == CODE + 4 && fault_address == UNREADABLE,
		"a load from memory with no access is a data exception at the instruction");

	uint32_t* stub = mmap((void*) (uintptr_t) STUB, 4096, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	void* unreadable = mmap((void*) (uintptr_t) UNREADABLE, 4096, PROT_NONE,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (stub != (void*) (uintptr_t) STUB || unreadable != (void*) (uintptr_t) UNREADABLE)
	{
		printf("FAIL: cannot map the stub and the unreadable page\n");
		return 1;
	}
	put(stub, (const uint32_t[]) { SC3 }, 1);
	mprotect(stub, 4096, PROT_READ | PROT_EXEC);

	check_copies(code);
	pthread_t copier;
	int copies_ok = pthread_create(&copier, NULL, copies_thread, code) == 0 && pthread_join(copier, NULL) == 0;
	check(copies_ok, "the copies of a thread that never ran guest code");

	// the callee clobbers r14, which the outer run must get back; the second call runs the callee's translated block again
	const uint32_t callee[] = { 0x38630001u /* addi r3,r3,1 */, LI(14, 0), BLR };
	put(code + (NESTED_FN - CODE) / 4, callee, 3);
	const uint32_t outer[] = { LI(14, 55), LI(3, 41), LI(0, CALL_GUEST), SC1, MR_R4_R14, LI(0, CALL_GUEST), SC1,
		LIS_R6_5000, LWZ_R5_0_R6 };
	put(code + (OUTER_PROGRAM - CODE) / 4, outer, 9);
	memset(&cpu, 0, sizeof(cpu));
	cpu.pc = OUTER_PROGRAM;
	seen_kind = 0;
	darling_ppc_run(&cpu, &ops_nested);
	check(cpu.gpr[3] == 43, "a guest function called from a callback returns through the stub, twice");
	check(cpu.gpr[4] == 55 && cpu.gpr[14] == 55, "the outer run has its registers back after a nested run");
	check(seen_kind == EMU_PPC_EXCEPTION_DATA && fault_address == UNREADABLE && cpu.pc == OUTER_PROGRAM + 8 * 4,
		"a fault in the outer run after a nested run reaches the outer run's callback");

	const uint32_t thread_program[] = { LI(3, 9), LI(0, 252), SC1 };
	put(code + (THREAD_PROGRAM - CODE) / 4, thread_program, 3);
	// A thread's context goes with the thread: a cached core keeps a code space of 32 MiB for each, so contexts
	// that leaked would show as address space. One thread first, so that what the C library caches is in the baseline.
	uint32_t result;
	int threads_ok = run_guest_thread(&result) && result == 9;
	const long baseline_kb = vm_size_kb();
	for (int i = 0; i < 64; i++)
		threads_ok &= run_guest_thread(&result) && result == 9;
	check(threads_ok, "threads that run guest code and exit each have a context");
	const long growth_kb = vm_size_kb() - baseline_kb;
	check(baseline_kb > 0 && growth_kb < 64 * 1024, "the contexts of threads that exited are gone");
	if (growth_kb >= 64 * 1024)
		printf("      the address space grew by %ld KiB\n", growth_kb);

	// a core that translates runs the code it has until the range is invalidated; the interpreter always sees the new
	const char* core = getenv("DARLING_PPC_CORE");
	const int translates = core != NULL && (strcmp(core, "cached") == 0 || strcmp(core, "jit") == 0);
	uint32_t* rewritten = mmap((void*) (uintptr_t) REWRITTEN, 4096, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (rewritten != (void*) (uintptr_t) REWRITTEN)
	{
		printf("FAIL: cannot map the page that is rewritten\n");
		return 1;
	}
	rewrite(rewritten, 1);
	check(warm_rewritten(1), "the code of a read-only page runs");
	rewrite(rewritten, 2);
	if (translates)
		check(run_rewritten() == 1, "translated code of a read-only page stays until it is invalidated");
	darling_ppc_invalidate(REWRITTEN, 4);
	check(run_rewritten() == 2, "the rewritten code runs after darling_ppc_invalidate");
	rewrite(rewritten, 3);
	invalidate_on_other_thread(REWRITTEN, 4096);
	check(warm_rewritten(3), "a thread that never ran guest code can invalidate for the others");
	rewrite(rewritten, 4);
	invalidate_on_other_thread((uint64_t) 1 << 32 | REWRITTEN, 4096);
	invalidate_on_other_thread(REWRITTEN, 0);
	if (translates)
		check(run_rewritten() == 3, "a range past 4 GiB, or an empty one, invalidates nothing");
	darling_ppc_invalidate(0, (uint64_t) 1 << 32);
	check(run_rewritten() == 4, "a range of the whole 4 GiB invalidates the page");

	// munmap resets the page to unknown (PROT_NONE) before invalidating; remapping at the same address runs the new
	// code, and a writable mapping runs verified so a subsequent rewrite without invalidation is seen.
	munmap(rewritten, 4096);
	darling_ppc_protect(REWRITTEN, 4096, PROT_NONE);
	darling_ppc_invalidate(REWRITTEN, 4096);
	rewritten = mmap((void*) (uintptr_t) REWRITTEN, 4096, PROT_READ | PROT_WRITE | PROT_EXEC,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (rewritten != (void*) (uintptr_t) REWRITTEN)
	{
		printf("FAIL: cannot remap the page at REWRITTEN\n");
		return 1;
	}
	darling_ppc_protect(REWRITTEN, 4096, PROT_READ | PROT_WRITE | PROT_EXEC);
	darling_ppc_invalidate(REWRITTEN, 4096);
	put(rewritten, (const uint32_t[]) { LI(3, 5), LI(0, 252), SC1 }, 3);
	check(warm_rewritten(5), "remapped code at the same address runs");
	put(rewritten, (const uint32_t[]) { LI(3, 6), LI(0, 252), SC1 }, 3);
	check(run_rewritten() == 6, "writable page runs verified without invalidation");

	munmap(rewritten, 4096);
	check_vectors(code);
	munmap(code, 4096);
	return failures ? 1 : 0;
}
