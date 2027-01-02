/* SPDX-License-Identifier: GPL-3.0-only */
#include "proof.h"

#include <time.h>

/* Only what the guest's libSystem has: time and localtime_r here, and write, mmap, munmap and mprotect in the host of proof_ppc.c.
   No printf, no malloc, no dlopen, no initialiser, no sysconf. The 68k routines are hand-assembled words, big-endian in the guest;
   the program reads and writes guest memory only as bytes, so that the byte order it checks is the guest's. */

static int failures;

static void result(int ok, const char *name)
{
	proof_say(ok ? "PASS " : "FAIL ");
	proof_say(name);
	proof_say("\n");
	if (!ok)
		failures++;
}

static void say_num(int32_t v)
{
	char b[16];
	unsigned n = 15, u = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;

	b[n] = 0;
	do {
		b[--n] = (char)('0' + u % 10);
		u /= 10;
	} while (u != 0);
	if (v < 0)
		b[--n] = '-';
	proof_say(b + n);
}

/* After a FAIL line, the values: "  what: got G, wanted W" (its own line, not starting with FAIL, so that the list of failed rows is the FAIL lines).
   want is a number, or text where a range is wanted. Printed for a row that failed only. */
static void note(int ok, const char *what, int32_t got, const char *want_text, int32_t want)
{
	if (ok)
		return;
	proof_say("  ");
	proof_say(what);
	proof_say(": got ");
	say_num(got);
	proof_say(", wanted ");
	if (want_text != NULL) {
		proof_say(want_text);
	} else {
		say_num(want);
	}
	proof_say("\n");
}

static uint32_t be32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void set32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24);
	p[1] = (uint8_t)(v >> 16);
	p[2] = (uint8_t)(v >> 8);
	p[3] = (uint8_t)v;
}

/* The memory that the program maps itself (the page of routines) is reached through the host pointer that map gave, as a guest reaches
   its own memory: the guest address and the host pointer are the same thing in a PowerPC guest, and not in the host test. What lies in
   the engine's region (stack, registers) is reached with cfm_m68k_write_guest. */
static void put_words(uint8_t *dst, const uint16_t *w, unsigned n)
{
	unsigned i;

	for (i = 0; i < n; i++) {
		dst[2 * i] = (uint8_t)(w[i] >> 8);
		dst[2 * i + 1] = (uint8_t)w[i];
	}
}

static int put_long(struct cfm_m68k *m, uint32_t at, uint32_t v)
{
	struct cfm_m68k_error e;
	uint8_t b[4];

	set32(b, v);
	return cfm_m68k_write_guest(m, at, b, 4, &e) == CFM_M68K_OK;
}

/* Where the routines are in the page of guest memory that the host gave */
enum {
	TV_SUM = 0x00, TV_CALLBACK = 0x08, TV_FAULT = 0x10, TV_TIME = 0x18,
	CODE_SUM = 0x100, CODE_CALLBACK = 0x200, CODE_COUNT = 0x300, CODE_FAULT = 0x400, CODE_TIME = 0x500,
	DATA_A = 0x800
};

/* (a) long sum(long *p, long n): D0 = n, and the long words 1 to n written from p */
static const uint16_t sum_code[] = {
	0x206F, 0x0004,  /* MOVEA.L 4(A7),A0 */
	0x222F, 0x0008,  /* MOVE.L 8(A7),D1 */
	0x5381,          /* SUBQ.L #1,D1 */
	0x7000,          /* MOVEQ #0,D0 */
	0x5280,          /* loop: ADDQ.L #1,D0 */
	0x20C0,          /* MOVE.L D0,(A0)+ */
	0x51C9, 0xFFFA,  /* DBRA D1,loop */
	0x4E75           /* RTS */
};
/* (c) D0 counts up to D2; D3 is how many times this context has started the routine, kept in its own low memory at 0x300 (the engine's
   low-memory block is one per context), which the two-contexts row reads: one shared context would count 4, not 2 */
