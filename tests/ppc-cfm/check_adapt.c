/* SPDX-License-Identifier: GPL-3.0-only */
/* The adapters of LaunchCFMApp (cfm_adapt.c, cfm_adapters.inc, cfm_callbacks.inc) on a fake host: the rows, the
   parameters that are still refused, and what an adapter does to a call: the transition vector in one parameter becomes its
   reverse thunk, nothing else changes, and the Mach-O function is the one the host finds in the images of the CFM library.
   Plain C11 on the host. */
#include "cfm_adapt.h"
#include "cfm_resolve.h"
#include "cfm_test.h"
#include "cfm_upp.h"

static const struct cfm_adapter *row(const char *library, const char *name)
{
	const struct cfm_adapter *a = cfm_adapter_find(library, name);

	CHECK(name, a != NULL);
	return a;
}

static void test_rows(void)
{
	const struct cfm_adapter *qsort_ = cfm_adapter_find("StdCLib", "qsort"), *signal_ = cfm_adapter_find("StdCLib", "signal");
	struct { const char *library, *name; unsigned param; } want[] = {
		{ "StdCLib", "qsort", 3 }, { "StdCLib", "bsearch", 4 }, { "StdCLib", "atexit", 0 }, { "StdCLib", "signal", 1 },
		{ "CarbonLib", "MPCreateTask", 0 }, { "ThreadsLib", "NewThread", 1 }, { "CarbonLib", "NewThread", 1 },
		{ "ThreadsLib", "SetThreadScheduler", 0 }, { "ThreadsLib", "SetThreadSwitcher", 1 }, { "ThreadsLib", "SetThreadTerminator", 1 },
		{ "CarbonLib", "SetThreadScheduler", 0 }, { "CarbonLib", "SetThreadSwitcher", 1 }, { "CarbonLib", "SetThreadTerminator", 1 },
		{ "CarbonLib", "LMSetLvl2DT", 0 }, { "CarbonLib", "MPRemoteCallCFM", 0 },
		{ "MPLibrary", "MPCreateTask", 0 }, { "MPLibrary", "MPRemoteCall", 0 }, { "MPLibrary", "MPRemoteCallCFM", 0 }, { "NSLPPCLib", "NSLNewThread", 1 },
	};
	unsigned i;

	for (i = 0; i < sizeof want / sizeof want[0]; i++) {
		const struct cfm_adapter *a = row(want[i].library, want[i].name);

		CHECK("the row names the parameter of the procedure pointer", a != NULL && a->param == want[i].param
			&& strcmp(a->routine.library, want[i].library) == 0 && strcmp(a->routine.name, want[i].name) == 0
			&& a->routine.fn != NULL);
	}
	CHECK("only signal keeps the values of SIG_IGN and SIG_ERR", qsort_ != NULL && signal_ != NULL
		&& qsort_->flags == CFM_ADAPT_PLAIN && signal_->flags == CFM_ADAPT_SIGNAL_VALUES);
	CHECK("a row is for one CFM library", cfm_adapter_find("CarbonLib", "qsort") == NULL
		&& cfm_adapter_find("InterfaceLib", "MPCreateTask") == NULL && cfm_adapter_find("StdCLib", "MPCreateTask") == NULL
		&& cfm_adapter_find("InterfaceLib", "NewThread") == NULL);
	CHECK("a function with rows for two libraries has two adapters", cfm_adapter_find("CarbonLib", "NewThread") != NULL
		&& cfm_adapter_find("CarbonLib", "NewThread") != cfm_adapter_find("ThreadsLib", "NewThread"));
	CHECK("and matches the whole name", cfm_adapter_find("StdCLib", "Qsort") == NULL && cfm_adapter_find("StdCLib", "qsor") == NULL
		&& cfm_adapter_find("StdCLib", "qsort_r") == NULL && cfm_adapter_find("StdCLib", "") == NULL);
}

/* every row of cfm_adapters.inc is for a parameter that cfm_callbacks.inc lists: an adapter for a parameter that is no
   procedure pointer would convert a number, and a typo in a row would do it quietly */
