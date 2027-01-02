/* SPDX-License-Identifier: GPL-3.0-only */
/* The gate of LaunchCFMApp (cfm_gate.c) on the build machine: the words of the entry and of the thunk, against our own
   encodings and the toolchain's assembler; the thunks the gate makes for the routines of cfm_bridge.c, on a fake host; and
   what the entry's call (cfm_gate_run, cfm_gate_dispatch) does with the eight words it is given. That the words, run, do
   what the entry's comment says is tests/ppc-cfm/run_classic.c's, on a PowerPC interpreter. Usage: test_cfm_gate. Exits 77
   (ctest SKIP_RETURN_CODE) if every check passed but the assembler was not found. */
#define _POSIX_C_SOURCE 200809L
#include <sys/wait.h>
#include <unistd.h>

#include "cfm_adapt.h"
#include "cfm_gate.h"
#include "cfm_test.h"
#include "ppc_as.h"

enum { PAGES = 4, GUEST_BASE = 0x30000000, FLUSH_MAX = 512 };

static uint8_t arena[PAGES * CFM_PAGE_SIZE];

struct fake {
	unsigned mapped, flushes;
	int fail_map;
	struct { uint32_t address, length, first_word; } flush[FLUSH_MAX];
};

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static uint32_t word_at(uint32_t guest, unsigned i)
{
	return be32(arena + (guest - GUEST_BASE) + 4 * i);
}

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;

	if (f->fail_map || length != CFM_PAGE_SIZE || f->mapped == PAGES)
		return 0;
	*host = arena + f->mapped * CFM_PAGE_SIZE;
	*address = GUEST_BASE + f->mapped++ * CFM_PAGE_SIZE;
	return 1;
}

static int fake_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	(void)ctx; (void)host; (void)length;
	return prot == (CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC);
}

/* what the guest would execute is what is in memory when it is told to */
static void fake_flush(void *ctx, uint32_t address, uint32_t length)
{
	struct fake *f = ctx;

	if (f->flushes < FLUSH_MAX) {
		f->flush[f->flushes].address = address;
		f->flush[f->flushes].length = length;
		f->flush[f->flushes].first_word = word_at(address, 0);
	}
	f->flushes++;
}

static struct cfm_host host_of(struct fake *f)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.ctx = f;
	h.map = fake_map;
	h.protect = fake_protect;
	h.flush = fake_flush;
	return h;
}

/* ---- the words ---- */

/* The entry, from the instruction formats: XFX mflr, mtctr and mtlr, D form stw, stwu, addi, addis, ori and lwz, XL bctrl
   and blr, and mr as or. The frame is 96 bytes: 24 of linkage, 32 of parameter area, the eight words at 56, 8 spare. */
static void hand_entry(uint32_t dispatch, uint32_t w[CFM_GATE_ENTRY_WORDS])
{
	unsigned i;

	w[0] = 0x7C0802A6u;
	w[1] = 0x90010008u;
	w[2] = 0x9421FFA0u;
	for (i = 0; i < 8; i++)
		w[3 + i] = 0x90010000u + ((3u + i) << 21) + 56u + 4u * i;
	w[11] = 0x7D635B78u;
	w[12] = 0x38810038u;
	w[13] = 0x3D800000u + (dispatch >> 16);
	w[14] = 0x618C0000u + (dispatch & 0xFFFFu);
	w[15] = 0x7D8903A6u;
	w[16] = 0x4E800421u;
	w[17] = 0x38210060u;
	w[18] = 0x80010008u;
	w[19] = 0x7C0803A6u;
	w[20] = 0x4E800020u;
}

static void hand_thunk(uint32_t entry, uint32_t index, uint32_t w[CFM_GATE_THUNK_WORDS])
{
	w[0] = 0x39600000u + index;
	w[1] = 0x3D800000u + (entry >> 16);
	w[2] = 0x618C0000u + (entry & 0xFFFFu);
	w[3] = 0x7D8903A6u;
	w[4] = 0x4E800420u;
}

static const uint32_t addresses[] = { 0x30001234u, 0x80012345u, 0x0000ABCDu, 0xFFFF8000u, 0x00010000u, 0x7FFF0008u };
static const uint32_t indices[] = { 0, 1, 9, 0x7FFF, 0x100, 0x80 };
enum { N = sizeof addresses / sizeof addresses[0] };

