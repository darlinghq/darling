/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Gestalt environment (plan task T9): the answers per process kind and CPU model, what is absent, and
   SysEnvirons. The expected values are typed in from Inside Macintosh: Operating System Utilities, Gestalt Manager, not
   taken from the code under test. */
#include "classic_be.h"
#include "classic_gestalt.h"
#include "classic_test.h"

#define FOURCC(s) CLASSIC_FOURCC((s)[0], (s)[1], (s)[2], (s)[3])
#define UNDEF_SELECTOR (-5551)

static int16_t ask(const char *sel, int32_t *v)
{
	*v = 0x5A5A5A5A;
	return ClassicGestalt((int32_t)FOURCC(sel), v);
}

static int is(const char *sel, int32_t want)
{
	int32_t v;

	return ask(sel, &v) == 0 && v == want;
}

static int undefined(const char *sel)
{
	int32_t v;

	return ask(sel, &v) == UNDEF_SELECTOR && v == 0;
}

static int configure(enum classic_kind kind, enum classic_model model)
{
	return classic_gestalt_init(kind, model) == CLASSIC_OK;
}

static void check_default(void)
{
	CHECK("init 68k code, 68030", configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68030));
	CHECK("'sysv' is System 7.6.1", is("sysv", 0x0761));
	CHECK("'mach' is the Macintosh IIci", is("mach", 11));
	CHECK("'cput' is gestaltCPU68030", is("cput", 3));
	CHECK("'proc' is gestalt68030", is("proc", 4));
	CHECK("'fpu ' is gestalt68882", is("fpu ", 2));
	CHECK("'mmu ' is gestalt68030MMU", is("mmu ", 3));
	CHECK("'addr' is 32-bit addressing, system zone and capable", is("addr", 7));
	CHECK("'qd  ' is 32-Bit QuickDraw 1.3", is("qd  ", 0x0230));
	CHECK("'qtim' is QuickTime 7.7.3, as for a Mach-O program", is("qtim", 0x07738000));
	CHECK("'qdrw' has color, deep GWorlds and direct pixmaps", is("qdrw", 7));
	CHECK("'romv' is the ROM version of the Macintosh IIci", is("romv", 0x067C));
	CHECK("'sysa' is gestalt68k", is("sysa", 1));
	CHECK("'rsrc' has no partial resources", is("rsrc", 0));
	CHECK("'kbd ' is gestaltExtADBKbd", is("kbd ", 4));
	CHECK("Appearance is absent", undefined("appr") && undefined("apvr"));
	CHECK("Navigation is absent", undefined("nav "));
	CHECK("the Code Fragment Manager is present for 68k code too, since _CodeFragmentDispatch is served (C7)", is("cfrg", 1));
	CHECK("the enhanced Standard File calls are present (gestaltStandardFile58)", is("stdf", 1));
	CHECK("'vers' is the Gestalt Manager version, 1", is("vers", 1));
}

static void check_absent(void)
{
	static const char *const absent[] = {
		"sys1", "sys2", "sys3",  /* macOS version selectors */
		"vm  ", "fold", "alis", "hdwr", "evnt", "os  ", "fs  ", "tmgr",  /* managers whose traps are not served */
		"bclk", "ram ", "lram", "dply", "otan", "zzzz",  /* what Darling answers for macOS, and what nobody answers */
	};
	size_t i;

	configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68030);
	for (i = 0; i < sizeof absent / sizeof absent[0]; i++) {
		if (!undefined(absent[i]))
			printf("selector %s\n", absent[i]);
		CHECK("a selector the System does not serve is gestaltUndefSelectorErr with response 0", undefined(absent[i]));
	}
}

static void check_models(void)
{
	static const struct { enum classic_model m; int cput, proc, fpu, mmu, addr; } want[] = {
		{ CLASSIC_MODEL_68000, 0, 1, 0, 0, 0 },
		{ CLASSIC_MODEL_68010, 1, 2, 0, 0, 0 },
		{ CLASSIC_MODEL_68020, 2, 3, 1, 0, 7 },
		{ CLASSIC_MODEL_68030, 3, 4, 2, 3, 7 },
		{ CLASSIC_MODEL_68040, 4, 5, 3, 4, 7 },
	};
	size_t i;

	for (i = 0; i < sizeof want / sizeof want[0]; i++) {
		int ok = configure(CLASSIC_KIND_CODE, want[i].m) && is("cput", want[i].cput) && is("proc", want[i].proc)
			&& is("fpu ", want[i].fpu) && is("mmu ", want[i].mmu) && is("addr", want[i].addr);

		if (!ok)
			printf("model %d\n", (int)want[i].m);
		CHECK("a model's cput, proc, fpu, mmu and addr", ok);
	}
	CHECK("DARLING_M68K_MODEL=68000: no FPU", configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68000) && is("fpu ", 0));
	CHECK("68000: a System 7.6.1 all the same", is("sysv", 0x0761));
	CHECK("an unknown model is refused", classic_gestalt_init(CLASSIC_KIND_CODE, (enum classic_model)68025) == CLASSIC_ERR_ARG);
	CHECK("a PowerPC kind is refused", classic_gestalt_init(CLASSIC_KIND_PPC, CLASSIC_MODEL_68030) == CLASSIC_ERR_ARG);
}

