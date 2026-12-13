/* SPDX-License-Identifier: GPL-3.0-only */
/* R1 runtime trap and unlisted low-memory trace tests on the real 68k engine with Classic metadata.
   Covers:
   - DARLING_M68K_TRACE unset / non-matching -> disabled, zero output.
   - DARLING_M68K_TRACE=traps (and comma-separated tokens) -> counts both 68k-patched and native/unimplemented A-line
     traps, puts not-yet-done/unimplemented traps first and highest counts first within each group, shows opcode,
     status, count, and known name.
   - Unlisted low-memory reads (< 0x10000) deduplicated with first PC and hit count; known Multiversal low-memory
     globals, dispatch tables, and Moira exception vector fetches are not logged as unlisted.
   - Default stderr fallback when DARLING_M68K_TRACE_OUT is unset. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "classic_engine_test.h"
#include "classic_internal.h"
#include "classic_trapaddr.h"

_Static_assert(CLASSIC_TRACE_UNKNOWN == M68K_TRACE_STATUS_UNKNOWN
	&& CLASSIC_TRACE_TODO == M68K_TRACE_STATUS_TODO
	&& CLASSIC_TRACE_ABSENT == M68K_TRACE_STATUS_ABSENT
	&& CLASSIC_TRACE_CLASSIC == M68K_TRACE_STATUS_CLASSIC
	&& CLASSIC_TRACE_DARLING == M68K_TRACE_STATUS_DARLING, "Classic trace statuses must match engine constants");
_Static_assert(CLASSIC_TRACE_SLOT == M68K_TRACE_TRAP_SLOT
	&& CLASSIC_TRACE_EXACT == M68K_TRACE_TRAP_EXACT, "Classic trace match flags must match engine constants");

struct sc {
	struct eng e;
};

#define APP(s) (REGS(s) + 0x1000u)
#define PATCH(s) (REGS(s) + 0x1200u)

static int setup(struct sc *s, enum classic_model model)
{
	static struct fx x;
	struct classic_host h = { &s->e.host, real_map, real_warn };
	struct classic_error err;

	memset(s, 0, sizeof *s);
	s->e.host.next = 0x00800000u;
	fx_init(&x);
	x.opt.model = model;
	x.opt.stack_size = 64 * KB;
	if (classic_build_image(&h, &x.opt, &s->e.img, &err) != CLASSIC_OK) {
		printf("FAIL: build for %d: %s\n", (int)model, err.message);
		failures++;
		return 0;
	}
	return eng_create(s, model);
}

static void teardown(struct sc *s)
{
	eng_release(s);
	memset(s, 0, sizeof *s);
}

static int serve(struct sc *s, uint32_t n)
{
	const struct classic_stub *st = &s->e.img.stubs[n];
	uint32_t sp = reg32(s, R_A(7));

	if (st->kind == CLASSIC_STUB_OS && (!strcmp(st->name, "GetTrapAddress") || !strcmp(st->name, "SetTrapAddress"))) {
		struct classic_trapaddr_regs r = { reg32(s, R_D(0)), reg32(s, R_D(1)), reg32(s, R_A(0)) };

		if (classic_trapaddr(&s->e.img, &r) != CLASSIC_TRAPADDR_OK)
			return 0;
		set32(s, R_D(0), r.d0);
		set32(s, R_A(0), r.a0);
		set32(s, R_PC, rd32(s, sp));
		set32(s, R_A(7), sp + 4);
		return 1;
	}
	if (st->kind == CLASSIC_STUB_OS && !strcmp(st->name, "NewHandle")) {
		set32(s, R_D(0), 0);
		set32(s, R_A(0), 0x00850000u);
		set32(s, R_PC, rd32(s, sp));
		set32(s, R_A(7), sp + 4);
		return 1;
	}
	return 0;
}

static void run_until_stop(struct sc *s)
{
	for (;;) {
		s->e.event = m68k_run(s->e.ctx, REGS(s), 100000);
		if (M68K_EVENT_KIND(s->e.event) == M68K_EVENT_NATIVE && serve(s, M68K_EVENT_ARG(s->e.event)))
			continue;
		s->e.stopped = M68K_EVENT_KIND(s->e.event) == M68K_EVENT_NATIVE ? M68K_EVENT_ARG(s->e.event) : 0;
		return;
	}
}

static void make_tmp_path(char *buf, size_t cap, const char *tag)
{
	const char *tmp = getenv("TMPDIR");

	snprintf(buf, cap, "%s/classic_trace_%s_%ld.log", tmp && tmp[0] ? tmp : ".", tag, (long)getpid());
	unlink(buf);
}

static void read_file_all(const char *path, char *buf, size_t cap)
{
	FILE *f = fopen(path, "r");
	size_t n = 0;

	if (f) {
		n = fread(buf, 1, cap - 1, f);
		fclose(f);
	}
	buf[n] = '\0';
}

/* When DARLING_M68K_TRACE is unset or lacks "traps", tracing stays off with no output. */
static void test_disabled(enum classic_model model)
{
	static struct sc s;
	char out_path[512];

	make_tmp_path(out_path, sizeof out_path, "off");
	unsetenv("DARLING_M68K_TRACE");
	setenv("DARLING_M68K_TRACE_OUT", out_path, 1);
	if (!setup(&s, model))
		return;
	CHECK("disabled: m68k_trace_enabled is 0", m68k_trace_enabled(s.e.ctx) == 0);
	PUT(&s, APP(&s),
		0x3038, 0x1234,  /* move.w ($1234).w,d0 */
		0xA982,          /* _CloseDialog (todo) */
		0x4E75);         /* rts */
	eng_start(&s, APP(&s), 0);
	run_until_stop(&s);
	m68k_trace_dump(s.e.ctx);
	teardown(&s);
	CHECK("disabled: no trace file created", access(out_path, F_OK) != 0);
	unlink(out_path);
	unsetenv("DARLING_M68K_TRACE_OUT");
}