static void test_rows_are_flagged(void)
{
	static const char *const names[] = { "qsort", "bsearch", "atexit", "signal", "MPCreateTask", "NewThread", "NewThread",
		"LMSetLvl2DT", "MPRemoteCallCFM" };
	unsigned i, param;

	for (i = 0; i < sizeof names / sizeof names[0]; i++) {
		const struct cfm_adapter *a = cfm_adapter_find(i < 4 ? "StdCLib" : i == 5 ? "ThreadsLib" : "CarbonLib", names[i]);

		CHECK(names[i], a != NULL && !cfm_unadapted_callback(a->routine.library, names[i], &param)
			&& cfm_unadapted_callback("NoSuchLib", names[i], &param) && param == a->param);
	}
}

static void test_unadapted(void)
{
	unsigned param = 99;

	CHECK("a parameter of a library that has no row is refused, with its index", cfm_unadapted_callback("CarbonLib", "qsort", &param)
		&& param == 3);
	CHECK("so is NewThread from the libraries that have no row for it", cfm_unadapted_callback("InterfaceLib", "NewThread",
		&param) && param == 1);
	CHECK("a function that is not adapted at all is refused", cfm_unadapted_callback("ThreadsLib", "SetDebuggerNotificationProcs",
		&param) && param == 0);
	CHECK("SetThreadSwitcher has the procedure pointer in its second parameter", cfm_unadapted_callback("InterfaceLib",
		"SetThreadSwitcher", &param) && param == 1);
	CHECK("the Thread Manager's setters are adapted for ThreadsLib", !cfm_unadapted_callback("ThreadsLib", "SetThreadScheduler", &param)
		&& !cfm_unadapted_callback("ThreadsLib", "SetThreadSwitcher", &param)
		&& !cfm_unadapted_callback("ThreadsLib", "SetThreadTerminator", &param)
		&& !cfm_unadapted_callback("CarbonLib", "SetThreadTerminator", &param));
	CHECK("a pthread_create is refused too, the comparator being its third", cfm_unadapted_callback("StdCLib", "pthread_create",
		&param) && param == 2);
	CHECK("a function with no procedure pointer is not", !cfm_unadapted_callback("StdCLib", "write", &param)
		&& !cfm_unadapted_callback("StdCLib", "", &param) && !cfm_unadapted_callback("StdCLib", "qso", &param));
	CHECK("the search finds the ends of the table and the middle", cfm_unadapted_callback("X", "AUEventListenerCreate", &param)
		&& param == 0 && cfm_unadapted_callback("X", "MPCreateTask", &param) && cfm_unadapted_callback("X", "atexit", &param)
		&& cfm_unadapted_callback("X", "signal", &param) && param == 1);
}

#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#define CARBONCORE "/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/Versions/A/CarbonCore"
enum { GUEST = 0x30000000u, GUEST_LEN = 0x4000, VECTOR = GUEST + 0x100, POOL = 0x38000000u };

static uint8_t guest[GUEST_LEN] __attribute__((aligned(CFM_PAGE_SIZE)));
static uint8_t pool_page[CFM_PAGE_SIZE] __attribute__((aligned(CFM_PAGE_SIZE)));
static unsigned pool_maps, flushes;

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	(void)ctx;
	if (length != CFM_PAGE_SIZE || pool_maps == 1)
		return 0;
	pool_maps++;
	*host = pool_page;
	*address = POOL;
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
	flushes++;
}

/* The Mach-O functions of the images, with their addresses; "find the functions" is the only thing a lookup does */
static const struct { const char *path, *name; uint32_t address; } functions[] = {
	{ LIBSYSTEM, "qsort", 0x50000010u }, { LIBSYSTEM, "bsearch", 0x50000020u }, { LIBSYSTEM, "atexit", 0x50000030u },
	{ LIBSYSTEM, "signal", 0x50000040u }, { CARBONCORE, "MPCreateTask", 0x50000050u }, { CARBONCORE, "NewThread", 0x50000060u },
	{ CARBONCORE, "LMSetLvl2DT", 0x50000070u }, { CARBONCORE, "MPRemoteCallCFM", 0x50000080u },
};
static int hide_functions;  /* the images have none of them */

