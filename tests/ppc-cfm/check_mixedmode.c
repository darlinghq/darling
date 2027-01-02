/* SPDX-License-Identifier: GPL-3.0-only */
/* The Mixed Mode Manager of LaunchCFMApp (cfm_mixedmode.c): the decoding of a ProcInfoType, NewRoutineDescriptor for
   either ISA, CallUniversalProc's arguments and result, and the refusals. The expected values are written out from
   "Inside Macintosh: PowerPC System Software", chapter 2, not taken from the code. Plain C11 on the host (GUESS M1 to M3). */
#include "cfm_bridge.h"
#include "cfm_mixedmode.h"
#include "cfm_test.h"

enum { ARENA_PAGES = 4 };
static uint8_t arena[ARENA_PAGES * CFM_PAGE_SIZE] __attribute__((aligned(CFM_PAGE_SIZE)));
static unsigned pages;

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	(void)ctx;
	if (length != CFM_PAGE_SIZE || pages == ARENA_PAGES)
		return 0;
	*host = arena + pages * CFM_PAGE_SIZE;
	*address = 0x30000000u + pages * CFM_PAGE_SIZE;
	pages++;
	return 1;
}

static int fake_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	(void)ctx; (void)host; (void)length; (void)prot;
	return 1;
}

static void fake_flush(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx; (void)address; (void)length;
}

static struct { unsigned calls; uint32_t code, args[CFM_INVOKE_ARGS], r3; } invoked;

static uint32_t fake_invoke(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	(void)ctx;
	invoked.calls++;
	invoked.code = code;
	memcpy(invoked.args, args, sizeof invoked.args);
	return invoked.r3;
}

/* From the book: uppGrowZoneProcInfo = kPascalStackBased | RESULT_SIZE(four bytes) | STACK_ROUTINE_PARAMETER(1, four
   bytes), and "a routine that passes its parameters on the stack according to normal C conventions has 0001" */
enum { C_STACK = 1, PASCAL_STACK = 0, RESULT_4 = 3u << 4, RESULT_2 = 2u << 4, RESULT_1 = 1u << 4 };
#define PARAM(n, code) ((uint32_t)(code) << (6 + 2 * ((n) - 1)))

static void test_decode(void)
{
	struct cfm_procinfo i;

	CHECK("a Pascal routine with a four-byte result and one four-byte parameter", cfm_procinfo_decode(PASCAL_STACK
		| RESULT_4 | PARAM(1, 3), &i) == CFM_MM_OK && i.result_size == 4 && i.count == 1 && i.size[0] == 4);
	CHECK("a bare C routine: no result, no parameter", cfm_procinfo_decode(C_STACK, &i) == CFM_MM_OK
		&& i.result_size == 0 && i.count == 0);
	CHECK("result sizes 1 and 2", cfm_procinfo_decode(C_STACK | RESULT_1, &i) == CFM_MM_OK && i.result_size == 1
		&& cfm_procinfo_decode(C_STACK | RESULT_2, &i) == CFM_MM_OK && i.result_size == 2);
	CHECK("parameter sizes 1, 2, 4 in order", cfm_procinfo_decode(C_STACK | PARAM(1, 1) | PARAM(2, 2) | PARAM(3, 3), &i)
		== CFM_MM_OK && i.count == 3 && i.size[0] == 1 && i.size[1] == 2 && i.size[2] == 4);
	CHECK("Think C is stack based too", cfm_procinfo_decode(5 | PARAM(1, 3), &i) == CFM_MM_OK && i.count == 1);
	CHECK("the first parameter of size 0 ends the list", cfm_procinfo_decode(C_STACK | PARAM(1, 3) | PARAM(3, 3), &i)
		== CFM_MM_OK && i.count == 1);
	CHECK("thirteen parameters, the most a ProcInfoType holds", cfm_procinfo_decode(C_STACK | 0xFFFFFFC0u, &i) == CFM_MM_OK
		&& i.count == 13 && i.size[12] == 4);
	/* uppVBLProcInfo: register based, one four-byte parameter in A0 (register 4 of the four data and four address registers a procedure
	   information can name), no result: the parameter reaches a PowerPC routine as its first (GUESS M5) */
	CHECK("a register based procedure information has its parameters in the 5-bit fields from bit 11", cfm_procinfo_decode(2 | ((3u | 4u << 2) << 11), &i)
		== CFM_MM_OK && i.count == 1 && i.size[0] == 4 && i.result_size == 0
		&& cfm_procinfo_decode(2 | (1u << 4) | ((3u | 4u << 2) << 11) | ((2u | 1u << 2) << 16), &i) == CFM_MM_OK && i.count == 2
		&& i.size[1] == 2 && i.result_size == 1 && cfm_procinfo_decode(2, &i) == CFM_MM_OK && i.count == 0);
	CHECK("dispatched and special case are refused", cfm_procinfo_decode(8, &i) == CFM_MM_ERR_CONVENTION && cfm_procinfo_decode(9, &i) == CFM_MM_ERR_CONVENTION
		&& cfm_procinfo_decode(12, &i) == CFM_MM_ERR_CONVENTION && cfm_procinfo_decode(14, &i) == CFM_MM_ERR_CONVENTION
		&& cfm_procinfo_decode(15, &i) == CFM_MM_ERR_CONVENTION && cfm_procinfo_decode(3, &i) == CFM_MM_ERR_CONVENTION);
}

