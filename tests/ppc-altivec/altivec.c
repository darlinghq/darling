// Copyright (C) 2026 Lubos Dolezel
//
// AltiVec in a PowerPC program, and what the system says about the processor.
//
//   ppc_altivec G4   expects a 7400: the vector registers in signal contexts (<ppc/_mcontext.h>: struct
//                    ppc_vector_state, uc_mcsize), thread states, threads, fork, setjmp and contexts
//   ppc_altivec G3   expects a 750: a vector instruction is an illegal one
//
// Each check prints a line; the last one is PASS or the number of failures. The program is G3 code, so that it runs on
// both; the vector instructions are in vectors.s.
#define _XOPEN_SOURCE 600
#define _DARWIN_C_SOURCE 1
#include <errno.h>
#include <mach/mach.h>
#include <mach-o/arch.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <ucontext.h>
#include <unistd.h>
#include <CoreServices/CoreServices.h>

struct vectors {
	uint32_t v[32][4];
	uint32_t vscr[4];
} __attribute__((aligned(16)));

extern void vec_load(const struct vectors* set);
extern void vec_store(struct vectors* set);
extern void vec_spin(const struct vectors* before, const volatile int* go_on, struct vectors* after);
extern unsigned int vrsave_get(void);
extern void vrsave_set(unsigned int);
extern unsigned int stack_pointer(void);

extern int _cpu_has_altivec, _cpu_capabilities;

#define NON_JAVA 0x00010000u
#define SATURATED 0x00000001u
#define VECTOR_STATE_COUNT 144 // PPC_VECTOR_STATE_COUNT
#define SIZE_WITHOUT_VECTORS offsetof(struct __darwin_mcontext, __vs)

static int failures;
static int g4;

static void expect(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	failures += !ok;
}

static void fill(struct vectors* set, uint32_t seed, uint32_t vscr)
{
	memset(set, 0, sizeof(*set));
	for (int i = 0; i < 32; i++)
		for (int j = 0; j < 4; j++)
			set->v[i][j] = seed + (uint32_t)i * 0x01010101u + (uint32_t)j * 0x11u;
	set->vscr[3] = vscr;
}

static int same(const struct vectors* a, const struct vectors* b)
{
	return memcmp(a, b, sizeof(*a)) == 0;
}

// v20 to v31, which a function preserves
static int same_nonvolatile(const struct vectors* a, const struct vectors* b)
{
	return memcmp(a->v[20], b->v[20], 12 * 16) == 0;
}

// ---- what the system says

static int int_sysctl(const char* name, int* value)
{
	size_t size = sizeof(*value);
	*value = -1;
	return sysctlbyname(name, value, &size, NULL, 0);
}