static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	size_t i;

	(void)ctx;
	for (i = 0; !hide_functions && i < sizeof functions / sizeof functions[0]; i++)
		if (strcmp(path, functions[i].path) == 0 && strcmp(name, functions[i].name) == 0) {
			*address = functions[i].address;
			return 1;
		}
	return 0;
}

static uint8_t *fake_guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	return address >= GUEST && length <= GUEST_LEN && address - GUEST <= GUEST_LEN - length ? guest + (address - GUEST) : NULL;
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

struct rig {
	struct cfm_host host;
	struct cfm_upp upp;
	struct cfm_bridge_env env;
};

static void rig_init(struct rig *g)
{
	memset(g, 0, sizeof *g);
	memset(pool_page, 0, sizeof pool_page);
	memset(&invoked, 0, sizeof invoked);
	pool_maps = flushes = 0;
	hide_functions = 0;
	g->host.map = fake_map;
	g->host.protect = fake_protect;
	g->host.lookup = fake_lookup;
	g->host.flush = fake_flush;
	cfm_upp_init(&g->upp, &g->host);
	g->env.host = &g->host;
	g->env.guest = fake_guest;
	g->env.upp = &g->upp;
	g->env.call = fake_invoke;
}

static void test_qsort(void)
{
	const struct cfm_adapter *a = row("StdCLib", "qsort");
	struct rig g;
	uint32_t args[CFM_BRIDGE_ARGS] = { GUEST + 0x200, 4, 4, VECTOR, 0xA4, 0xA5, 0xA6, 0xA7 }, r = 0xDEADBEEFu, thunk, words[CFM_THUNK_WORDS];
	unsigned i;

	rig_init(&g);
	invoked.r3 = 0x1234ABCDu;
	CHECK("the adapter calls the function and gives its r3 back", a->routine.fn(&g.env, args, &r) == NULL && invoked.calls == 1
		&& invoked.code == 0x50000010u && r == 0x1234ABCDu);
	thunk = invoked.args[3];
	CHECK("the comparator became a thunk of the pool, not the vector", thunk != VECTOR && cfm_upp_is_thunk(&g.upp, thunk));
	cfm_thunk_words(VECTOR, words);
	for (i = 0; i < CFM_THUNK_WORDS; i++)
		CHECK("whose words load that vector", be32(pool_page + (thunk - POOL) + 4 * i) == words[i]);
	CHECK("and every other register is as it came", invoked.args[0] == args[0] && invoked.args[1] == 4 && invoked.args[2] == 4
		&& invoked.args[4] == 0xA4 && invoked.args[5] == 0xA5 && invoked.args[6] == 0xA6 && invoked.args[7] == 0xA7);
	CHECK("the caller's array was not written", args[3] == VECTOR);

	invoked.calls = 0;
	CHECK("the same comparator again gets the same thunk, and only one is made", a->routine.fn(&g.env, args, &r) == NULL
		&& invoked.args[3] == thunk && flushes == 1);
	args[3] = 0;
	CHECK("NULL stays NULL", a->routine.fn(&g.env, args, &r) == NULL && invoked.args[3] == 0 && invoked.calls == 2);
	args[3] = thunk;
	CHECK("a UPP of the pool goes through as it is", a->routine.fn(&g.env, args, &r) == NULL && invoked.args[3] == thunk
		&& flushes == 1);
}