static const uint16_t count_code[] = {
	0x2638, 0x0300,  /* MOVE.L $0300.W,D3 */
	0x5283,          /* ADDQ.L #1,D3 */
	0x21C3, 0x0300,  /* MOVE.L D3,$0300.W */
	0x7000,          /* MOVEQ #0,D0 */
	0x5280,          /* loop: ADDQ.L #1,D0 */
	0xB082,          /* CMP.L D2,D0 */
	0x66FA,          /* BNE loop */
	0x4E75
};
/* (d) long fault(long *p): D0 = *p */
static const uint16_t fault_code[] = { 0x206F, 0x0004, 0x2010, 0x4E75 };
/* (e) long time(void): D0 = Time, at 0x20C, seconds since 1904 in the local zone */
static const uint16_t time_code[] = { 0x2038, 0x020C, 0x4E75 };

struct world {
	struct cfm_m68k m;
	uint32_t base;  /* the guest address of the page */
	uint8_t *page;  /* and its host pointer */
};

static int load_routines(struct world *w)
{
	struct cfm_m68k *m = &w->m;
	uint32_t native = cfm_m68k_native_address(m, CFM_M68K_FIRST_NATIVE);
	/* (b) long callback(long n): pushes n and calls this program's routine at the first native stub, whose result is in D0 */
	const uint16_t callback_code[] = {
		0x222F, 0x0004,  /* MOVE.L 4(A7),D1 */
		0x2F01,          /* MOVE.L D1,-(A7) */
		0x4EB9, (uint16_t)(native >> 16), (uint16_t)native,  /* JSR native */
		0x588F,          /* ADDQ.L #4,A7 */
		0x4E75
	};

	put_words(w->page + CODE_SUM, sum_code, sizeof sum_code / 2);
	put_words(w->page + CODE_CALLBACK, callback_code, sizeof callback_code / 2);
	put_words(w->page + CODE_COUNT, count_code, sizeof count_code / 2);
	put_words(w->page + CODE_FAULT, fault_code, sizeof fault_code / 2);
	put_words(w->page + CODE_TIME, time_code, sizeof time_code / 2);
	set32(w->page + TV_SUM, w->base + CODE_SUM);
	set32(w->page + TV_CALLBACK, w->base + CODE_CALLBACK);
	set32(w->page + TV_FAULT, w->base + CODE_FAULT);
	set32(w->page + TV_TIME, w->base + CODE_TIME);
	return 1;
}

/* (a) the loop: D0, and the words in guest memory compared as big-endian bytes */
static void check_loop(struct world *w)
{
	struct cfm_m68k_error e;
	uint32_t args[2], d0 = 0, i;
	int ok;

	args[0] = w->base + DATA_A;
	args[1] = 8;
	ok = cfm_m68k_call(&w->m, w->base + TV_SUM, args, 2, 0, &d0, &e) == CFM_M68K_OK;
	result(ok && d0 == 8, "loop: D0 is 8");
	note(ok && d0 == 8, ok ? "D0" : "call status (0 is OK)", ok ? (int32_t)d0 : 1, NULL, ok ? 8 : 0);
	for (i = 0; ok && i < 8; i++)
		ok = w->page[DATA_A + 4 * i] == 0 && w->page[DATA_A + 4 * i + 1] == 0 && w->page[DATA_A + 4 * i + 2] == 0
			&& w->page[DATA_A + 4 * i + 3] == i + 1;
	result(ok, "loop: the words are 1 to 8, most significant byte first");
	for (i = 0; !ok && i < 8; i++)
		if (w->page[DATA_A + 4 * i + 3] != i + 1 || w->page[DATA_A + 4 * i] != 0) {
			note(0, "index of the first wrong word", (int32_t)i, "no wrong word", 0);
			note(0, "its last byte", w->page[DATA_A + 4 * i + 3], NULL, (int32_t)i + 1);
			break;
		}
}

/* (b) a callback from 68k code to this program, with an argument and a result, nested twice: callback(n) asks this program, which
   runs callback(n - 1) on the engine, and answers n plus that; callback(0) is answered with 0 */
static struct { unsigned calls, depth, deepest; uint32_t code; } cb;

static void cpu_clear(struct cfm_m68k_cpu *cpu)
{
	unsigned i;

	for (i = 0; i < 8; i++)
		cpu->d[i] = cpu->a[i] = 0;
	cpu->pc = 0;
	cpu->sr = 0x2000;
}

