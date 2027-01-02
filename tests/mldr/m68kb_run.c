// Copyright (C) 2026 Darling contributors
//
// Test that a run in small budgets, through the provider shim (emu/m68k/macos/m68k_bridge.h), gives what one run gives: the same
// event, the same register block and the same memory, for a loop, a STOP, a program with T1 set (the trace exception comes back
// after each instruction, and one may be pending when a budget ends) and an FPU exception that is pending across calls (as in
// #6306 and #6330). Then two handles whose budgets are interleaved, and runs of one handle from many threads, one at a time.
#include <pthread.h>
#include "m68kb_test.h"

#define RESULT_SIZE 0x400u
static const unsigned slices[] = { 1, 2, 3, 7, 100, 1000 };

// 200 times: D0 += 1, a store of D0 to the next long word at `data`; then RETURN
static void put_loop(uint32_t code, uint32_t data)
{
	PUT(code, 0x7000, 0x41F9, HI(data), LO(data), 0x323C, 199, 0x5280, 0x20C0, 0x51C9, 0xFFFA, JMP_STUB(0));
}
// STOP with nothing to wake it
static void put_stop(uint32_t code) { PUT(code, 0x7605, 0x4E72, 0x2700, 0x7801); }
// T1 set: the handler of vector 9 counts in D7; four instructions and a jump
static void put_trace(uint32_t code)
{
	PUT(code, 0x7001, 0x7202, 0xD081, 0x4E71, JMP_STUB(0));
	PUT(VBR_TABLE + 9 * 4, HI(HANDLER), LO(HANDLER));
	PUT(HANDLER, 0x5287, 0x4E73);
}
// an FPU divide by zero with the exception enabled: taken at the next FPU instruction, whose handler counts in D6
static void put_fpu(uint32_t code)
{
	PUT(code, 0xF23C, 0x4000, 0x0000, 0x0001, 0xF200, 0x0420, 0xF280, 0x0000, 0x7A01, JMP_STUB(0));
	PUT(VBR_TABLE + 50 * 4, HI(HANDLER + 0x100), LO(HANDLER + 0x100));
	PUT(HANDLER + 0x100, 0x5286, JMP_STUB(0));
}

struct snapshot { uint32_t event; uint8_t regs[sizeof(struct m68k_regs)]; uint8_t data[RESULT_SIZE]; unsigned runs; };
static void take(struct snapshot* s, uint32_t event, uint32_t regs, uint32_t data, unsigned runs)
{
	s->event = event;
	memcpy(s->regs, G(regs), sizeof(s->regs));
	memcpy(s->data, G(data), RESULT_SIZE);
	s->runs = runs;
}
static int same(const struct snapshot* a, const struct snapshot* b)
{
	int ok = 1;
	if (a->event != b->event)
		printf("  event 0x%x against 0x%x\n", a->event, b->event), ok = 0;
	// trace_address is read and written only with M68K_PENDING_TRACE (emu_m68k.h): a run that ends without it leaves the old bytes
	const size_t pending_at = offsetof(struct m68k_regs, pending), trace_at = offsetof(struct m68k_regs, trace_address);
	const int trace = ((a->regs[pending_at] << 8 | a->regs[pending_at + 1]) & M68K_PENDING_TRACE) != 0;
	for (size_t i = 0; i < sizeof(a->regs); i++)
		if (a->regs[i] != b->regs[i] && (trace || i < trace_at || i >= trace_at + 4))
			printf("  register block byte %zu: 0x%02x against 0x%02x\n", i, a->regs[i], b->regs[i]), ok = 0;
	for (size_t i = 0; i < RESULT_SIZE; i++)
		if (a->data[i] != b->data[i])
			printf("  data byte %zu: 0x%02x against 0x%02x\n", i, a->data[i], b->data[i]), ok = 0;
	return ok;
}