static void test_processor(void)
{
	int value;
	expect(int_sysctl("hw.cputype", &value) == 0 && value == CPU_TYPE_POWERPC, "hw.cputype");
	expect(int_sysctl("hw.cpusubtype", &value) == 0 &&
		value == (g4 ? CPU_SUBTYPE_POWERPC_7400 : CPU_SUBTYPE_POWERPC_750), "hw.cpusubtype");
	expect(int_sysctl("hw.vectorunit", &value) == 0 && value == g4, "hw.vectorunit");
	int mib[2] = { CTL_HW, HW_VECTORUNIT };
	size_t size = sizeof(value);
	value = -1;
	expect(sysctl(mib, 2, &value, &size, NULL, 0) == 0 && value == g4, "CTL_HW, HW_VECTORUNIT");
	const int result = int_sysctl("hw.optional.altivec", &value);
	expect(g4 ? result == 0 && value == 1 : result == -1 && errno == ENOENT, "hw.optional.altivec");
	expect(int_sysctl("hw.optional.floatingpoint", &value) == 0 && value == 1, "hw.optional.floatingpoint");
	expect(int_sysctl("hw.optional.stfiwx", &value) == 0 && value == 1, "hw.optional.stfiwx");
	expect(int_sysctl("hw.optional.64bitops", &value) == -1 && errno == ENOENT, "no hw.optional.64bitops");
	expect(int_sysctl("hw.cpu64bit_capable", &value) == 0 && value == 0, "hw.cpu64bit_capable");

	host_basic_info_data_t info;
	mach_msg_type_number_t count = HOST_BASIC_INFO_COUNT;
	expect(host_info(mach_host_self(), HOST_BASIC_INFO, (host_info_t)&info, &count) == KERN_SUCCESS &&
		info.cpu_type == CPU_TYPE_POWERPC &&
		info.cpu_subtype == (g4 ? CPU_SUBTYPE_POWERPC_7400 : CPU_SUBTYPE_POWERPC_750), "host_info(HOST_BASIC_INFO)");
	const NXArchInfo* arch = NXGetLocalArchInfo();
	expect(arch != NULL && strcmp(arch->name, g4 ? "ppc7400" : "ppc750") == 0, "NXGetLocalArchInfo");

	// <machine/cpu_capabilities.h>: the capability bits, and the byte that hand-written code tests
	const uint32_t capabilities = *(const volatile uint32_t*)0xffff8020;
	expect((capabilities & 1) == (uint32_t)g4, "the AltiVec bit of the commpage");
	expect(*(const volatile signed char*)0xffff8024 == (g4 ? -1 : 0), "the AltiVec byte of the commpage");
	expect(_cpu_has_altivec == g4 && (uint32_t)_cpu_capabilities == capabilities, "_cpu_has_altivec, _cpu_capabilities");

	SInt32 answer;
	expect(Gestalt('cput', &answer) == noErr && answer == (g4 ? 0x010C : 0x0108), "Gestalt(gestaltNativeCPUtype)");
	expect(Gestalt('cpuf', &answer) == noErr && answer == (g4 ? 0x010C : 0x0108), "Gestalt(gestaltNativeCPUfamily)");
	expect(Gestalt('ppcf', &answer) == noErr && ((answer >> 4) & 1) == g4 && (answer & 7) == 7,
		"Gestalt(gestaltPowerPCProcessorFeatures)");
}

// ---- alignment

static volatile unsigned int g_handler_sp, g_thread_sp;

static void sp_handler(int sig)
{
	g_handler_sp = stack_pointer();
}

static void* sp_thread(void* arg)
{
	g_thread_sp = stack_pointer();
	return NULL;
}

static void test_alignment(void)
{
	int aligned = 1;
	for (size_t size = 1; size < 70000; size += size / 3 + 1) {
		void* p = malloc(size);
		void* q = calloc(1, size);
		p = realloc(p, size + 5);
		aligned &= ((uintptr_t)p & 15) == 0 && ((uintptr_t)q & 15) == 0;
		free(p);
		free(q);
	}
	expect(aligned, "malloc, calloc and realloc give multiples of 16");
	Ptr ptr = NewPtr(40);
	expect(ptr != NULL && ((uintptr_t)ptr & 15) == 0, "NewPtr gives a multiple of 16");
	DisposePtr(ptr);
	expect((stack_pointer() & 15) == 0, "the stack of main");
	pthread_t thread;
	pthread_create(&thread, NULL, sp_thread, NULL);
	pthread_join(thread, NULL);
	expect(g_thread_sp != 0 && (g_thread_sp & 15) == 0, "the stack of a thread");
	signal(SIGUSR1, sp_handler);
	raise(SIGUSR1);
	expect(g_handler_sp != 0 && (g_handler_sp & 15) == 0, "the stack of a signal handler");
	signal(SIGUSR1, SIG_DFL);
}

// ---- signals

static struct vectors g_handler_set __attribute__((aligned(16)));
static volatile int g_go_on;
static volatile size_t g_mcsize;
static struct vectors g_seen __attribute__((aligned(16)));
static volatile unsigned int g_seen_valid;
static volatile int g_change;

static void vector_handler(int sig, siginfo_t* info, void* context)
{
	ucontext_t* uc = context;
	g_mcsize = uc->uc_mcsize;
	memcpy(g_seen.v, &uc->uc_mcontext->__vs, 32 * 16);
	memcpy(g_seen.vscr, (char*)&uc->uc_mcontext->__vs + 32 * 16, 16);
	g_seen_valid = uc->uc_mcontext->__vs.__save_vrvalid;
	if (g_change) {
		((uint32_t*)&uc->uc_mcontext->__vs)[4 * 5 + 1] = 0xfeedface;
		((uint32_t*)&uc->uc_mcontext->__vs)[4 * 31 + 3] = 0xcafe0031;
		((uint32_t*)&uc->uc_mcontext->__vs)[4 * 32 + 3] = SATURATED;
	}
	if (g4)
		vec_load(&g_handler_set);
	g_go_on = 1;
}