static void test_refusals(void)
{
	const struct cfm_adapter *a = row("StdCLib", "qsort");
	struct rig g;
	uint32_t args[CFM_BRIDGE_ARGS] = { GUEST + 0x200, 4, 4, VECTOR }, r = 7;
	const char *msg;

	rig_init(&g);
	args[3] = 0x10000;
	msg = a->routine.fn(&g.env, args, &r);
	CHECK("a comparator that is not in guest memory is refused with the function and the parameter", msg != NULL
		&& strstr(msg, "qsort") != NULL && strstr(msg, "parameter 3") != NULL && invoked.calls == 0 && r == 7);
	args[3] = GUEST + GUEST_LEN - 4;
	CHECK("a vector that runs past guest memory is refused", a->routine.fn(&g.env, args, &r) != NULL && invoked.calls == 0);
	args[3] = 1;
	CHECK("1 is not SIG_IGN for qsort", a->routine.fn(&g.env, args, &r) != NULL && invoked.calls == 0);
	args[3] = VECTOR;
	rig_init(&g); g.env.upp = NULL;
	CHECK("an environment without a thunk pool refuses", (msg = a->routine.fn(&g.env, args, &r)) != NULL && strstr(msg, "qsort")
		&& invoked.calls == 0);
	rig_init(&g); g.env.call = NULL;
	CHECK("so does one that cannot call code", a->routine.fn(&g.env, args, &r) != NULL && invoked.calls == 0);
	rig_init(&g); g.env.host = NULL;
	CHECK("or has no host", a->routine.fn(&g.env, args, &r) != NULL && invoked.calls == 0);
	rig_init(&g); g.env.guest = NULL;
	CHECK("or no guest memory", a->routine.fn(&g.env, args, &r) != NULL && invoked.calls == 0);
	rig_init(&g);
	pool_maps = 1;
	CHECK("no memory for the thunk is a refusal", (msg = a->routine.fn(&g.env, args, &r)) != NULL && strstr(msg, "no memory")
		&& invoked.calls == 0);
	rig_init(&g);
	hide_functions = 1;
	CHECK("a function that the images do not have is a refusal", (msg = a->routine.fn(&g.env, args, &r)) != NULL
		&& strstr(msg, "qsort") && invoked.calls == 0 && flushes == 0);
}

static void test_static_descriptor(void)
{
	uint8_t d[24] = { 0xAA, 0xFE, 7, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0x12, 0x34, 0x56, 0x78 };

	CHECK("a static routine descriptor of PowerPC code gives the address of its transition vector", cfm_upp_static_descriptor_vector(d) == 0x12345678u);
	d[17] = 0;
	CHECK("a static routine descriptor of 68K code gives none", cfm_upp_static_descriptor_vector(d) == 0);
	d[17] = 1;
	d[0] = 0;
	CHECK("a transition vector is not a routine descriptor", cfm_upp_static_descriptor_vector(d) == 0);
}

static void test_tables(void)
{
	unsigned i;

	CHECK("cfm_callbacks.inc is strictly sorted, as the search needs", cfm_callbacks_in_order());
	CHECK("the adapters are numbered after the bridge routines, from 0", cfm_adapter_count() == 22 && cfm_adapter_at(0) != NULL
		&& cfm_adapter_at(cfm_adapter_count()) == NULL);
	for (i = 0; i < cfm_adapter_count(); i++)
		CHECK("a routine of an adapter finds its number again, and its parameter is a register an adapter sees",
			cfm_adapter_index(&cfm_adapter_at(i)->routine) == i && cfm_adapter_at(i)->param < CFM_BRIDGE_ARGS);
	const struct cfm_adapter *font = cfm_adapter_find("CarbonLib", "ATSFontApplyFunction");
	const struct cfm_adapter *family = cfm_adapter_find("CarbonLib", "ATSFontFamilyApplyFunction");
	CHECK("the font appliers convert the first argument", font && font->param == 0 && family && family->param == 0);
	const struct cfm_adapter *transfer = cfm_adapter_find("CarbonLib", "SetPortCustomXFerProc");
	CHECK("the transfer procedure is the second argument", transfer && transfer->param == 1);
	CHECK("the routine of another table is no adapter's", cfm_adapter_index(cfm_bridge_find("InterfaceLib", "InitGraf"))
		== cfm_adapter_count());
}