static int serve(void *ctx, struct cfm_m68k *m, uint32_t stub, struct cfm_m68k_cpu *cpu, const char **why)
{
	struct cfm_m68k_error e;
	uint8_t frame[8];
	uint32_t n, ret, answer = 0;

	(void)ctx;
	if (stub != CFM_M68K_FIRST_NATIVE || cfm_m68k_read_guest(m, cpu->a[7], frame, 8, &e) != CFM_M68K_OK) {
		*why = "an unexpected stub";
		return CFM_M68K_SERVE_STOP;
	}
	ret = be32(frame);
	n = be32(frame + 4);
	cb.calls++;
	if (n > 0) {
		struct cfm_m68k_cpu in;
		uint8_t down[8];

		cpu_clear(&in);
		in.pc = cb.code;
		in.a[7] = cfm_m68k_stack(m) - 8;
		set32(down, cfm_m68k_return_address(m));
		set32(down + 4, n - 1);
		if (cfm_m68k_write_guest(m, in.a[7], down, 8, &e) != CFM_M68K_OK) {
			*why = "the nested frame could not be written";
			return CFM_M68K_SERVE_STOP;
		}
		if (++cb.depth > cb.deepest)
			cb.deepest = cb.depth;
		if (cfm_m68k_exec(m, &in, &e) != CFM_M68K_OK) {
			cb.depth--;
			*why = "the nested run failed";
			return CFM_M68K_SERVE_STOP;
		}
		cb.depth--;
		answer = in.d[0];
	}
	cpu->d[0] = answer + n;
	cpu->pc = ret;
	cpu->a[7] += 4;
	return CFM_M68K_SERVE_RESUME;
}

static void check_callback(struct world *w)
{
	struct cfm_m68k_error e;
	struct cfm_m68k_cpu cpu;
	uint8_t frame[8];

	cb.calls = cb.depth = cb.deepest = 0;
	cb.code = w->base + CODE_CALLBACK;
	w->m.hooks.serve = serve;
	cpu_clear(&cpu);
	cpu.pc = cb.code;
	cpu.a[7] = cfm_m68k_stack(&w->m) - 8;
	set32(frame, cfm_m68k_return_address(&w->m));
	set32(frame + 4, 2);
	result(cfm_m68k_write_guest(&w->m, cpu.a[7], frame, 8, &e) == CFM_M68K_OK
		&& cfm_m68k_exec(&w->m, &cpu, &e) == CFM_M68K_OK && cpu.d[0] == 3,
		"callback: 68k to this program with an argument, and the result is 2 + 1 + 0");
	result(cb.calls == 3 && cb.deepest == 2 && cb.depth == 0, "callback: three calls, nested twice");
	note(cb.calls == 3 && cb.deepest == 2 && cb.depth == 0, "calls", cb.calls, NULL, 3);
	note(cb.deepest == 2, "deepest nesting", cb.deepest, NULL, 2);
	note(cb.depth == 0, "depth left", cb.depth, NULL, 0);
	w->m.hooks.serve = NULL;
}

/* the registers of the run in depth 0, in the engine's register page, big-endian: the page is not one that cfm_m68k_write_guest reaches
   (it gives the stack and memory outside the region), so it is reached through the host pointer of the region */
static uint8_t *regs_ptr(const struct cfm_m68k *m)
{
	return m->region + (m->regs - m->region_address);
}

enum { R_D2 = 8, R_A7 = 60, R_PC = 64, R_SR = 68, R_BYTES = 196 };

static int d0_of(const struct cfm_m68k *m, uint32_t *d0)
{
	*d0 = be32(regs_ptr(m));
	return 1;
}

static int start_count(struct world *w, uint32_t limit)
{
	uint8_t *regs = regs_ptr(&w->m);
	unsigned i;

	for (i = 0; i < R_BYTES; i++)
		regs[i] = 0;
	set32(regs + R_D2, limit);
	set32(regs + R_A7, cfm_m68k_stack(&w->m) - 4);
	set32(regs + R_PC, w->base + CODE_COUNT);
	regs[R_SR] = 0x20;
	return put_long(&w->m, cfm_m68k_stack(&w->m) - 4, cfm_m68k_return_address(&w->m));
}

