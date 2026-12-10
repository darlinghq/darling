/* SPDX-License-Identifier: GPL-3.0-only */
/* The words of cfm_call.s (the thunk through which LaunchCFMApp calls a CFM routine) as the toolchain's assembler makes
   them, against the words below, which are our own encodings from the D, XL, XFX and X forms of "PowerPC Microprocessor
   Family: The Programming Environments", written without looking at the assembler's output. Usage: test_cfm_call
   <cfm_call.s>. Exits 77 (ctest SKIP_RETURN_CODE) if the assembler is not found. */
#define _POSIX_C_SOURCE 200809L
#include "cfm_test.h"
#include "ppc_as.h"

static const uint32_t want[] = {
	0x7C0802A6,  /* mflr  r0 */
	0x90010008,  /* stw   r0,8(r1) */
	0x9421FFC0,  /* stwu  r1,-64(r1) */
	0x90410014,  /* stw   r2,20(r1) */
	0x7C6C1B78,  /* mr    r12,r3 */
	0x800C0000,  /* lwz   r0,0(r12) */
	0x804C0004,  /* lwz   r2,4(r12) */
	0x7C0903A6,  /* mtctr r0 */
	0x7C832378,  /* mr    r3,r4 */
	0x4E800421,  /* bctrl */
	0x80410014,  /* lwz   r2,20(r1) */
	0x38210040,  /* addi  r1,r1,64 */
	0x80010008,  /* lwz   r0,8(r1) */
	0x7C0803A6,  /* mtlr  r0 */
	0x4E800020,  /* blr */
};

int main(int argc, char **argv)
{
	uint8_t text[512];
	size_t size = 0, i;
	int rc;

	if (argc != 2) {
		printf("usage: test_cfm_call <cfm_call.s>\n");
		return 2;
	}
	rc = ppc_assemble_file(argv[1], text, sizeof text, &size);
	if (rc == 0) {
		printf("SKIP: no powerpc-apple-darwin8-as (set DARLING_PPC_TOOLCHAIN to the toolchain directory)\n");
		return 77;
	}
	CHECK("the assembler ran", rc == 1);
	CHECK("the thunk is 15 words", size == sizeof want);
	for (i = 0; rc == 1 && i < sizeof want / sizeof want[0] && 4 * i + 4 <= size; i++) {
		char name[64];

		snprintf(name, sizeof name, "word %zu is 0x%08X", i, want[i]);
		CHECK(name, ppc_as_be32(text + 4 * i) == want[i]);
	}
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
