/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Gestalt environment (plan task T9): the answers per process kind and CPU model, what is absent, and
   SysEnvirons. The expected values are typed in from Inside Macintosh: Operating System Utilities, Gestalt Manager, not
   taken from the code under test. Built twice: with CLASSIC_APPEARANCE_SERVED 0 (today) and 1 (what task A1 will switch
   on). */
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
	CHECK("'qdrw' has color, deep GWorlds and direct pixmaps", is("qdrw", 7));
	CHECK("'romv' is the ROM version", is("romv", 0x7C));
	CHECK("'sysa' is gestalt68k", is("sysa", 1));
	CHECK("'rsrc' has no partial resources", is("rsrc", 0));
	CHECK("'kbd ' is gestaltExtADBKbd", is("kbd ", 4));
	CHECK("Appearance is absent", undefined("appr") && undefined("apvr"));
	CHECK("Navigation is absent", undefined("nav "));
	CHECK("the Code Fragment Manager is present for 68k code too, since _CodeFragmentDispatch is served (C7)", is("cfrg", 1));
}

static void check_absent(void)
{
	static const char *const absent[] = {
		"sys1", "sys2", "sys3",  /* macOS version selectors */
		"vm  ", "fold", "alis", "stdf", "hdwr", "evnt", "os  ", "fs  ", "snd ", "tmgr",  /* managers whose traps are not served */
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
#if CLASSIC_APPEARANCE_SERVED
	CHECK("'sysv' is Mac OS 8.1 once Appearance is served", is("sysv", 0x0810));
	CHECK("Appearance is present once it is served", is("appr", 1) && is("apvr", 0x0101));
#else
	CHECK("'sysv' is System 7.6.1 until Appearance is served", is("sysv", 0x0761));
	CHECK("Appearance is absent until it is served", undefined("appr") && undefined("apvr"));
#endif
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
	CHECK("machineType is envMachUnknown", classic_get16(w + 2) == 0);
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
	CHECK("a NULL record is paramErr", ClassicSysEnvirons(2, NULL) == -50);

	configure(CLASSIC_KIND_CODE, CLASSIC_MODEL_68000);
	w = world(2, &r, b);
	CHECK("68000: processor env68000, no FPU", classic_get16(w + 6) == 1 && w[8] == 0);
	configure(CLASSIC_KIND_CFM68K, CLASSIC_MODEL_68030);
	w = world(2, &r, b);
	CHECK("CFM-68K: systemVersion follows 'sysv'", classic_get16(w + 4) == (CLASSIC_APPEARANCE_SERVED ? 0x0810 : 0x0761));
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
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