static void install(int sig, void (*handler)(int, siginfo_t*, void*))
{
	struct sigaction action;
	memset(&action, 0, sizeof(action));
	action.sa_sigaction = handler;
	action.sa_flags = SA_SIGINFO;
	sigaction(sig, &action, NULL);
}

static void* kill_thread(void* arg)
{
	usleep(100000);
	pthread_kill(*(pthread_t*)arg, SIGUSR2);
	return NULL;
}

static void* unused_thread(void* arg)
{
	raise(SIGUSR2);
	return NULL;
}

static void test_signals(void)
{
	struct vectors before, after;
	install(SIGUSR2, vector_handler);
	fill(&g_handler_set, 0x80000000, SATURATED);

	// a thread that has not used AltiVec: the machine context ends before the vector state
	pthread_t thread;
	g_change = 0;
	pthread_create(&thread, NULL, unused_thread, NULL);
	pthread_join(thread, NULL);
	expect(g_mcsize == SIZE_WITHOUT_VECTORS, "uc_mcsize of a thread that has not used AltiVec");

	// interrupted in the middle of its vector code by another thread's signal
	pthread_t self = pthread_self();
	fill(&before, 0x01000000, NON_JAVA);
	g_go_on = 0;
	pthread_create(&thread, NULL, kill_thread, &self);
	vec_spin(&before, &g_go_on, &after);
	pthread_join(thread, NULL);
	expect(same(&before, &after), "a handler that uses the vector registers leaves those of the interrupted code");
	expect(g_mcsize == sizeof(struct __darwin_mcontext), "uc_mcsize of a thread that has used AltiVec");
	expect(same(&before, &g_seen) && g_seen_valid != 0, "the vector state of the context");

	g_change = 1;
	g_go_on = 0;
	pthread_create(&thread, NULL, kill_thread, &self);
	vec_spin(&before, &g_go_on, &after);
	pthread_join(thread, NULL);
	before.v[5][1] = 0xfeedface;
	before.v[31][3] = 0xcafe0031;
	before.vscr[3] = SATURATED;
	expect(same(&before, &after), "a change of the context's vector state takes effect");
	g_change = 0;

	// many of them, from a timer
	fill(&before, 0x02000000, 0);
	struct itimerval timer = { { 0, 1000 }, { 0, 1000 } }, off = { { 0, 0 }, { 0, 0 } };
	install(SIGALRM, vector_handler);
	setitimer(ITIMER_REAL, &timer, NULL);
	int held = 1;
	for (int i = 0; i < 200; i++) {
		g_go_on = 0;
		vec_spin(&before, &g_go_on, &after);
		held &= same(&before, &after);
	}
	setitimer(ITIMER_REAL, &off, NULL);
	expect(held, "200 timer signals in vector code");
	signal(SIGALRM, SIG_IGN);
	signal(SIGUSR2, SIG_DFL);
}

// ---- threads

struct spinner {
	struct vectors before, after;
	volatile int ready, go_on;
	int use_vectors;
	pthread_t thread;
	mach_port_t port;
};

static void* spin(void* arg)
{
	struct spinner* s = arg;
	s->ready = 1;
	if (s->use_vectors) {
		vec_spin(&s->before, &s->go_on, &s->after);
	} else {
		while (!s->go_on)
			;
		vec_store(&s->after);
	}
	return NULL;
}

static void* wait_scalar(void* arg)
{
	struct spinner* s = arg;
	s->ready = 1;
	while (!s->go_on)
		;
	return NULL;
}