// one program: the whole in one run, then in every slice; the state is made again before each
static void compare(const char* name, void (*put)(uint32_t), uint32_t sr, uint32_t vbr, uint32_t fpcr, uint32_t expect_kind,
	int reg, uint32_t expect_value)
{
	const uint32_t h = create(M68K_MODEL_68020);
	struct snapshot whole, sliced;
	char what[128];
	for (unsigned i = 0; i <= sizeof(slices) / sizeof(slices[0]); i++)
	{
		memset(G(DATA), 0, RESULT_SIZE);
		put(CODE);
		regs_init(REGS_A, CODE, STACK, (uint16_t) sr);
		wr32(REGS_A + offsetof(struct m68k_regs, vbr), vbr);
		wr32(REGS_A + offsetof(struct m68k_regs, fpcr), fpcr);
		unsigned runs = 0;
		const uint32_t event = i == 0 ? run(h, REGS_A, M68KB_BUDGET_MAX) : run_sliced(h, REGS_A, slices[i - 1], &runs);
		take(i == 0 ? &whole : &sliced, event, REGS_A, DATA, i == 0 ? 1 : runs);
		if (i == 0)
		{
			snprintf(what, sizeof(what), "%s: one run ends with the expected event", name);
			check(M68K_EVENT_KIND(event) == expect_kind, what);
			snprintf(what, sizeof(what), "%s: the program did what it was written for (d%d)", name, reg);
			check(reg_d(REGS_A, reg) == expect_value || (expect_value == 0xffffffffu && reg_d(REGS_A, reg) > 3), what);
			continue;
		}
		snprintf(what, sizeof(what), "%s: slices of %u give the result of one run (%u runs)", name, slices[i - 1], runs);
		check(same(&whole, &sliced), what);
		if (slices[i - 1] == 1)
		{
			snprintf(what, sizeof(what), "%s: a slice of 1 is really many runs", name);
			check(runs >= 3, what);
		}
	}
	CHECK_CODE(m68kb_destroy(h), M68KB_OK, "destroy");
}

// two handles, their budgets interleaved, each with its own registers and memory
static void interleaved(void)
{
	const uint32_t a = create(M68K_MODEL_68020), b = create(M68K_MODEL_68030);
	const uint32_t data_a = DATA, data_b = DATA + 0x1000;
	struct snapshot solo_a, solo_b, mixed_a, mixed_b;
	memset(G(data_a), 0, RESULT_SIZE); memset(G(data_b), 0, RESULT_SIZE);
	put_loop(CODE, data_a); put_loop(CODE_B, data_b);
	regs_init(REGS_A, CODE, STACK, 0x2700);
	regs_init(REGS_B, CODE_B, STACK - 0x1000, 0x2700);
	take(&solo_a, run(a, REGS_A, M68KB_BUDGET_MAX), REGS_A, data_a, 1);
	take(&solo_b, run(b, REGS_B, M68KB_BUDGET_MAX), REGS_B, data_b, 1);
	memset(G(data_a), 0, RESULT_SIZE); memset(G(data_b), 0, RESULT_SIZE);
	regs_init(REGS_A, CODE, STACK, 0x2700);
	regs_init(REGS_B, CODE_B, STACK - 0x1000, 0x2700);
	uint32_t ea = 0, eb = 0;
	unsigned n = 0;
	while ((!ea || M68K_EVENT_KIND(ea) == M68K_EVENT_POLL || !eb || M68K_EVENT_KIND(eb) == M68K_EVENT_POLL) && n++ < 100000)
	{
		if (!ea || M68K_EVENT_KIND(ea) == M68K_EVENT_POLL)
			ea = run(a, REGS_A, 5);
		if (!eb || M68K_EVENT_KIND(eb) == M68K_EVENT_POLL)
			eb = run(b, REGS_B, 3);
	}
	take(&mixed_a, ea, REGS_A, data_a, n);
	take(&mixed_b, eb, REGS_B, data_b, n);
	check(same(&solo_a, &mixed_a), "interleaved: the first handle gives its solo result");
	check(same(&solo_b, &mixed_b), "interleaved: the second handle gives its solo result");
	check(reg_d(REGS_A, 0) == 200 && reg_d(REGS_B, 0) == 200, "both counted to 200");
	m68kb_destroy(a);
	m68kb_destroy(b);
}