static void test_words(void)
{
	unsigned i;

	for (i = 0; i < N; i++) {
		uint32_t w[CFM_GATE_ENTRY_WORDS], h[CFM_GATE_ENTRY_WORDS], tw[CFM_GATE_THUNK_WORDS], th[CFM_GATE_THUNK_WORDS];

		cfm_gate_entry_words(addresses[i], w);
		hand_entry(addresses[i], h);
		CHECK("the entry's words are the hand encoding", memcmp(w, h, sizeof w) == 0);
		cfm_gate_thunk_words(addresses[i], indices[i], tw);
		hand_thunk(addresses[i], indices[i], th);
		CHECK("the thunk's words are the hand encoding", memcmp(tw, th, sizeof tw) == 0);
	}
}

static int skipped;

static int same_bytes(const uint8_t *bytes, const uint32_t *w, unsigned n)
{
	unsigned i;

	for (i = 0; i < n; i++)
		if (ppc_as_be32(bytes + 4 * i) != w[i])
			return 0;
	return 1;
}

/* The same words as the assembler makes them from the text of the comments in cfm_gate.h */
static void test_oracle(void)
{
	char source[N * 700 + 16] = "\t.text\n";
	uint8_t bytes[N * 4 * (CFM_GATE_ENTRY_WORDS + CFM_GATE_THUNK_WORDS)];
	size_t size = 0, at = 0;
	unsigned i, k;
	int rc;

	for (i = 0; i < N; i++) {
		char *end = source + strlen(source);
		size_t left = sizeof source - strlen(source);

		end += snprintf(end, left, "\tmflr r0\n\tstw r0,8(r1)\n\tstwu r1,-96(r1)\n");
		for (k = 0; k < 8; k++)
			end += snprintf(end, left, "\tstw r%u,%u(r1)\n", 3 + k, 56 + 4 * k);
		snprintf(end, left, "\tmr r3,r11\n\taddi r4,r1,56\n\tlis r12,hi16(0x%08x)\n\tori r12,r12,lo16(0x%08x)\n\tmtctr r12\n"
			"\tbctrl\n\taddi r1,r1,96\n\tlwz r0,8(r1)\n\tmtlr r0\n\tblr\n"
			"\tli r11,%u\n\tlis r12,hi16(0x%08x)\n\tori r12,r12,lo16(0x%08x)\n\tmtctr r12\n\tbctr\n",
			addresses[i], addresses[i], indices[i], addresses[i], addresses[i]);
	}
	rc = ppc_assemble_text(source, bytes, sizeof bytes, &size);
	if (rc == 0) {
		printf("SKIP: no powerpc-apple-darwin8-as (set DARLING_PPC_TOOLCHAIN to the toolchain directory); words not checked against the assembler\n");
		skipped = 1;
		return;
	}
	CHECK("the assembler ran and made every entry and thunk", rc == 1 && size == sizeof bytes);
	for (i = 0; rc == 1 && size == sizeof bytes && i < N; i++) {
		uint32_t w[CFM_GATE_ENTRY_WORDS], tw[CFM_GATE_THUNK_WORDS];

		cfm_gate_entry_words(addresses[i], w);
		CHECK("the entry is what as produced", same_bytes(bytes + at, w, CFM_GATE_ENTRY_WORDS));
		at += 4 * CFM_GATE_ENTRY_WORDS;
		cfm_gate_thunk_words(addresses[i], indices[i], tw);
		CHECK("the thunk is what as produced", same_bytes(bytes + at, tw, CFM_GATE_THUNK_WORDS));
		at += 4 * CFM_GATE_THUNK_WORDS;
	}
}

/* The words of cfm_gate_frame_words, from their text */
static void test_frame_oracle(void)
{
	char source[N * 700 + 16] = "\t.text\n";
	uint8_t bytes[N * 4 * CFM_GATE_FRAME_WORDS];
	size_t size = 0;
	unsigned i;
	int rc;

	for (i = 0; i < N; i++)
		snprintf(source + strlen(source), sizeof source - strlen(source),
			"\tmflr r0\n\tstw r0,8(r1)\n\tmr r12,r1\n\tstwu r1,-%d(r1)\n\tlwz r11,0(r12)\n\tsubf r11,r12,r11\n"
			"\taddi r11,r11,-56\n\tsrawi. r11,r11,2\n\tble L%u\n\tcmpwi r11,%d\n\tble L%ucount\n\tli r11,%d\n"
			"L%ucount:\n\tmtctr r11\n\taddi r12,r12,52\n\taddi r11,r1,52\nL%ucopy:\n\tlwzu r0,4(r12)\n\tstwu r0,4(r11)\n"
			"\tbdnz L%ucopy\nL%u:\n\tlis r12,hi16(0x%08x)\n\tori r12,r12,lo16(0x%08x)\n\tmtctr r12\n\tbctrl\n"
			"\tlwz r1,0(r1)\n\tlwz r0,8(r1)\n\tmtlr r0\n\tblr\n",
			CFM_GATE_FRAME_BYTES, i, CFM_GATE_FRAME_STACK_WORDS, i, CFM_GATE_FRAME_STACK_WORDS, i, i, i, i, addresses[i], addresses[i]);
	rc = ppc_assemble_text(source, bytes, sizeof bytes, &size);
	if (rc == 0) {
		skipped = 1;
		return;
	}
	CHECK("the assembler ran and made every frame entry", rc == 1 && size == sizeof bytes);
	for (i = 0; rc == 1 && size == sizeof bytes && i < N; i++) {
		uint32_t w[CFM_GATE_FRAME_WORDS];

		cfm_gate_frame_words(addresses[i], w);
		CHECK("the frame entry is what as produced", same_bytes(bytes + i * sizeof w, w, CFM_GATE_FRAME_WORDS));
	}
}