static struct spinner* start_spinner(int use_vectors, uint32_t seed)
{
	struct spinner* s = calloc(1, sizeof(*s));
	fill(&s->before, seed, NON_JAVA);
	s->use_vectors = use_vectors;
	pthread_create(&s->thread, NULL, spin, s);
	while (!s->ready)
		usleep(1000);
	usleep(50000);
	s->port = pthread_mach_thread_np(s->thread);
	return s;
}

static void end_spinner(struct spinner* s)
{
	s->go_on = 1;
	pthread_join(s->thread, NULL);
}

static void test_thread_state(void)
{
	uint32_t state[VECTOR_STATE_COUNT];
	mach_msg_type_number_t count = VECTOR_STATE_COUNT;

	struct spinner* s = start_spinner(1, 0x03000000);
	expect(thread_suspend(s->port) == KERN_SUCCESS, "thread_suspend");
	expect(thread_get_state(s->port, PPC_VECTOR_STATE, (thread_state_t)state, &count) == KERN_SUCCESS &&
		count == VECTOR_STATE_COUNT && memcmp(state, &s->before, sizeof(s->before)) == 0 && state[136] != 0,
		"thread_get_state(PPC_VECTOR_STATE)");
	count = VECTOR_STATE_COUNT - 1;
	expect(thread_get_state(s->port, PPC_VECTOR_STATE, (thread_state_t)state, &count) == KERN_INVALID_ARGUMENT,
		"thread_get_state with a count that is too small");
	state[4 * 7] = 0x77777777;
	state[4 * 32 + 3] = 0;
	expect(thread_set_state(s->port, PPC_VECTOR_STATE, (thread_state_t)state, VECTOR_STATE_COUNT) == KERN_SUCCESS,
		"thread_set_state(PPC_VECTOR_STATE)");
	ppc_thread_state_t regs;
	count = PPC_THREAD_STATE_COUNT;
	expect(thread_get_state(s->port, PPC_THREAD_STATE, (thread_state_t)&regs, &count) == KERN_SUCCESS &&
		regs.__r1 != 0 && regs.__srr0 != 0, "thread_get_state(PPC_THREAD_STATE)");
	ppc_float_state_t floats;
	count = PPC_FLOAT_STATE_COUNT;
	expect(thread_get_state(s->port, PPC_FLOAT_STATE, (thread_state_t)&floats, &count) == KERN_SUCCESS,
		"thread_get_state(PPC_FLOAT_STATE)");
	thread_resume(s->port);
	end_spinner(s);
	s->before.v[7][0] = 0x77777777;
	s->before.vscr[3] = 0;
	expect(same(&s->before, &s->after), "the registers that thread_set_state gave");
	free(s);

	// a thread that has not used AltiVec
	s = start_spinner(0, 0);
	thread_suspend(s->port);
	count = VECTOR_STATE_COUNT;
	int unused = thread_get_state(s->port, PPC_VECTOR_STATE, (thread_state_t)state, &count) == KERN_SUCCESS;
	for (int i = 0; i < 128; i++)
		unused &= state[i] == 0x7fffdead;
	expect(unused && state[4 * 32 + 3] == NON_JAVA && state[136] == 0, "the vector state of a thread without vectors");
	fill(&s->before, 0x04000000, 0);
	memcpy(state, &s->before, sizeof(s->before));
	thread_set_state(s->port, PPC_VECTOR_STATE, (thread_state_t)state, VECTOR_STATE_COUNT);
	thread_resume(s->port);
	end_spinner(s);
	expect(same(&s->before, &s->after), "vector registers given to a thread without them");
	free(s);
}

static void* first_vscr(void* arg)
{
	vec_store(arg);
	return NULL;
}