/* Exercises patched 68k trap, native traps, exact-word OS variant, todo/unmapped/absent traps,
   listed vs unlisted low-memory reads, deduplication with first PC, and sort order. */
static void test_traps_and_lowmem(enum classic_model model)
{
	static struct sc s;
	char out_path[512];
	char report[8192];
	uint32_t pc_first_1e20, pc_1ffc, pc_null, cur;
	unsigned i;

	make_tmp_path(out_path, sizeof out_path, "on");
	setenv("DARLING_M68K_TRACE", "other,traps", 1);
	setenv("DARLING_M68K_TRACE_OUT", out_path, 1);
	if (!setup(&s, model))
		return;
	CHECK("enabled: comma-separated token enables traps", m68k_trace_enabled(s.e.ctx) == M68K_TRACE_TRAPS);

	/* 68k patch for DrawString (0xA884, darling): pops 4-byte pointer arg without hitting a native stub.
	   move.l (sp),4(sp); addq.l #4,sp; rts */
	PUT(&s, PATCH(&s), 0x2F57, 0x0004, 0x588F, 0x4E75);

	/* 1) Install 68k patch on DrawString via _SetToolTrapAddress (0xA647 x1), call _DrawString (0xA884 x2),
	      call _GetTrapAddress (0xA146 x3), call _GetOSTrapAddress (0xA346 x1), call _NewHandleClear (0xA322 x1),
	      read listed & unlisted lowmem. */
	cur = APP(&s);
#define EMIT(...) do { const uint16_t w_[] = { __VA_ARGS__ }; \
		for (unsigned k_ = 0; k_ < sizeof w_ / 2; k_++, cur += 2) wr16(&s, cur, w_[k_]); } while (0)
	EMIT(0x203C, 0x0000, 0xA884);                /* move.l #$A884,d0 */
	EMIT(0x207C, HI(PATCH(&s)), LO(PATCH(&s)));  /* movea.l #PATCH,a0 */
	EMIT(0xA647);                                /* _SetToolTrapAddress (classic x1) */
	EMIT(0x2F3C, 0x0000, 0x0000, 0xA884);        /* DrawString(NULL) (68k-patched x1) */
	EMIT(0x2F3C, 0x0000, 0x0000, 0xA884);        /* DrawString(NULL) (68k-patched x2) */
	EMIT(0xA146, 0xA146, 0xA146);                /* _GetTrapAddress (classic x3) */
	EMIT(0x203C, 0x0000, 0x0022, 0xA346);        /* _GetOSTrapAddress (classic x1) */
	EMIT(0xA322);                                /* _NewHandleClear (darling exact-word x1) */
	/* Listed lowmem reads: Ticks (0x16A), MemErr (0x220), ROM85 (0x28E), CurApRefNum (0x900) */
	EMIT(0x2038, 0x016A);
	EMIT(0x3038, 0x0220);
	EMIT(0x3038, 0x028E);
	EMIT(0x3038, 0x0900);
	/* Unlisted lowmem reads (outside 0x0E00..0x1DFF trap table): 0x1E20 x3 (from 2 PCs), 0x1FFC x1, 0x0000 byte x1 */
	pc_first_1e20 = cur;
	EMIT(0x3038, 0x1E20);                        /* word read at 0x1E20 (first PC) */
	EMIT(0x3038, 0x1E20);                        /* word read at 0x1E20 (second PC) */
	pc_1ffc = cur;
	if (model == CLASSIC_MODEL_68000)
		EMIT(0x3038, 0x1FFC);                    /* 68000 has 16-bit bus: word read at 0x1FFC */
	else
		EMIT(0x2038, 0x1FFC);                    /* 68030 has 32-bit bus: long read at 0x1FFC */
	pc_null = cur;
	EMIT(0x1039, 0x0000, 0x0000);                /* byte NULL read at 0x0000 */
	EMIT(0x3038, 0x1E20);                        /* third read of 0x1E20 */
	EMIT(0x4E75);                                /* rts */