static struct cfm_host host(void)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.map = fake_map;
	h.protect = fake_protect;
	h.flush = fake_flush;
	return h;
}

static void test_new(void)
{
	struct cfm_host h = host();
	struct cfm_upp u;
	uint32_t d = 0xDEADBEEFu, d2 = 0, other = 0;
	const uint32_t info = C_STACK | RESULT_4 | PARAM(1, 3) | PARAM(2, 3);

	pages = 0;
	cfm_upp_init(&u, &h);
	CHECK("a PowerPC descriptor is made", cfm_new_routine_descriptor(&u, 0x30008000u, info, CFM_ISA_POWERPC, &d)
		== CFM_MM_OK && d != 0 && d != 0x30008000u);
	CHECK("it is the reverse thunk of the vector", cfm_upp_is_thunk(&u, d));
	CHECK("the same procedure gives the same descriptor", cfm_new_routine_descriptor(&u, 0x30008000u, info,
		CFM_ISA_POWERPC, &d2) == CFM_MM_OK && d2 == d);
	CHECK("another procedure gives another", cfm_new_routine_descriptor(&u, 0x30008008u, info, CFM_ISA_POWERPC, &other)
		== CFM_MM_OK && other != d);
	d = 0xDEADBEEFu;
	CHECK("a NULL procedure gives NULL", cfm_new_routine_descriptor(&u, 0, info, CFM_ISA_POWERPC, &d) == CFM_MM_OK && d == 0);
	d = 0xDEADBEEFu;
	CHECK("a NULL procedure gives NULL whatever the ISA", cfm_new_routine_descriptor(&u, 0, info, CFM_ISA_M68K, &d)
		== CFM_MM_OK && d == 0);
	CHECK("a 68K routine is refused", cfm_new_routine_descriptor(&u, 0x30008000u, info, CFM_ISA_M68K, &d) == CFM_MM_ERR_M68K);
	CHECK("an unknown ISA is refused", cfm_new_routine_descriptor(&u, 0x30008000u, info, 2, &d) == CFM_MM_ERR_ISA);
	CHECK("a dispatched routine is refused", cfm_new_routine_descriptor(&u, 0x30008000u, 8, CFM_ISA_POWERPC, &d)
		== CFM_MM_ERR_CONVENTION);
	CHECK("a refusal makes no descriptor", u.count == 2);
	CHECK("a pointer that is no descriptor is none", !cfm_upp_is_thunk(&u, 0x30008000u) && !cfm_upp_is_thunk(&u, 0)
		&& !cfm_upp_is_thunk(&u, d + 4));
	cfm_upp_destroy(&u);
	pages = ARENA_PAGES;  /* no page left for a thunk */
	cfm_upp_init(&u, &h);
	d = 0xDEADBEEFu;
	CHECK("no memory for a thunk is refused, not answered with the vector", cfm_new_routine_descriptor(&u, 0x30008010u, info,
		CFM_ISA_POWERPC, &d) == CFM_MM_ERR_MEMORY);
	cfm_upp_destroy(&u);
}