static void test_threads(void)
{
	struct vectors set, mine, fresh;
	pthread_t thread;
	fill(&set, 0x05000000, 0);
	vrsave_set(0xffffffff);
	vec_load(&set);
	pthread_create(&thread, NULL, first_vscr, &fresh);
	pthread_join(thread, NULL);
	getppid();
	usleep(1000);
	vec_store(&mine);
	expect(same_nonvolatile(&set, &mine) && vrsave_get() == 0xffffffff, "v20-v31 and VRSAVE after calls and another thread");
	expect(fresh.vscr[3] == NON_JAVA, "the VSCR of a new thread");

	struct spinner* s[4];
	for (int i = 0; i < 4; i++)
		s[i] = start_spinner(1, 0x10000000u * (uint32_t)(i + 1));
	int own = 1;
	for (int i = 0; i < 4; i++) {
		end_spinner(s[i]);
		own &= same(&s[i]->before, &s[i]->after);
		free(s[i]);
	}
	expect(own, "each thread has its own vector registers");

	vec_load(&set);
	const pid_t child = fork();
	if (child == 0) {
		vec_store(&mine);
		_exit(same_nonvolatile(&set, &mine) && vrsave_get() == 0xffffffff ? 0 : 1);
	}
	int status = -1;
	waitpid(child, &status, 0);
	expect(WIFEXITED(status) && WEXITSTATUS(status) == 0, "the vector registers of a forked child");
	vrsave_set(0);
}

// ---- jumps and contexts

static void test_jumps(void)
{
	static struct vectors set, other, after;
	fill(&set, 0x06000000, NON_JAVA);
	fill(&other, 0x07000000, NON_JAVA);

	static jmp_buf env;
	vrsave_set(0xffffffff);
	vec_load(&set);
	if (setjmp(env) == 0) {
		vec_load(&other);
		longjmp(env, 1);
	}
	vec_store(&after);
	// setjmp() keeps VRSAVE for the registers it saves: v20-v31
	expect(same_nonvolatile(&set, &after) && (vrsave_get() & 0xfff) == 0xfff, "setjmp and longjmp");
	vec_load(&set);
	if (_setjmp(env) == 0) {
		vec_load(&other);
		_longjmp(env, 1);
	}
	vec_store(&after);
	expect(same_nonvolatile(&set, &after), "_setjmp and _longjmp");
	static sigjmp_buf sigenv;
	vec_load(&set);
	if (sigsetjmp(sigenv, 1) == 0) {
		vec_load(&other);
		siglongjmp(sigenv, 1);
	}
	vec_store(&after);
	expect(same_nonvolatile(&set, &after), "sigsetjmp and siglongjmp");
	vrsave_set(0);
}

static ucontext_t g_main_context, g_function_context;
static struct vectors g_context_set __attribute__((aligned(16))), g_context_after __attribute__((aligned(16)));
static volatile int g_context_alignment;

static void context_function(void)
{
	g_context_alignment = (stack_pointer() & 15) == 0;
	vrsave_set(0xffffffff);
	vec_load(&g_context_set);
	swapcontext(&g_function_context, &g_main_context);
	vec_store(&g_context_after);
}

static void test_contexts(void)
{
	static struct vectors set, other, after;
	static ucontext_t context;
	static volatile int again;
	fill(&set, 0x08000000, NON_JAVA);
	fill(&other, 0x09000000, NON_JAVA);
	fill(&g_context_set, 0x0a000000, NON_JAVA);

	vrsave_set(0xffffffff);
	vec_load(&set);
	again = 0;
	getcontext(&context);
	if (!again) {
		again = 1;
		vec_load(&other);
		setcontext(&context);
	}
	vec_store(&after);
	expect(same_nonvolatile(&set, &after) && vrsave_get() == 0xffffffff, "getcontext and setcontext");

	static char stack[65536] __attribute__((aligned(16)));
	getcontext(&g_function_context);
	g_function_context.uc_stack.ss_sp = stack;
	g_function_context.uc_stack.ss_size = sizeof(stack);
	g_function_context.uc_link = &g_main_context;
	makecontext(&g_function_context, context_function, 0);
	vec_load(&set);
	swapcontext(&g_main_context, &g_function_context);
	vec_store(&after);
	expect(same_nonvolatile(&set, &after), "swapcontext, back in the first context");
	expect(g_context_alignment, "the stack of a context");
	vec_load(&other);
	swapcontext(&g_main_context, &g_function_context);
	expect(same_nonvolatile(&g_context_set, &g_context_after), "swapcontext, back in the second context");
	vrsave_set(0);
}

// ---- without AltiVec

static sigjmp_buf g_escape;
static volatile int g_ill_code;
static volatile unsigned int g_ill_pc;