#undef EMIT
	eng_start(&s, APP(&s), 0);
	run_until_stop(&s);
	CHECK("main traced run returned to stub 0", returned(&s));

	/* 2) Execute unimplemented / not-yet-done traps: Delay (0xA03B unmapped->todo x4), CloseDialog (0xA982 todo x1),
	      and CodeFragmentDispatch (0xAA5A absent in trap-status.tsv x1). Each stops at its reporting stub. */
	for (i = 0; i < 4; i++) {
		PUT(&s, APP(&s), 0xA03B, 0x4E75);
		eng_start(&s, APP(&s), 0);
		run_until_stop(&s);
		CHECK("Delay stopped at reporting stub", !returned(&s) && s.e.stopped != 0);
	}
	PUT(&s, APP(&s), 0xA982, 0x4E75);
	eng_start(&s, APP(&s), 0);
	run_until_stop(&s);
	CHECK("CloseDialog stopped at reporting stub", !returned(&s) && s.e.stopped != 0);

	PUT(&s, APP(&s), 0xAA5A, 0x4E75);
	eng_start(&s, APP(&s), 0);
	run_until_stop(&s);
	CHECK("absent slot stopped at _Unimplemented stub", !returned(&s) && s.e.stopped != 0);

	/* Shared-slot unmapped OS variants must stay todo, never inherit their slot winner's status. */
	PUT(&s, APP(&s), 0xA607, 0x4E75);
	eng_start(&s, APP(&s), 0);
	run_until_stop(&s);
	CHECK("PBHGetVInfoAsync stopped at reporting stub", !returned(&s) && s.e.stopped != 0);

	PUT(&s, APP(&s), 0xA3AD, 0x4E75);
	eng_start(&s, APP(&s), 0);
	run_until_stop(&s);
	CHECK("NewGestalt stopped at reporting stub", !returned(&s) && s.e.stopped != 0);

	PUT(&s, APP(&s), 0xA546, 0x4E75);
	eng_start(&s, APP(&s), 0);
	run_until_stop(&s);
	CHECK("INVALID_GetTrapAddress rejected and stopped at stub", !returned(&s) && s.e.stopped != 0);

	/* Rely on automatic dump inside m68k_destroy */
	teardown(&s);
	read_file_all(out_path, report, sizeof report);
	unlink(out_path);
	unsetenv("DARLING_M68K_TRACE");
	unsetenv("DARLING_M68K_TRACE_OUT");

	/* Verify total and unique trap counts (1 + 2 + 3 + 1 + 1 + 4 + 1 + 1 + 1 + 1 + 1 = 17 total, 11 unique) */
	CHECK("traps header has total=17, unique=11", strstr(report, "m68k-trace: traps (total=17, unique=11)") != NULL);

	/* Verify exact counts and names */
	const char *p_hpurge = strstr(report, "0xA03B  todo      count=4  Delay");
	const char *p_pbopen = strstr(report, "0xA607  todo      count=1  PBHGetVInfoAsync");
	const char *p_newgest = strstr(report, "0xA3AD  todo      count=1  NewGestalt");
	const char *p_badget = strstr(report, "0xA546  todo      count=1  INVALID_GetTrapAddress");
	const char *p_newwin = strstr(report, "0xA982  todo      count=1  CloseDialog");
	const char *p_absent = strstr(report, "0xAA5A  absent    count=1  CodeFragmentDispatch");
	const char *p_gettrap = strstr(report, "0xA146  classic   count=3  GetTrapAddress");
	const char *p_drawstr = strstr(report, "0xA884  darling   count=2  DrawString");
	const char *p_newh = strstr(report, "0xA322  darling   count=1  NewHandleClear");
	const char *p_getos = strstr(report, "0xA346  classic   count=1  GetOSTrapAddress");
	const char *p_settool = strstr(report, "0xA647  classic   count=1  SetToolTrapAddress");

	CHECK("Delay counted 4 times", p_hpurge != NULL);
	CHECK("PBHGetVInfoAsync classified as todo", p_pbopen != NULL);
	CHECK("NewGestalt classified as todo", p_newgest != NULL);
	CHECK("INVALID_GetTrapAddress classified as todo", p_badget != NULL);
	CHECK("CloseDialog counted 1 time", p_newwin != NULL);
	CHECK("0xAA5A absent CodeFragmentDispatch counted 1 time", p_absent != NULL);
	CHECK("GetTrapAddress counted 3 times", p_gettrap != NULL);
	CHECK("68k-patched DrawString counted 2 times", p_drawstr != NULL);
	CHECK("exact-word NewHandleClear named and counted 1 time", p_newh != NULL);
	CHECK("GetOSTrapAddress classified as classic", p_getos != NULL);
	CHECK("SetToolTrapAddress classified as classic", p_settool != NULL);

	/* Verify not-yet-done/unimplemented traps sort before implemented traps, and descending by count within each group */
	CHECK("Delay (todo count=4) before CloseDialog (todo count=1)", p_hpurge && p_newwin && p_hpurge < p_newwin);
	CHECK("todo/absent traps (CloseDialog, PBHGetVInfoAsync, NewGestalt, INVALID_GetTrapAddress, absent) before GetTrapAddress",
		p_newwin && p_pbopen && p_newgest && p_badget && p_absent && p_gettrap
		&& p_newwin < p_gettrap && p_pbopen < p_gettrap && p_newgest < p_gettrap
		&& p_badget < p_gettrap && p_absent < p_gettrap);
	CHECK("GetTrapAddress (count=3) before DrawString (count=2) before SetToolTrapAddress (count=1)",
		p_gettrap && p_drawstr && p_settool && p_gettrap < p_drawstr && p_drawstr < p_settool);

	const char *p_unlisted = strstr(report, "m68k-trace: unlisted-lowmem (unique=3)");
	CHECK("unlisted-lowmem header has unique=3", p_unlisted != NULL);
	if (p_unlisted) {
		char want_1e20[96], want_1ffc[96], want_null[96];

		snprintf(want_1e20, sizeof want_1e20, "0x1E20  size=2  count=3  first_pc=0x%08X", pc_first_1e20);
		snprintf(want_1ffc, sizeof want_1ffc, "0x1FFC  size=%u  count=1  first_pc=0x%08X",
			model == CLASSIC_MODEL_68000 ? 2u : 4u, pc_1ffc);
		snprintf(want_null, sizeof want_null, "0x0000  size=1  count=1  first_pc=0x%08X", pc_null);
		CHECK("0x1E20 deduplicated with count=3 and first_pc", strstr(p_unlisted, want_1e20) != NULL);
		CHECK("0x1FFC logged with expected size count=1 first_pc", strstr(p_unlisted, want_1ffc) != NULL);
		CHECK("0x0000 NULL read logged with size=1 count=1 first_pc", strstr(p_unlisted, want_null) != NULL);
		CHECK("listed Ticks/MemErr/ROM85/CurApRefNum not logged as unlisted",
			strstr(p_unlisted, "  0x016A") == NULL && strstr(p_unlisted, "  0x0220") == NULL
			&& strstr(p_unlisted, "  0x028E") == NULL && strstr(p_unlisted, "  0x0900") == NULL);
		CHECK("vector fetch (0x0028) and trap tables (0x0400/0x0E00) not logged as unlisted",
			strstr(p_unlisted, "  0x0028") == NULL && strstr(p_unlisted, "  0x04") == NULL
			&& strstr(p_unlisted, "  0x0E") == NULL);
	}
}