static void test_call(void)
{
	struct cfm_host h = host();
	struct cfm_upp u;
	uint32_t d, r = 0xDEADBEEFu;
	const uint32_t args[CFM_MM_CALL_PARAMS] = { 30, 12, 7, 8, 9, 10, 11, 12 };
	const uint32_t info2 = C_STACK | RESULT_4 | PARAM(1, 3) | PARAM(2, 3);
	const uint32_t info8 = info2 | PARAM(3, 3) | PARAM(4, 3) | PARAM(5, 3) | PARAM(6, 3) | PARAM(7, 3) | PARAM(8, 3);

	pages = 0;
	cfm_upp_init(&u, &h);
	cfm_new_routine_descriptor(&u, 0x30008000u, info2, CFM_ISA_POWERPC, &d);
	memset(&invoked, 0, sizeof invoked);
	invoked.r3 = 0x1234ABCDu;
	CHECK("a call goes to the descriptor with the arguments and the result comes back", cfm_call_universal(&u,
		fake_invoke, NULL, d, info2, args, CFM_MM_REG_PARAMS, &r) == CFM_MM_OK && invoked.calls == 1 && invoked.code == d
		&& invoked.args[0] == 30 && invoked.args[1] == 12 && r == 0x1234ABCDu);
	CHECK("only the declared parameters are passed, the other slots are 0, r9 and r10 included", invoked.args[2] == 0
		&& invoked.args[3] == 0 && invoked.args[4] == 0 && invoked.args[5] == 0 && invoked.args[6] == 0 && invoked.args[7] == 0);
	CHECK("a one-byte result is narrowed, zero-extended (GUESS M3)", cfm_call_universal(&u, fake_invoke, NULL, d,
		C_STACK | RESULT_1, args, CFM_MM_REG_PARAMS, &r) == CFM_MM_OK && r == 0xCDu);
	CHECK("a two-byte result too", cfm_call_universal(&u, fake_invoke, NULL, d, C_STACK | RESULT_2, args, CFM_MM_REG_PARAMS, &r) == CFM_MM_OK
		&& r == 0xABCDu);
	CHECK("no result gives 0, whatever r3 held", cfm_call_universal(&u, fake_invoke, NULL, d, C_STACK, args, CFM_MM_REG_PARAMS, &r) == CFM_MM_OK
		&& r == 0);
	memset(&invoked, 0, sizeof invoked);
	CHECK("more than the six in registers are refused, not called, without the caller's stack", cfm_call_universal(&u, fake_invoke, NULL, d, info2
		| PARAM(3, 3) | PARAM(4, 3) | PARAM(5, 3) | PARAM(6, 3) | PARAM(7, 3), args, CFM_MM_REG_PARAMS, &r) == CFM_MM_ERR_STACK_PARAMS
		&& invoked.calls == 0);
	CHECK("six are passed, in order", cfm_call_universal(&u, fake_invoke, NULL, d, info2 | PARAM(3, 3) | PARAM(4, 3)
		| PARAM(5, 3) | PARAM(6, 3), args, CFM_MM_REG_PARAMS, &r) == CFM_MM_OK && invoked.calls == 1 && memcmp(invoked.args, args, 6 * sizeof args[0]) == 0
		&& invoked.args[6] == 0 && invoked.args[7] == 0);
	memset(&invoked, 0, sizeof invoked);
	CHECK("with the caller's stack eight are passed, in order", cfm_call_universal(&u, fake_invoke, NULL, d, info8, args,
		CFM_MM_CALL_PARAMS, &r) == CFM_MM_OK && invoked.calls == 1 && memcmp(invoked.args, args, sizeof args) == 0);
	memset(&invoked, 0, sizeof invoked);
	CHECK("nine are refused, not called", cfm_call_universal(&u, fake_invoke, NULL, d, info8 | PARAM(9, 3), args,
		CFM_MM_CALL_PARAMS, &r) == CFM_MM_ERR_STACK_PARAMS && invoked.calls == 0);
	invoked.r3 = 0x1234ABCDu;
	CHECK("a function of the process is called as it is", cfm_call_native(fake_invoke, NULL, 0x90001230u, C_STACK | RESULT_2
		| PARAM(1, 3), args, CFM_MM_REG_PARAMS, &r) == CFM_MM_OK && invoked.calls == 1 && invoked.code == 0x90001230u
		&& invoked.args[0] == 30 && invoked.args[1] == 0 && r == 0xABCDu);
	memset(&invoked, 0, sizeof invoked);
	CHECK("a pointer that is no descriptor is refused, not called", cfm_call_universal(&u, fake_invoke, NULL, 0x30008000u,
		info2, args, CFM_MM_REG_PARAMS, &r) == CFM_MM_ERR_NOT_DESCRIPTOR && invoked.calls == 0);
	CHECK("so is NULL", cfm_call_universal(&u, fake_invoke, NULL, 0, info2, args, CFM_MM_REG_PARAMS, &r) == CFM_MM_ERR_NOT_DESCRIPTOR
		&& invoked.calls == 0);
	CHECK("a procInfo that does not decode is refused, not called", cfm_call_universal(&u, fake_invoke, NULL, d, 8, args, CFM_MM_REG_PARAMS, &r)
		== CFM_MM_ERR_CONVENTION && invoked.calls == 0);
	cfm_upp_destroy(&u);
}