// one handle, each budget on a thread of its own, one at a time
struct hop { uint32_t h; uint32_t event; };
static void* hop_thread(void* arg)
{
	struct hop* hop = arg;
	hop->event = run(hop->h, REGS_A, 37);
	return NULL;
}
static void hopping(void)
{
	const uint32_t h = create(M68K_MODEL_68020);
	struct snapshot solo, hopped;
	memset(G(DATA), 0, RESULT_SIZE);
	put_loop(CODE, DATA);
	regs_init(REGS_A, CODE, STACK, 0x2700);
	take(&solo, run(h, REGS_A, M68KB_BUDGET_MAX), REGS_A, DATA, 1);
	memset(G(DATA), 0, RESULT_SIZE);
	regs_init(REGS_A, CODE, STACK, 0x2700);
	struct hop hop = { h, 0 };
	unsigned n = 0;
	do
	{
		pthread_t t;
		pthread_create(&t, NULL, hop_thread, &hop);
		pthread_join(t, NULL);
		n++;
	} while (M68K_EVENT_KIND(hop.event) == M68K_EVENT_POLL && n < 1000);
	take(&hopped, hop.event, REGS_A, DATA, n);
	check(n > 10 && same(&solo, &hopped), "a handle run in budgets on a thread of its own each gives the result of one run");
	m68kb_destroy(h);
}

// two threads, two handles, at the same time
static void* parallel_thread(void* arg)
{
	const uint32_t which = (uint32_t) (uintptr_t) arg;
	const uint32_t h = create(M68K_MODEL_68020), regs = which ? REGS_B : REGS_A;
	const uint32_t data = DATA + 0x2000 * (which + 1);
	memset(G(data), 0, RESULT_SIZE);
	put_loop(which ? CODE_B : CODE, data);
	regs_init(regs, which ? CODE_B : CODE, STACK - 0x4000 * which, 0x2700);
	for (int round = 0; round < 200; round++)
	{
		memset(G(data), 0, RESULT_SIZE);
		regs_init(regs, which ? CODE_B : CODE, STACK - 0x4000 * which, 0x2700);
		const uint32_t event = run_sliced(h, regs, 13 + which, NULL);
		if (M68K_EVENT_KIND(event) != M68K_EVENT_RETURN || reg_d(regs, 0) != 200 || rd32(data + 4 * 199) != 200)
		{
			check(0, "parallel: a run gave a wrong result");
			break;
		}
	}
	m68kb_destroy(h);
	return NULL;
}
static void parallel(void)
{
	pthread_t t[2];
	for (uintptr_t i = 0; i < 2; i++)
		pthread_create(&t[i], NULL, parallel_thread, (void*) i);
	for (int i = 0; i < 2; i++)
		pthread_join(t[i], NULL);
}

static void p_loop(uint32_t code) { put_loop(code, DATA); }

int main(void)
{
	watchdog(170);
	if (!map_window())
		return 1;
	open_shim();
	compare("loop", p_loop, 0x2700, 0, 0, M68K_EVENT_RETURN, 0, 200);
	compare("stop", put_stop, 0x2700, 0, 0, M68K_EVENT_HALT, 3, 5);
	compare("trace", put_trace, 0xA700, VBR_TABLE, 0, M68K_EVENT_RETURN, 7, 0xffffffffu);
	compare("fpu exception pending", put_fpu, 0x2700, VBR_TABLE, 0x0400, M68K_EVENT_RETURN, 6, 1);
	interleaved();
	hopping();
	parallel();
	check(pins_balanced(), "every unpin matches a pin, and nothing is left pinned");
	if (atomic_load(&failures))
	{
		printf("%d check(s) failed\n", atomic_load(&failures));
		return 1;
	}
	printf("PASS m68kb_run\n");
	return 0;
}