static void check_cfm68k(void)
{
	CHECK("init CFM-68K, 68030", configure(CLASSIC_KIND_CFM68K, CLASSIC_MODEL_68030));
	CHECK("the Code Fragment Manager is present", is("cfrg", 1));
	CHECK("Navigation is still absent", undefined("nav "));
	CHECK("the CPU is the same", is("cput", 3) && is("fpu ", 2));
	CHECK("'sysv' is Mac OS 8.1, which includes Appearance", is("sysv", 0x0810));
	CHECK("'appr' is 1: present, with the compatibility-mode bit 1 clear", is("appr", 1));
	CHECK("'snd ' says sound output and the Sound Input Manager, no input device", is("snd ", 0x1C8B));
	CHECK("'apvr' is 0x0101 (Appearance 1.0.1)", is("apvr", 0x0101));
}

static void check_null_response(void)
{
	configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68030);
	CHECK("a NULL response is paramErr", ClassicGestalt((int32_t)FOURCC("sysv"), NULL) == -50);
}

static void check_uninitialised(void)
{
	/* the environment is set once at launch (this runs first): a process that never set it gets errors, not Darling's macOS answers */
	int32_t v = 7;
	uint8_t rec[16] = { 0 };

	CHECK("Gestalt before the environment is set is gestaltUnknownErr, response 0", ClassicGestalt((int32_t)FOURCC("sysv"), &v) == -5550
		&& v == 0);
	CHECK("SysEnvirons before the environment is set is envNotPresent", ClassicSysEnvirons(2, rec) == -5500 && rec[1] == 0);
}

static const uint8_t *world(int16_t version, int16_t *result, uint8_t *buf)
{
	memset(buf, 0xEE, 16);
	*result = ClassicSysEnvirons(version, buf);
	return buf;
}

static void check_sysenvirons(void)
{
	uint8_t b[16];
	int16_t r;
	const uint8_t *w;

	configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68030);
	w = world(2, &r, b);
	CHECK("SysEnvirons 2 succeeds", r == 0);
	CHECK("environsVersion is the version requested", classic_get16(w) == 2);
	CHECK("machineType is envMacIIci, the machine 'mach' names for the 68030", classic_get16(w + 2) == 9);
	CHECK("systemVersion is $0761", classic_get16(w + 4) == 0x0761);
	CHECK("processor is env68030", classic_get16(w + 6) == 4);
	CHECK("hasFPU", w[8] == 1);
	CHECK("hasColorQD", w[9] == 1);
	CHECK("keyBoardType is envAExtendKbd, as 'kbd ' says", classic_get16(w + 10) == 4);
	CHECK("atDrvrVersNum is 0: AppleTalk is not loaded", classic_get16(w + 12) == 0);
	CHECK("sysVRefNum is the default volume", classic_get16(w + 14) == 0);
	w = world(1, &r, b);
	CHECK("version 1 gets the same fields", r == 0 && classic_get16(w) == 1 && classic_get16(w + 4) == 0x0761);

	w = world(3, &r, b);
	CHECK("a version above 2: envVersTooBig with the version 2 record", r == -5502 && classic_get16(w) == 2
		&& classic_get16(w + 4) == 0x0761 && classic_get16(w + 6) == 4 && w[8] == 1 && w[9] == 1);
	w = world(0, &r, b);
	CHECK("version 0: envBadVers, the record untouched", r == -5501 && b[0] == 0xEE && b[15] == 0xEE);
	w = world(-1, &r, b);
	CHECK("a negative version: envBadVers", r == -5501);

	configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68000);
	w = world(2, &r, b);
	CHECK("a 68000 is a Macintosh Plus: envMacPlus", r == 0 && classic_get16(w + 2) == 2);
	configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68020);
	w = world(2, &r, b);
	CHECK("a 68020 is a Macintosh II: envMacII", r == 0 && classic_get16(w + 2) == 4);
	configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68040);
	w = world(2, &r, b);
	CHECK("a 68040 is a Quadra 700, after the IIfx: envMachUnknown", r == 0 && classic_get16(w + 2) == 0);
	configure(CLASSIC_KIND_CFM68K, CLASSIC_MODEL_68030);
	w = world(2, &r, b);
	CHECK("a CFM-68K process is on a PowerPC machine: envMachUnknown", r == 0 && classic_get16(w + 2) == 0);
	CHECK("a NULL record is paramErr", ClassicSysEnvirons(2, NULL) == -50);

	configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68000);
	w = world(2, &r, b);
	CHECK("68000: processor env68000, no FPU", classic_get16(w + 6) == 1 && w[8] == 0);
	configure(CLASSIC_KIND_CFM68K, CLASSIC_MODEL_68030);
	w = world(2, &r, b);
	CHECK("CFM-68K: systemVersion follows 'sysv'", classic_get16(w + 4) == 0x0810);
}