static void test_messages(void)
{
	CHECK("the 68K refusal says so", strstr(cfm_mm_message(CFM_MM_ERR_M68K), "68K") != NULL);
	CHECK("every status has a message", cfm_mm_message(CFM_MM_ERR_ISA)[0] && cfm_mm_message(CFM_MM_ERR_CONVENTION)[0]
		&& cfm_mm_message(CFM_MM_ERR_STACK_PARAMS)[0]
		&& cfm_mm_message(CFM_MM_ERR_NOT_DESCRIPTOR)[0] && cfm_mm_message(CFM_MM_ERR_MEMORY)[0]);
}

/* New<X>UPP of a Toolbox library: the reverse thunk of the procedure, which Mach-O code calls (GUESS A5) */
static void test_new_upp(void)
{
	struct cfm_host h = host();
	struct cfm_upp u;
	struct cfm_bridge_env env;
	const struct cfm_bridge_routine *carbon = cfm_bridge_find("CarbonLib", "NewEventHandlerUPP");
	const struct cfm_bridge_routine *iface = cfm_bridge_find("InterfaceLib", "NewModalFilterUPP");
	const struct cfm_bridge_routine *dispose = cfm_bridge_find("CarbonLib", "DisposeEventHandlerUPP");
	const struct cfm_bridge_routine *agl = cfm_bridge_find("OpenGLLibrary", "aglCreateContext");
	uint32_t args[CFM_BRIDGE_ARGS] = { 0x30008000u }, r = 0, first;

	CHECK("every New<X>UPP of CarbonLib and InterfaceLib is bridged, by one routine", carbon != NULL && carbon == iface);
	CHECK("so is every one of the Open Transport libraries, under the Carbon name too",
		cfm_bridge_find("Apple;Carbon;Networking", "NewOTNotifyUPP") == carbon && carbon != NULL
		&& cfm_bridge_find("OTClientLib", "NewOTNotifyUPP") == carbon);
	CHECK("and of QuickTime", cfm_bridge_find("Apple;Carbon;Multimedia", "NewMCActionFilterWithRefConUPP") == carbon
		&& cfm_bridge_find("QuickTimeLib", "NewMovieDrawingCompleteUPP") == carbon);
	CHECK("every Dispose<X>UPP of the same libraries is a no-op bridge", dispose != NULL
		&& cfm_bridge_find("InterfaceLib", "DisposeDMDisplayModeListIteratorUPP") == dispose
		&& cfm_bridge_find("Apple;Carbon;Networking", "DisposeOTNotifyUPP") == dispose
		&& cfm_bridge_find("QuickTimeLib", "DisposeMovieDrawingCompleteUPP") == dispose);
	CHECK("other names and other libraries are not", cfm_bridge_find("CarbonLib", "NewHandle") == NULL
		&& cfm_bridge_find("Apple;Carbon;Networking", "OTOpenEndpointInContext") == NULL
		&& cfm_bridge_find("Apple;Carbon;Multimedia", "EnterMovies") == NULL
		&& cfm_bridge_find("CarbonLib", "DisposeHandle") == NULL && cfm_bridge_find("StdCLib", "NewEventHandlerUPP") == NULL
		&& cfm_bridge_find("StdCLib", "DisposeEventHandlerUPP") == NULL
		&& cfm_bridge_find("NoSuchLib", "NewEventHandlerUPP") == NULL);
	CHECK("AGL context creation is bridged for the CFM dispatch ABI", agl != NULL
		&& cfm_bridge_find("OpenGLLibrary", "aglChoosePixelFormat") == NULL
		&& cfm_bridge_find("CarbonLib", "aglCreateContext") == NULL);
	if (carbon == NULL)
		return;
	pages = 0;
	cfm_upp_init(&u, &h);
	memset(&env, 0, sizeof env);
	if (dispose != NULL)
		CHECK("disposing a UPP succeeds without changing it", dispose->fn(&env, args, &r) == NULL && r == 0);
	CHECK("without a thunk pool the call refuses", carbon->fn(&env, args, &r) != NULL);
	env.upp = &u;
	CHECK("the UPP is a thunk", carbon->fn(&env, args, &r) == NULL && cfm_upp_is_thunk(&u, r));
	first = r;
	CHECK("the same procedure gives the same thunk", carbon->fn(&env, args, &r) == NULL && r == first);
	args[0] = first;
	CHECK("a thunk is returned as it is", carbon->fn(&env, args, &r) == NULL && r == first);
	args[0] = 0;
	r = 0xDEADBEEFu;
	CHECK("NULL gives NULL", carbon->fn(&env, args, &r) == NULL && r == 0);
	cfm_upp_destroy(&u);
}