/* (c) a budget that ends in the middle of the routine, and the run goes on from there */
static void check_budget(struct world *w)
{
	uint32_t event = 0, d0 = 0, middle = 0, polls = 0;

	if (!start_count(w, 1000)) {
		result(0, "budget: the registers were written");
		return;
	}
	while (polls < 100) {
		event = m68k_run(w->m.ctx, w->m.regs, 100);
		if (M68K_EVENT_KIND(event) != M68K_EVENT_POLL)
			break;
		if (polls++ == 0 && !d0_of(&w->m, &middle))
			middle = 0;
	}
	result(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN && d0_of(&w->m, &d0) && d0 == 1000,
		"budget: the run goes on to its end, D0 is 1000");
	note(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN && d0 == 1000, "D0 at the end", (int32_t)d0, NULL, 1000);
	note(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN, "event kind", (int32_t)M68K_EVENT_KIND(event), NULL, M68K_EVENT_RETURN);
	result(polls >= 2 && middle > 0 && middle < 1000, "budget: it stopped in the middle, D0 was neither 0 nor 1000");
	note(polls >= 2, "polls", (int32_t)polls, "2 or more", 0);
	note(middle > 0 && middle < 1000, "D0 at the first stop", (int32_t)middle, "between 1 and 999", 0);
}

/* (d) a read of the guard page comes back as a fault with its address, and the engine runs on */
static void check_fault(struct world *w)
{
	struct cfm_m68k_error e;
	uint32_t arg = w->m.region_address, d0 = 0;
	int st;

	st = cfm_m68k_call(&w->m, w->base + TV_FAULT, &arg, 1, 0, &d0, &e);
	result(st == CFM_M68K_ERR_FAULT && e.address == arg, "fault: a read of the guard page is a fault at its address");
	note(st == CFM_M68K_ERR_FAULT, "status", st, NULL, CFM_M68K_ERR_FAULT);
	note(e.address == arg, "fault address", (int32_t)e.address, NULL, (int32_t)arg);
	set32(w->page + DATA_A, 1);
	arg = w->base + DATA_A;
	st = cfm_m68k_call(&w->m, w->base + TV_FAULT, &arg, 1, 0, &d0, &e);
	result(st == CFM_M68K_OK && d0 == 1, "fault: the next call on the same engine runs");
	note(st == CFM_M68K_OK, "status", st, NULL, CFM_M68K_OK);
	note(d0 == 1, "D0", (int32_t)d0, NULL, 1);
}

/* (e) Time in low memory is the guest's own clock and zone: seconds since 1904, in local time. The expected value is the clock plus a
   zone that the caller fixed (19800 s, +5:30, not a whole hour), not what localtime_r says again; where the caller does not know the zone
   (the guest's own), the zone used is printed, and UTC is "not shown": a zone that is lost would not show in it, so it is no pass. */
static void check_zone(struct world *w, int32_t fixed, int known)
{
	struct cfm_m68k_error e;
	struct tm tm;
	time_t now = time(NULL);
	uint32_t d0 = 0, want;
	int32_t zone;

	if (localtime_r(&now, &tm) == NULL) {
		result(0, "zone: localtime_r");
		return;
	}
	zone = (int32_t)tm.tm_gmtoff;
	proof_say("zone used by the guest: ");
	say_num(zone);
	proof_say(" s east of UTC\n");
	if (known && zone != fixed) {
		result(0, "zone: the guest's zone is the one that was set");
		return;
	}
	if (!known && zone == 0) {
		proof_say("NOTSHOWN zone: the guest's zone is UTC, so a lost zone would not show; set a zone that is not UTC\n");
		failures++;
		return;
	}
	want = (uint32_t)now + 2082844800u + (uint32_t)(known ? fixed : zone);
	{
		int st = cfm_m68k_call(&w->m, w->base + TV_TIME, NULL, 0, 0, &d0, &e);

		result(st == CFM_M68K_OK && d0 - want + 5u <= 10u, "zone: Time in low memory is the guest's clock plus its zone, within 5 s");
		note(st == CFM_M68K_OK, "status", st, NULL, CFM_M68K_OK);
		note(d0 - want + 5u <= 10u, "Time minus the wanted Time, in seconds", (int32_t)(d0 - want), "-5 to 5", 0);
	}
}

/* (f) two contexts, run in turns, twice: each ends with its own D0, and has counted its own two starts in its own low memory (D3) */
static int d3_of(const struct cfm_m68k *m)
{
	return (int)be32(regs_ptr(m) + 12);
}