/* NewGestalt's registry (task C5): the engine is a mock that records the call and fills the response block as the 68k routine would, in guest byte order */
static struct {
	unsigned calls;
	uint32_t proc, proc_info, args[2];
	unsigned nbufs, buf_arg, buf_size, buf_read_only;
	int32_t answer;   /* what the routine stores through its response pointer */
	int16_t err;      /* its OSErr */
	int fail;         /* the engine cannot run the routine */
} mock;

static const char *mock_call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result)
{
	(void)ctx;
	mock.calls++;
	if (mock.fail)
		return "the engine could not run it";
	mock.proc = proc;
	mock.proc_info = proc_info;
	mock.args[0] = args[0];
	mock.args[1] = args[1];
	mock.nbufs = nbufs;
	if (nbufs == 1) {
		mock.buf_arg = bufs[0].arg;
		mock.buf_size = bufs[0].size;
		mock.buf_read_only = bufs[0].read_only;
		classic_put32(bufs[0].host, (uint32_t)mock.answer);
	}
	*result = (uint32_t)(int32_t)mock.err;
	return NULL;
}

static struct {
	unsigned calls;
	uint32_t proc, d0;
	uint32_t answer_a0;
	int16_t err;
	int fail;
} regmock;

static const char *mock_call68k_regs(void *ctx, uint32_t proc, uint32_t d0, uint32_t *d0_out, uint32_t *a0_out)
{
	(void)ctx;
	regmock.calls++;
	if (regmock.fail)
		return "the engine could not run it";
	regmock.proc = proc;
	regmock.d0 = d0;
	*d0_out = (uint32_t)(int32_t)regmock.err;
	*a0_out = regmock.answer_a0;
	return NULL;
}

/* NewGestalt and ReplaceGestalt of the traps (register-based selector functions: D0 in; A0 and D0 out) */
static void check_register_functions(void)
{
	struct classic_glue_env genv = { 0 };
	int32_t v;
	uint32_t old = 77;

	genv.call68k_regs = mock_call68k_regs;
	CHECK("init 68k code, 68030, for the register functions", configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68030));
	regmock.answer_a0 = 0xABCDEF;
	CHECK("NewGestalt of a trap registers a selector the table does not answer", classic_gestalt_new_reg(&genv, FOURCC("rega"), 0x00500000u) == 0);
	CHECK("a selector function with no engine to run it is refused", classic_gestalt_new_reg(&(struct classic_glue_env){ 0 }, FOURCC("regx"), 0x500000u) == -50);
	CHECK("a NIL function is refused", classic_gestalt_new_reg(&genv, FOURCC("regy"), 0) == -50);
	CHECK("Gestalt runs it with the selector in D0 and takes the response from A0",
		ask("rega", &v) == 0 && v == 0xABCDEF && regmock.calls == 1 && regmock.proc == 0x00500000u && regmock.d0 == FOURCC("rega"));
	regmock.err = -5550;
	CHECK("its error is the answer with the response 0", ask("rega", &v) == -5550 && v == 0);
	regmock.err = 0;
	regmock.fail = 1;
	CHECK("an engine that cannot run it is gestaltUnknownErr", ask("rega", &v) == -5550 && v == 0);
	regmock.fail = 0;
	CHECK("a duplicate is refused", classic_gestalt_new_reg(&genv, FOURCC("rega"), 0x600000u) == -5552
		&& classic_gestalt_new_reg(&genv, FOURCC("sysv"), 0x600000u) == -5552);

	CHECK("ReplaceGestalt gives the old function and takes the new one",
		classic_gestalt_replace(&genv, FOURCC("rega"), 0x00700000u, &old) == 0 && old == 0x00500000u);
	(void)ask("rega", &v);
	CHECK("and the new one runs", regmock.proc == 0x00700000u);
	CHECK("a selector nobody answers is gestaltUndefSelectorErr", classic_gestalt_replace(&genv, FOURCC("regz"), 0x700000u, &old) == -5551 && old == 0);
	regmock.answer_a0 = 0x999;
	CHECK("a selector of the table can be replaced; it has no old address",
		classic_gestalt_replace(&genv, FOURCC("sysv"), 0x00800000u, &old) == 0 && old == 0 && ask("sysv", &v) == 0 && v == 0x999);
	CHECK("a replacement with no engine to run it is refused", classic_gestalt_replace(&(struct classic_glue_env){ 0 }, FOURCC("rega"), 0x1000u, &old) == -50);
}