static void test_other_rows(void)
{
	struct rig g;
	uint32_t args[CFM_BRIDGE_ARGS] = { 0, 0, 0, 0, 0, 0, 0, 0 }, r = 0;
	const struct cfm_adapter *a;

	rig_init(&g);
	a = row("StdCLib", "bsearch");
	args[0] = 0x77; args[1] = GUEST + 0x300; args[2] = 9; args[3] = 4; args[4] = VECTOR;
	CHECK("bsearch converts its fifth parameter", a->routine.fn(&g.env, args, &r) == NULL && invoked.code == 0x50000020u
		&& cfm_upp_is_thunk(&g.upp, invoked.args[4]) && invoked.args[0] == 0x77 && invoked.args[3] == 4);
	a = row("StdCLib", "atexit");
	memset(args, 0, sizeof args); args[0] = VECTOR;
	CHECK("atexit converts its only parameter", a->routine.fn(&g.env, args, &r) == NULL && invoked.code == 0x50000030u
		&& cfm_upp_is_thunk(&g.upp, invoked.args[0]));
	a = row("CarbonLib", "MPCreateTask");
	memset(args, 0, sizeof args); args[0] = VECTOR; args[1] = 5; args[2] = 0x4000; args[6] = 1; args[7] = GUEST + 0x400;
	CHECK("MPCreateTask converts its first and passes all eight registers", a->routine.fn(&g.env, args, &r) == NULL
		&& invoked.code == 0x50000050u && cfm_upp_is_thunk(&g.upp, invoked.args[0]) && invoked.args[1] == 5
		&& invoked.args[2] == 0x4000 && invoked.args[6] == 1 && invoked.args[7] == GUEST + 0x400);
	a = row("ThreadsLib", "NewThread");
	memset(args, 0, sizeof args); args[0] = 1; args[1] = VECTOR; args[2] = 0x99;
	CHECK("NewThread converts its entry, from the images of ThreadsLib", a->routine.fn(&g.env, args, &r) == NULL
		&& invoked.code == 0x50000060u && invoked.args[0] == 1 && cfm_upp_is_thunk(&g.upp, invoked.args[1])
		&& invoked.args[2] == 0x99);
	a = row("CarbonLib", "NewThread");
	memset(args, 0, sizeof args); args[0] = 1; args[1] = VECTOR; args[2] = 0x99;
	CHECK("and from the images of CarbonLib, which has the Thread Manager too", a->routine.fn(&g.env, args, &r) == NULL
		&& invoked.code == 0x50000060u && invoked.args[0] == 1 && cfm_upp_is_thunk(&g.upp, invoked.args[1])
		&& invoked.args[2] == 0x99);
	a = row("CarbonLib", "LMSetLvl2DT");
	memset(args, 0, sizeof args); args[0] = VECTOR; args[1] = 2;
	CHECK("LMSetLvl2DT preserves the address for the getter", a != NULL && a->routine.fn(&g.env, args, &r) == NULL
		&& invoked.code == 0x50000070u && invoked.args[0] == VECTOR && invoked.args[1] == 2);
	a = row("CarbonLib", "MPRemoteCallCFM");
	CHECK("MPRemoteCallCFM passes a callable thunk", a != NULL && a->routine.fn(&g.env, args, &r) == NULL
		&& invoked.code == 0x50000080u && cfm_upp_is_thunk(&g.upp, invoked.args[0]) && invoked.args[1] == 2);
}

static void test_signal(void)
{
	const struct cfm_adapter *a = row("StdCLib", "signal");
	struct rig g;
	uint32_t args[CFM_BRIDGE_ARGS] = { 15, VECTOR }, r = 0;

	rig_init(&g);
	CHECK("signal converts the handler", a->routine.fn(&g.env, args, &r) == NULL && invoked.code == 0x50000040u
		&& invoked.args[0] == 15 && cfm_upp_is_thunk(&g.upp, invoked.args[1]));
	args[1] = 0;
	CHECK("SIG_DFL is 0 and stays", a->routine.fn(&g.env, args, &r) == NULL && invoked.args[1] == 0);
	args[1] = 1;
	CHECK("SIG_IGN is 1 and stays", a->routine.fn(&g.env, args, &r) == NULL && invoked.args[1] == 1);
	args[1] = 0xFFFFFFFFu;
	CHECK("SIG_ERR is -1 and stays", a->routine.fn(&g.env, args, &r) == NULL && invoked.args[1] == 0xFFFFFFFFu);
	args[1] = 2;
	CHECK("any other number is not a vector in guest memory", a->routine.fn(&g.env, args, &r) != NULL);
}

int main(void)
{
	test_rows();
	test_rows_are_flagged();
	test_unadapted();
	test_qsort();
	test_refusals();
	test_other_rows();
	test_signal();
	test_tables();
	test_static_descriptor();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