/* ---- the gate over a host ---- */

static void test_routines(void)
{
	struct fake f = { 0 };
	struct cfm_host h = host_of(&f);
	struct cfm_gate g;
	static const struct cfm_bridge_env env;
	const struct cfm_bridge_routine *r0 = cfm_bridge_at(0), *r1 = cfm_bridge_at(1);
	uint32_t a0 = 0, a1 = 0, a2 = 0, w[CFM_GATE_THUNK_WORDS], e[CFM_GATE_ENTRY_WORDS];
	unsigned i;

	memset(arena, 0, sizeof arena);
	memset(&g, 0, sizeof g);
	CHECK("a gate that was not initialized gives nothing", !cfm_gate_routine(&g, r0, &a0) && f.mapped == 0);
	cfm_gate_init(&g, &h, &env, 0x12345678u);
	CHECK("the first routine", cfm_gate_routine(&g, r0, &a0));
	CHECK("makes the entry first, at the start of the page", g.entry == GUEST_BASE && f.mapped == 1);
	cfm_gate_entry_words(0x12345678u, e);
	for (i = 0; i < CFM_GATE_ENTRY_WORDS; i++)
		CHECK("the entry's words are in memory, and call the dispatch address", word_at(g.entry, i) == e[i]);
	CHECK("which is the one the gate was given", e[13] == 0x3D801234u && e[14] == 0x618C5678u);
	CHECK("and its thunk follows the entry", a0 == GUEST_BASE + 4 * CFM_GATE_ENTRY_WORDS);
	cfm_gate_thunk_words(g.entry, cfm_bridge_index(r0), w);
	for (i = 0; i < CFM_GATE_THUNK_WORDS; i++)
		CHECK("the thunk has the entry's address and the routine's number", word_at(a0, i) == w[i]);
	CHECK("the entry and the thunk were flushed, each whole and after its store", f.flushes == 2
		&& f.flush[0].address == g.entry && f.flush[0].length == 4 * CFM_GATE_ENTRY_WORDS && f.flush[0].first_word == 0x7C0802A6u
		&& f.flush[1].address == a0 && f.flush[1].length == 4 * CFM_GATE_THUNK_WORDS && f.flush[1].first_word == w[0]);

	CHECK("a second routine", cfm_gate_routine(&g, r1, &a1));
	cfm_gate_thunk_words(g.entry, cfm_bridge_index(r1), w);
	CHECK("has a thunk of its own that calls the same entry and has its own number", a1 == a0 + 4 * CFM_GATE_THUNK_WORDS
		&& word_at(a1, 0) == w[0] && word_at(a1, 0) != word_at(a0, 0) && word_at(a1, 2) == word_at(a0, 2));
	CHECK("and no second entry", f.flushes == 3);
	CHECK("the same routine again gets another thunk, as the resolver asks once per import",
		cfm_gate_routine(&g, r0, &a2) && a2 == a1 + 4 * CFM_GATE_THUNK_WORDS);

	/* past the end of the page: a new page without a second entry */
	for (i = 0; i < 2 * CFM_PAGE_SIZE / (4 * CFM_GATE_THUNK_WORDS); i++)
		if (!cfm_gate_routine(&g, r1, &a2))
			break;
	CHECK("thunks go on in a new page", i == 2 * CFM_PAGE_SIZE / (4 * CFM_GATE_THUNK_WORDS) && f.mapped == 3);
	CHECK("none of them is another entry", f.flushes == 4 + i);

	memset(&g, 0, sizeof g);
	cfm_gate_init(&g, &h, &env, 0x12345678u);
	{
		struct cfm_bridge_routine copy = *r0;

		CHECK("a routine that is not a row of the table is refused, whatever it holds", !cfm_gate_routine(&g, &copy, &a0)
			&& f.mapped == 3);
		CHECK("so is NULL", !cfm_gate_routine(&g, NULL, &a0) && f.mapped == 3);
		CHECK("a pointer into a row, not at its start", !cfm_gate_routine(&g, (const struct cfm_bridge_routine *)
			((const char *)r1 + 1), &a0) && f.mapped == 3);
		CHECK("one before the table", !cfm_gate_routine(&g, r0 - 1, &a0) && f.mapped == 3);
	}
	f.fail_map = 1;
	CHECK("a host with no memory gives nothing", !cfm_gate_routine(&g, r0, &a0) && g.entry == 0);
	f.fail_map = 0;
	CHECK("and the next try works", cfm_gate_routine(&g, r0, &a0) && g.entry != 0);
	{
		const struct cfm_bridge_routine *adapter = &cfm_adapter_at(1)->routine;
		const struct cfm_bridge_routine *foreign = &(struct cfm_bridge_routine){ "StdCLib", "qsort", adapter->fn };

		CHECK("the routine of an adapter is served too, under a number after the table's", cfm_gate_routine(&g, adapter, &a1)
			&& cfm_bridge_index(adapter) > cfm_bridge_index(r1) && cfm_bridge_at(cfm_bridge_index(adapter)) == adapter);
		cfm_gate_thunk_words(g.entry, cfm_bridge_index(adapter), w);
		for (i = 0; i < CFM_GATE_THUNK_WORDS; i++)
			CHECK("whose thunk carries that number", word_at(a1, i) == w[i]);
		CHECK("a copy of it is refused, as a copy of a row of the table is", !cfm_gate_routine(&g, foreign, &a2));
	}
}

