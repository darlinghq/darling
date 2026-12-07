/* SPDX-License-Identifier: GPL-3.0-only */
/* Starting a prepared fragment (cfm_run.c) against a fake host that scripts what each routine returns:
   the order of init, term registration and main, what main is given, and the 16-bit rule for init (GUESS L2). */
#include "cfm_run.h"
#include "cfm_test.h"

#define MAIN_AT 0x20000000u
#define INIT_AT 0x20000008u
#define TERM_AT 0x20000010u
#define BLOCK_AT 0x30000000u

/* every call and registration, in order: 'c' for a call, 't' for a term registration */
struct fake {
	char log[8];
	unsigned n;
	uint32_t called[4], arg[4];
	uint32_t registered;
	uint32_t init_result, main_result;
};

static uint32_t fake_call(void *ctx, uint32_t tvect, uint32_t arg)
{
	struct fake *f = ctx;

	if (f->n < 4) {
		f->log[f->n] = 'c'; f->called[f->n] = tvect; f->arg[f->n] = arg;
	}
	f->n++;
	return tvect == INIT_AT ? f->init_result : f->main_result;
}

static void fake_at_exit(void *ctx, uint32_t tvect)
{
	struct fake *f = ctx;

	if (f->n < 4)
		f->log[f->n] = 't';
	f->n++;
	f->registered = tvect;
}

static struct cfm_host host_of(struct fake *f)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.ctx = f; h.call = fake_call; h.at_exit = fake_at_exit;
	return h;
}

static struct cfm_fragment fragment(int init, int term)
{
	struct cfm_fragment fr;

	memset(&fr, 0, sizeof fr);
	fr.entries.main.present = 1; fr.entries.main.address = MAIN_AT;
	fr.entries.init.present = (uint8_t)init; fr.entries.init.address = init ? INIT_AT : 0;
	fr.entries.term.present = (uint8_t)term; fr.entries.term.address = term ? TERM_AT : 0;
	return fr;
}

static void test_init_error(void)
{
	CHECK("0 is success", cfm_init_error(0) == 0);
	CHECK("1 is error 1", cfm_init_error(1) == 1);
	CHECK("0x7FFF is error 32767", cfm_init_error(0x7FFFu) == 32767);
	CHECK("0x8000 is error -32768", cfm_init_error(0x8000u) == -32768);
	CHECK("0xFFFF is error -1", cfm_init_error(0xFFFFu) == -1);
	CHECK("0x00010000 is success: only the low 16 bits count", cfm_init_error(0x00010000u) == 0);
	CHECK("0xFFFF0000 is success too", cfm_init_error(0xFFFF0000u) == 0);
	CHECK("0x0001FFFF is error -1", cfm_init_error(0x0001FFFFu) == -1);
	CHECK("0xDEAD0005 is error 5", cfm_init_error(0xDEAD0005u) == 5);
}

static void test_main_only(void)
{
	struct fake f;
	struct cfm_host h;
	struct cfm_fragment fr = fragment(0, 0);
	struct cfm_error e;
	uint32_t result = 0;

	memset(&f, 0, sizeof f);
	f.main_result = 7;
	h = host_of(&f);
	memset(&e, 0xAA, sizeof e);
	CHECK("main only runs", cfm_run(&fr, &h, BLOCK_AT, &result, &e) == CFM_OK && e.status == CFM_OK);
	CHECK("main was called once, with r3 = 0, and nothing was registered", f.n == 1 && f.called[0] == MAIN_AT
		&& f.arg[0] == 0 && f.registered == 0);
	CHECK("its result is returned", result == 7);
}

static void test_lifecycle(void)
{
	struct fake f;
	struct cfm_host h;
	struct cfm_fragment fr = fragment(1, 1);
	struct cfm_error e;
	uint32_t result = 0;

	memset(&f, 0, sizeof f);
	f.main_result = 0x12345678u;
	h = host_of(&f);
	CHECK("init, term and main run", cfm_run(&fr, &h, BLOCK_AT, &result, &e) == CFM_OK);
	CHECK("in the order init, term registered, main", f.n == 3 && memcmp(f.log, "ctc", 3) == 0
		&& f.called[0] == INIT_AT && f.called[2] == MAIN_AT);
	CHECK("init got the block, main got 0", f.arg[0] == BLOCK_AT && f.arg[2] == 0);
	CHECK("term was registered, not called", f.registered == TERM_AT);
	CHECK("main's result is returned whole", result == 0x12345678u);
}

static void test_init_fails(void)
{
	static const uint32_t results[] = { 1, 0xFFFFu, 0x8000u, 0x0001FFFFu };
	static const int64_t errors[] = { 1, -1, -32768, -1 };
	struct fake f;
	struct cfm_host h;
	struct cfm_fragment fr = fragment(1, 1);
	struct cfm_error e;
	uint32_t result = 0xABCDu;
	unsigned i;

	for (i = 0; i < 4; i++) {
		char msg[100], want[100];

		memset(&f, 0, sizeof f);
		f.init_result = results[i];
		h = host_of(&f);
		memset(&e, 0xAA, sizeof e);
		result = 0xABCDu;
		CHECK("a failing init is CFM_ERR_INIT", cfm_run(&fr, &h, BLOCK_AT, &result, &e) == CFM_ERR_INIT
			&& e.status == CFM_ERR_INIT);
		CHECK("with its error code as a signed number", (int64_t)e.value == errors[i]);
		CHECK("main did not run and term was not registered", f.n == 1 && f.called[0] == INIT_AT
			&& f.registered == 0);
		CHECK("the result is not written", result == 0xABCDu);
		snprintf(want, sizeof want, "initialization routine failed (error %d)", (int)errors[i]);
		CHECK("the message has the code", (cfm_error_message(&e, msg, sizeof msg), strcmp(msg, want) == 0));
	}
	memset(&f, 0, sizeof f);
	f.init_result = 0x00010000u;
	h = host_of(&f);
	CHECK("an init that returns 0x00010000 succeeds (GUESS L2)", cfm_run(&fr, &h, BLOCK_AT, &result, &e) == CFM_OK
		&& f.n == 3);
}

int main(void)
{
	test_init_error();
	test_main_only();
	test_lifecycle();
	test_init_fails();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
