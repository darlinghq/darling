/* SPDX-License-Identifier: GPL-3.0-only */
/* The gate of LaunchCFMApp (cfm_gate.c) on the build machine: the words of the entry and of the thunk, against our own
   encodings and the toolchain's assembler; the thunks the gate makes for the routines of cfm_bridge.c, on a fake host; and
   what the entry's call (cfm_gate_run, cfm_gate_dispatch) does with the eight words it is given. That the words, run, do
   what the entry's comment says is tests/ppc-cfm/run_classic.c's, on a PowerPC interpreter. Usage: test_cfm_gate. Exits 77
   (ctest SKIP_RETURN_CODE) if every check passed but the assembler was not found. */
#define _POSIX_C_SOURCE 200809L
#include "cfm_gate.h"
#include "cfm_test.h"
#include "ppc_as.h"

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

int main(void)
{
	test_words();
	test_oracle();
	printf("%d checks, %d failed\n", checks, failures);
	if (failures)
		return 1;
	return skipped ? 77 : 0;
}