/* ---- what the entry's call does ---- */

static unsigned cursor_calls;
static uint32_t invoked_code, invoked_args[CFM_INVOKE_ARGS];

static void count_cursor(void *ctx)
{
	(void)ctx;
	cursor_calls++;
}

static uint32_t record_invoke(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	(void)ctx;
	invoked_code = code;
	memcpy(invoked_args, args, sizeof invoked_args);
	return 0xCAFE0001u;
}

static uint8_t port_cell[4];
static uint32_t port_at;

static uint8_t *fake_guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	return address == 0x1000 && length == 4 ? port_cell : NULL;
}

static uint32_t fake_the_port(void *ctx)
{
	(void)ctx;
	return 0xAABBCCDDu;
}

static const struct cfm_qd_source port_qd = { .the_port = fake_the_port };

static unsigned index_of(const char *name)
{
	return cfm_bridge_index(cfm_bridge_find("InterfaceLib", name));
}

/* first of all: no gate has been made yet in this process */
static void test_before(void)
{
	const uint32_t args[CFM_BRIDGE_ARGS] = { 0 };
	uint32_t result = 0;
	const char *message = cfm_gate_run(0, args, &result);

	CHECK("before the gate is made, a call says so", message != NULL && strstr(message, "before the gate") != NULL);
}