/* When DARLING_M68K_TRACE_OUT is unset, report goes to stderr. */
static void test_stderr_default(void)
{
	int fds[2];
	pid_t pid;
	char buf[2048];
	ssize_t n, total = 0;
	int status = 0;

	if (pipe(fds) != 0) {
		failures++;
		return;
	}
	pid = fork();
	if (pid == 0) {
		static struct sc s;

		close(fds[0]);
		dup2(fds[1], STDERR_FILENO);
		close(fds[1]);
		unsetenv("DARLING_M68K_TRACE_OUT");
		setenv("DARLING_M68K_TRACE", "traps", 1);
		if (!setup(&s, CLASSIC_MODEL_68030))
			_exit(2);
		PUT(&s, APP(&s), 0xA982, 0x4E75);
		eng_start(&s, APP(&s), 0);
		run_until_stop(&s);
		teardown(&s);
		_exit(0);
	}
	close(fds[1]);
	while (total < (ssize_t)sizeof buf - 1 && (n = read(fds[0], buf + total, sizeof buf - 1 - (size_t)total)) > 0)
		total += n;
	close(fds[0]);
	buf[total] = '\0';
	waitpid(pid, &status, 0);
	CHECK("stderr default: child exited 0 and wrote trap report",
		WIFEXITED(status) && WEXITSTATUS(status) == 0 && strstr(buf, "m68k-trace: traps") != NULL
		&& strstr(buf, "0xA982  todo      count=1  CloseDialog") != NULL);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	test_disabled(CLASSIC_MODEL_68030);
	test_traps_and_lowmem(CLASSIC_MODEL_68000);
	test_traps_and_lowmem(CLASSIC_MODEL_68030);
	test_stderr_default();
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