static void ill_handler(int sig, siginfo_t* info, void* context)
{
	g_ill_code = info->si_code;
	g_ill_pc = ((ucontext_t*)context)->uc_mcontext->__ss.__srr0;
	g_mcsize = ((ucontext_t*)context)->uc_mcsize;
	siglongjmp(g_escape, 1);
}

// The registers and the start of the context are where they always were, and the context ends before the vector state
static void old_layout_handler(int sig, siginfo_t* info, void* context)
{
	ucontext_t* uc = context;
	g_mcsize = uc->uc_mcsize;
	g_change = offsetof(struct __darwin_mcontext, __ss) == 32 && offsetof(struct __darwin_mcontext, __fs) == 32 + 160 &&
		SIZE_WITHOUT_VECTORS == 456 && uc->uc_mcontext->__ss.__srr0 != 0 && (uc->uc_mcontext->__ss.__r1 & 15) == 0 &&
		uc->uc_mcontext->__fs.__fpregs[14] == 1234.5;
	uc->uc_mcontext->__fs.__fpregs[14] = -2.25;
}

static void test_no_altivec(void)
{
	install(SIGUSR2, old_layout_handler);
	register double f14 __asm__("fr14") = 1234.5;
	__asm__ volatile("" : "+f"(f14));
	raise(SIGUSR2);
	__asm__ volatile("" : "+f"(f14));
	expect(g_change && g_mcsize == 456 && f14 == -2.25, "the machine context without vector state: 456 bytes, both ways");
	signal(SIGUSR2, SIG_DFL);

	// XNU has no error for this: a thread without vector registers has the state of one that has not used them
	uint32_t state[VECTOR_STATE_COUNT];
	mach_msg_type_number_t count = VECTOR_STATE_COUNT;
	struct spinner* s = calloc(1, sizeof(*s));
	pthread_create(&s->thread, NULL, wait_scalar, s);
	while (!s->ready)
		usleep(1000);
	s->port = pthread_mach_thread_np(s->thread);
	thread_suspend(s->port);
	int unused = thread_get_state(s->port, PPC_VECTOR_STATE, (thread_state_t)state, &count) == KERN_SUCCESS;
	for (int i = 0; i < 128; i++)
		unused &= state[i] == 0x7fffdead;
	expect(unused && state[4 * 32 + 3] == NON_JAVA && state[136] == 0, "PPC_VECTOR_STATE on a processor without AltiVec");
	count = VECTOR_STATE_COUNT - 1;
	expect(thread_get_state(s->port, PPC_VECTOR_STATE, (thread_state_t)state, &count) == KERN_INVALID_ARGUMENT,
		"PPC_VECTOR_STATE with a count that is too small");
	thread_resume(s->port);
	end_spinner(s);
	free(s);

	static struct vectors set;
	int raised = 0;
	install(SIGILL, ill_handler);
	if (sigsetjmp(g_escape, 1) == 0)
		vec_load(&set);
	else
		raised = 1;
	// the function's second instruction is its first vector instruction
	expect(raised && g_ill_code == ILL_ILLOPC && g_ill_pc == (unsigned int)(uintptr_t)vec_load + 4,
		"a vector instruction is an illegal instruction");
	expect(g_mcsize == SIZE_WITHOUT_VECTORS, "uc_mcsize without AltiVec");
	signal(SIGILL, SIG_DFL);

	static jmp_buf env;
	static ucontext_t context;
	static volatile int times;
	if (setjmp(env) == 0)
		longjmp(env, 1);
	times = 0;
	getcontext(&context);
	if (times++ == 0)
		setcontext(&context);
	expect(times == 2, "longjmp and setcontext on a processor without AltiVec");
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc != 2 || (strcmp(argv[1], "G3") != 0 && strcmp(argv[1], "G4") != 0)) {
		fprintf(stderr, "usage: ppc_altivec G3|G4\n");
		return 2;
	}
	g4 = strcmp(argv[1], "G4") == 0;
	test_processor();
	test_alignment();
	if (g4) {
		test_signals();
		test_thread_state();
		test_threads();
		test_jumps();
		test_contexts();
	} else {
		test_no_altivec();
	}
	if (failures != 0) {
		printf("%d checks failed\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