static void test_run(void)
{
	struct fake f = { 0 };
	struct cfm_host h = host_of(&f);
	struct cfm_gate g;
	static struct cfm_upp upp;
	static struct cfm_bridge_env env = { .guest = fake_guest, .qd = &port_qd, .init_cursor = count_cursor, .upp = &upp,
		.call = record_invoke };
	/* r3 to r10 as CallUniversalProc takes them: the descriptor, the procedure information (a C routine of six words that
	   returns one) and six parameters */
	uint32_t args[CFM_BRIDGE_ARGS] = { 0, 0x3FFF1u, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA }, result = 0, thunk = 0;
	const char *message;

	memset(arena, 0, sizeof arena);
	CHECK("a descriptor pool", cfm_upp_init(&upp, &h));
	cfm_gate_init(&g, &h, &env, 0x12345678u);

	CHECK("a routine that returns nothing leaves r3 as it was", cfm_gate_run(index_of("InitCursor"), args, &result) == NULL
		&& result == 0 && cursor_calls == 1);
	args[0] = 0x1234;
	CHECK("whatever r3 was", cfm_gate_run(index_of("InitFonts"), args, &result) == NULL && result == 0x1234);

	CHECK("a descriptor", cfm_upp_thunk(&upp, 0x30009000u, &thunk));
	args[0] = thunk;
	result = 0;
	message = cfm_gate_run(index_of("CallUniversalProc"), args, &result);
	CHECK("a call that uses all eight words runs", message == NULL);
	CHECK("r3 reached the routine as its first argument", invoked_code == thunk);
	CHECK("r5 to r10 are the six parameters, in order", invoked_args[0] == 0xA5 && invoked_args[1] == 0xA6
		&& invoked_args[2] == 0xA7 && invoked_args[3] == 0xA8 && invoked_args[4] == 0xA9 && invoked_args[5] == 0xAA);
	CHECK("the routine's result is r3", result == 0xCAFE0001u);

	/* thePort: after InitGraf has said where it is, a routine called through the gate refreshes it (cfm_bridge_call) */
	env.the_port_at = &port_at;
	port_at = 0x1000;
	args[0] = 0;
	CHECK("a call through the gate stores Darling's current port at thePort", cfm_gate_run(index_of("InitFonts"), args, &result)
		== NULL && memcmp(port_cell, "\xAA\xBB\xCC\xDD", 4) == 0);
	env.the_port_at = NULL;
	args[0] = thunk;
	message = cfm_gate_run(5000, args, &result);
	CHECK("a number of no routine is a message that has the number", message != NULL && strstr(message, "no bridge routine has the number") != NULL
		&& strstr(message, "5000") != NULL);
	CHECK("and leaves r3 as it was", result == thunk);
	cfm_upp_destroy(&upp);
}

static void term_marker(void)
{
	ssize_t n = write(1, "TERM-RAN", 8);

	(void)n;
}

/* cfm_gate_dispatch in a child that has its stderr and its stdout (fully buffered, as on a pipe) in pipes, an exit handler that
   writes TERM-RAN and a line pending in stdout: the exit status, what it said on stderr, and what stdout got */
static int dispatch_in_child(unsigned index, const uint32_t args[CFM_BRIDGE_ARGS], char *said, size_t cap, char *out,
	size_t out_cap)
{
	int err[2], std[2], status = -1;
	ssize_t n;
	pid_t pid;

	if (pipe(err) != 0 || pipe(std) != 0)
		return -1;
	fflush(stdout);
	pid = fork();
	if (pid == 0) {
		uint32_t result;

		close(err[0]);
		close(std[0]);
		dup2(err[1], 2);
		dup2(std[1], 1);
		atexit(term_marker);
		printf("pending;");  /* stays in the buffer until stdio is flushed */
		result = cfm_gate_dispatch(index, args);
		_exit(result == 0x77u ? 0 : 3);  /* came back with the result: skips the buffer and the handler */
	}
	close(err[1]);
	close(std[1]);
	n = read(err[0], said, cap - 1);
	said[n > 0 ? n : 0] = 0;
	n = read(std[0], out, out_cap - 1);
	out[n > 0 ? n : 0] = 0;
	close(err[0]);
	close(std[0]);
	if (pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status))
		return WEXITSTATUS(status);
	return -1;
}

static void test_dispatch(void)
{
	struct fake f = { 0 };
	struct cfm_host h = host_of(&f);
	struct cfm_gate g;
	static const struct cfm_bridge_env env = { .init_cursor = count_cursor };  /* no pool: Mixed Mode routines refuse */
	uint32_t args[CFM_BRIDGE_ARGS] = { 0x77 };
	char said[200], out[100];

	cfm_gate_init(&g, &h, &env, 0x12345678u);
	CHECK("a routine that goes on returns its r3 to the caller, which carries on",
		dispatch_in_child(index_of("InitFonts"), args, said, sizeof said, out, sizeof out) == 0 && said[0] == 0);
	CHECK("one that cannot go on ends the process with status 1",
		dispatch_in_child(index_of("NewRoutineDescriptor"), args, said, sizeof said, out, sizeof out) == 1);
	CHECK("after saying what it was", strcmp(said, "LaunchCFMApp: NewRoutineDescriptor: this environment has no routine descriptor pool\n") == 0);
	CHECK("what the process had written is flushed first, and its termination routines do not run",
		strcmp(out, "pending;") == 0);
	CHECK("so does a number of no routine", dispatch_in_child(5000, args, said, sizeof said, out, sizeof out) == 1
		&& strstr(said, "no bridge routine has the number 5000") != NULL);
}

int main(void)
{
	test_before();
	test_words();
	test_oracle();
	test_frame_oracle();
	test_routines();
	test_run();
	test_dispatch();
	printf("%d checks, %d failed\n", checks, failures);
	if (failures)
		return 1;
	return skipped ? 77 : 0;
}