static void check_registry(void)
{
	struct classic_glue_env genv = { 0 };
	int32_t v;
	int16_t r;
	unsigned i, stored = 0;

	genv.call68k = mock_call68k;
	CHECK("init 68k code, 68030, for the registry", configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68030));
	mock.answer = 0x12345678;
	mock.err = 0;
	CHECK("NewGestalt registers a selector the table does not answer", classic_gestalt_new(&genv, FOURCC("test"), 0x00500000u, 0x3E0) == 0);
	CHECK("a registered selector is not asked before it is called", mock.calls == 0);
	r = ask("test", &v);
	CHECK("Gestalt runs the selector function: the response it stored comes back with its noErr", r == 0 && v == 0x12345678 && mock.calls == 1);
	CHECK("with the routine, its procedure information and the selector", mock.proc == 0x00500000u && mock.proc_info == 0x3E0
		&& mock.args[0] == FOURCC("test"));
	CHECK("and the response by address, a 4-byte block written back", mock.nbufs == 1 && mock.buf_arg == 1 && mock.buf_size == 4 && !mock.buf_read_only);
	CHECK("another selector is still undefined and does not call it", undefined("tesu") && mock.calls == 1);

	mock.err = -5553;
	mock.answer = 0x7777;
	r = ask("test", &v);
	CHECK("the selector function's error is the answer, with the response 0", r == -5553 && v == 0 && mock.calls == 2);

	mock.fail = 1;
	mock.answer = 0x7777;
	r = ask("test", &v);
	CHECK("an engine that cannot run the function is gestaltUnknownErr with the response 0, not noErr", r == -5550 && v == 0 && mock.calls == 3);
	mock.fail = 0;
	CHECK("an env without an engine is refused: paramErr", classic_gestalt_new(&(struct classic_glue_env){ 0 }, FOURCC("tesx"), 0x00500000u, 0x3E0) == -50
		&& undefined("tesx"));

	CHECK("a selector of the table is a duplicate (gestaltDupSelectorErr)", classic_gestalt_new(&genv, FOURCC("sysv"), 0x00500000u, 0x3E0) == -5552);
	CHECK("a selector registered before is a duplicate", classic_gestalt_new(&genv, FOURCC("test"), 0x00600000u, 0x3E0) == -5552);
	CHECK("a duplicate leaves the first function in place", (mock.err = 0, ask("test", &v)) == 0 && mock.proc == 0x00500000u);
	CHECK("a NIL routine is paramErr", classic_gestalt_new(&genv, FOURCC("tesv"), 0, 0x3E0) == -50 && undefined("tesv"));
	CHECK("a table selector still answers from the table", is("sysv", 0x0761));

	CHECK("a second selector registers and answers on its own function", classic_gestalt_new(&genv, FOURCC("tesw"), 0x00600000u, 0x3E0) == 0
		&& (mock.answer = 9, ask("tesw", &v)) == 0 && v == 9 && mock.proc == 0x00600000u);
	CHECK("and the first still answers on its own", (mock.answer = 8, ask("test", &v)) == 0 && v == 8 && mock.proc == 0x00500000u);

	CHECK("the registry is cleared by classic_gestalt_init: nothing of the earlier launch answers", configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68030)
		&& (mock.calls = 0, undefined("test")) && undefined("tesw") && mock.calls == 0);
	CHECK("and the selector registers again", classic_gestalt_new(&genv, FOURCC("test"), 0x00500000u, 0x3E0) == 0);
	classic_gestalt_reset();
	CHECK("classic_gestalt_reset clears it too", undefined("test") && mock.calls == 0);

	for (i = 0; i < 16; i++)
		stored += classic_gestalt_new(&genv, 0x61000000u + i, 0x00500000u, 0x3E0) == 0;
	CHECK("the registry holds 16 selectors", stored == 16);
	CHECK("and the 17th is memFullErr", classic_gestalt_new(&genv, 0x61000010u, 0x00500000u, 0x3E0) == -108);
	classic_gestalt_reset();
}

int main(void)
{
	check_uninitialised();
	check_default();
	check_absent();
	check_models();
	check_cfm68k();
	check_null_response();
	check_sysenvirons();
	check_registry();
	check_register_functions();
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