/* The three routines of InterfaceLib as the guest calls them: r3 to r10 in, r3 out, a message when the routine refuses */
static void test_bridge(void)
{
	struct cfm_host h = host();
	struct cfm_upp u;
	struct cfm_bridge_env env;
	const struct cfm_bridge_routine *nrd = cfm_bridge_find("InterfaceLib", "NewRoutineDescriptor");
	const struct cfm_bridge_routine *drd = cfm_bridge_find("InterfaceLib", "DisposeRoutineDescriptor");
	const struct cfm_bridge_routine *cup = cfm_bridge_find("InterfaceLib", "CallUniversalProc");
	const uint32_t info = C_STACK | RESULT_4 | PARAM(1, 3) | PARAM(2, 3);
	uint32_t args[CFM_BRIDGE_ARGS] = { 0x30008000u, info, CFM_ISA_POWERPC }, r = 0xDEADBEEFu, d;
	const char *msg;

	CHECK("the three routines are InterfaceLib's", nrd != NULL && drd != NULL && cup != NULL);
	CHECK("CarbonLib has none: Carbon does not support Mixed Mode", cfm_bridge_find("CarbonLib", "NewRoutineDescriptor")
		== NULL && cfm_bridge_find("CarbonLib", "CallUniversalProc") == NULL);
	if (nrd == NULL || drd == NULL || cup == NULL)
		return;
	pages = 0;
	cfm_upp_init(&u, &h);
	memset(&env, 0, sizeof env);
	env.upp = &u;
	env.call = fake_invoke;
	CHECK("NewRoutineDescriptor returns the descriptor in r3", nrd->fn(&env, args, &r) == NULL && cfm_upp_is_thunk(&u, r));
	d = r;
	args[2] = 0x0101;
	CHECK("the ISA is a byte: junk above it is ignored", nrd->fn(&env, args, &r) == NULL && r == d);
	args[2] = CFM_ISA_M68K;
	msg = nrd->fn(&env, args, &r);
	CHECK("a 68K descriptor is refused with the routine's name and the reason", msg != NULL && strstr(msg, "NewRoutineDescriptor")
		&& strstr(msg, "68K"));
	args[2] = CFM_ISA_POWERPC;
	args[0] = 0;
	r = 0xDEADBEEFu;
	CHECK("a NULL procedure gives NULL", nrd->fn(&env, args, &r) == NULL && r == 0);
	args[0] = d;
	r = 0x1234;
	CHECK("DisposeRoutineDescriptor does nothing and the descriptor stays good", drd->fn(&env, args, &r) == NULL
		&& r == 0x1234 && cfm_upp_is_thunk(&u, d));
	args[0] = d; args[1] = info; args[2] = 30; args[3] = 12;
	args[4] = args[5] = args[6] = args[7] = 0;
	memset(&invoked, 0, sizeof invoked);
	invoked.r3 = 1018;
	CHECK("CallUniversalProc calls the descriptor with r5 and r6 as its first two parameters", cup->fn(&env, args, &r) == NULL
		&& invoked.calls == 1 && invoked.code == d && invoked.args[0] == 30 && invoked.args[1] == 12 && r == 1018);
	args[0] = 0x30008000u;
	msg = cup->fn(&env, args, &r);
	CHECK("a pointer that is no descriptor is refused by name", msg != NULL && strstr(msg, "CallUniversalProc")
		&& strstr(msg, "not a routine descriptor"));
	memset(&env, 0, sizeof env);
	args[0] = 0x30008000u; args[1] = info; args[2] = CFM_ISA_POWERPC;
	CHECK("an environment without a pool or a caller refuses by name instead of crashing", (msg = nrd->fn(&env, args, &r)) != NULL
		&& strstr(msg, "NewRoutineDescriptor") && (msg = cup->fn(&env, args, &r)) != NULL && strstr(msg, "CallUniversalProc"));
	cfm_upp_destroy(&u);
}

int main(void)
{
	test_decode();
	test_new();
	test_call();
	test_messages();
	test_new_upp();
	test_bridge();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