static void check_two(struct world *a, struct world *b)
{
	static const uint32_t limit_a[2] = { 1000, 500 }, limit_b[2] = { 700, 300 };
	uint32_t da = 0, db = 0, ea, eb, n, round;
	int ok = 1;

	for (round = 0; ok && round < 2; round++) {
		if (!start_count(a, limit_a[round]) || !start_count(b, limit_b[round])) {
			result(0, "two: the registers were written");
			return;
		}
		ea = eb = M68K_EVENT(M68K_EVENT_POLL, 0);
		for (n = 0; (M68K_EVENT_KIND(ea) == M68K_EVENT_POLL || M68K_EVENT_KIND(eb) == M68K_EVENT_POLL) && n < 200; n++) {
			if (M68K_EVENT_KIND(ea) == M68K_EVENT_POLL)
				ea = m68k_run(a->m.ctx, a->m.regs, 90);
			if (M68K_EVENT_KIND(eb) == M68K_EVENT_POLL)
				eb = m68k_run(b->m.ctx, b->m.regs, 70);
		}
		d0_of(&a->m, &da);
		d0_of(&b->m, &db);
		ok = M68K_EVENT_KIND(ea) == M68K_EVENT_RETURN && M68K_EVENT_KIND(eb) == M68K_EVENT_RETURN && da == limit_a[round]
			&& db == limit_b[round] && d3_of(&a->m) == (int)round + 1 && d3_of(&b->m) == (int)round + 1;
	}
	result(ok, "two: two contexts run in turns, twice, and each ends with its own result and its own count of starts");
	if (!ok) {
		round = round > 0 ? round - 1 : 0;
		note(0, "a: D0", (int32_t)da, NULL, (int32_t)limit_a[round]);
		note(0, "b: D0", (int32_t)db, NULL, (int32_t)limit_b[round]);
		note(0, "a: starts counted", d3_of(&a->m), NULL, (int)round + 1);
		note(0, "b: starts counted", d3_of(&b->m), NULL, (int)round + 1);
	}
}

/* Every group of rows has an engine and a page of its own, so that one failure cannot carry the rows after it: if the set-up of a group
   fails, the line is "NOTRUN <group>: <why>" and it counts as a failure, never as a pass and never as a defect that was caught. */
static void not_run(const char *group, const char *why)
{
	proof_say("NOTRUN ");
	proof_say(group);
	proof_say(": ");
	proof_say(why);
	proof_say("\n");
	failures++;
}

static int setup(struct world *w, const struct cfm_host *host, const char *group)
{
	struct cfm_m68k_error e;

	if (cfm_m68k_open(&w->m, host, M68K_MODEL_68030, 0x10000, &e) != CFM_M68K_OK) {
		not_run(group, "the engine does not open");
		return 0;
	}
	if (!host->map(host->ctx, CFM_PAGE_SIZE, &w->page, &w->base) || w->page == NULL) {
		not_run(group, "the host gives no page for the routines");
		cfm_m68k_close(&w->m);
		return 0;
	}
	if (!load_routines(w)) {
		not_run(group, "the routines are not written");
		cfm_m68k_close(&w->m);
		return 0;
	}
	return 1;
}

int proof_run(const struct cfm_host *host, int32_t zone, int zone_known)
{
	static struct world a, b;
	struct cfm_m68k_error e;

	failures = 0;
	if (setup(&a, host, "loop")) {
		check_loop(&a);
		cfm_m68k_close(&a.m);
	}
	if (setup(&a, host, "callback")) {
		check_callback(&a);
		cfm_m68k_close(&a.m);
	}
	if (setup(&a, host, "budget")) {
		check_budget(&a);
		cfm_m68k_close(&a.m);
	}
	if (setup(&a, host, "fault")) {
		check_fault(&a);
		cfm_m68k_close(&a.m);
	}
	if (setup(&a, host, "zone")) {
		check_zone(&a, zone, zone_known);
		cfm_m68k_close(&a.m);
	}
	if (setup(&a, host, "two")) {
		b.base = a.base;
		b.page = a.page;
		if (cfm_m68k_open(&b.m, host, M68K_MODEL_68030, 0x10000, &e) != CFM_M68K_OK) {
			not_run("two", "the second engine does not open");
		} else {
			check_two(&a, &b);
			cfm_m68k_close(&b.m);
		}
		cfm_m68k_close(&a.m);
	}
	return failures;
}
