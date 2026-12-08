/* SPDX-License-Identifier: GPL-3.0-only */
/* The proof of task C2: an exported routine of a CFM-68K library is called from PowerPC code and returns its value. The
   caller is the main of call68k_main.s, assembled by the ppc toolchain's as and run by the PowerPC interpreter (pefrun.c)
   in the container of the hello fixture; the library is fixture_m68k.h's, prepared through cfm_prepare and run on the 68k
   engine. The only crossing between the two is one bridge routine of this test, which is what Mixed Mode will be (task C6): it
   takes the vector of a 68k routine and three arguments from r3 to r6 and hands them to cfm_m68k_call. The 68k routines are
   found by their exported names (cfm_find_export), and A5 at the call is the one in the vector.
   Usage: test_cfm_ppc_to_m68k <call68k_main.s>. Exits 77 (ctest SKIP_RETURN_CODE) if the ppc assembler is not found or the
   68k engine cannot be created. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfm_launch.h"
#include "cfm_m68k.h"
#include "cfm_run.h"
#include "cfm_test.h"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "fixture.h"
#pragma GCC diagnostic pop
#include "fixture_m68k.h"
#include "pefrun.h"
#include "ppc_as.h"

enum { HELLO_CODE_WORDS = 24, SLOT_BRIDGE = 8, SLOT_ROUTINE = 12, SLOT_ARGS = 16 };

static struct cfm_m68k engine;
static char message[256];

/* The bridge routine: r3 = the vector of a CFM-68K routine, r4 to r6 its arguments; r3 comes back as D0 */
static const char *call68k(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	struct cfm_m68k_error e;

	(void)env;
	if (cfm_m68k_call(&engine, args[0], args + 1, 3, 0, result, &e) != CFM_M68K_OK) {
		cfm_m68k_error_message(&e, message, sizeof message);
		return message;
	}
	return NULL;
}

static const struct cfm_bridge_routine routine = { "TestLib", "call68k", call68k };

int main(int argc, char **argv)
{
	static uint8_t caller[FX_MAX], library[FX68_MAX], code[FX_HELLO_CODE_LEN];
	struct cfm_host ppc, m68k;
	struct cfm_fragment caller_frag, lib_frag;
	struct cfm_error err;
	struct cfm_m68k_error e;
	struct cfm_bridge_env env;
	uint8_t *vector_host;
	uint32_t entry, bridge_vector, vec_sub3, vec_geta5, data, result, i;
	size_t code_size = 0, len;
	int rc;

	if (argc != 2) {
		printf("usage: test_cfm_ppc_to_m68k <call68k_main.s>\n");
		return 2;
	}
	rc = ppc_assemble_file(argv[1], code, sizeof code, &code_size);
	if (rc == 0) {
		printf("SKIP: no powerpc-apple-darwin8-as (set DARLING_PPC_TOOLCHAIN to the toolchain directory)\n");
		return 77;
	}
	CHECK("the caller assembles", rc == 1 && code_size > 0 && code_size <= 4 * HELLO_CODE_WORDS);
	if (rc != 1 || code_size == 0 || code_size > 4 * HELLO_CODE_WORDS)
		return 1;
	if (!pefrun_init()) {
		printf("SKIP: the PowerPC interpreter's guest memory cannot be mapped\n");
		return 77;
	}
	pefrun_reset();
	ppc = *pefrun_cfm_host();
	m68k = ppc;
	m68k.runs_m68k = 1;  /* a host runs one architecture: this copy prepares the library, the first one the caller */

	/* the 68k side: an engine over the arena, a library with no main, the exports looked up by name */
	if (cfm_m68k_open(&engine, &m68k, M68K_MODEL_68030, 0x10000, &e) != CFM_M68K_OK) {
		cfm_m68k_error_message(&e, message, sizeof message);
		printf("SKIP: %s\n", message);
		return 77;
	}
	len = fx68_build(library, sizeof library, FX68_LIBRARY);
	CHECK("the library prepares", len != 0 && cfm_prepare(library, len, &m68k, &lib_frag, &err) == CFM_OK);
	CHECK("its exports are found by name", cfm_find_export(&lib_frag, "sub3", &vec_sub3)
		&& cfm_find_export(&lib_frag, "geta5", &vec_geta5));

	/* the crossing: a bridge entry for the test's routine, and a transition vector {entry, 0} that points at it */
	memset(&env, 0, sizeof env);
	pefrun_set_bridge_env(&env);
	CHECK("the host gives an entry for the bridge routine", ppc.bridge(ppc.ctx, &routine, &entry));
	CHECK("and a vector", ppc.alloc_tvect(ppc.ctx, &vector_host, &bridge_vector));
	pefrun_put32(vector_host, entry);
	pefrun_put32(vector_host + 4, 0);

	/* the ppc side: hello's container with the assembled main, prepared on the ppc host */
	len = fx_hello(caller, "StdCLib", "write", 0);
	CHECK("the caller's container builds", len != 0);
	for (i = 0; i < HELLO_CODE_WORDS; i++)
		fx_put32(caller + FX_CODE_AT + 4 * i, i < code_size / 4 ? ppc_as_be32(code + 4 * i) : 0x60000000u);
	CHECK("the caller prepares", cfm_prepare(caller, len, &ppc, &caller_frag, &err) == CFM_OK);
	data = caller_frag.entries.main.address;  /* the data section: the vector of main is its first 8 bytes */

	pefrun_put32(pefrun_host(data + SLOT_BRIDGE), bridge_vector);
	pefrun_put32(pefrun_host(data + SLOT_ROUTINE), vec_sub3);
	pefrun_put32(pefrun_host(data + SLOT_ARGS), 100);
	pefrun_put32(pefrun_host(data + SLOT_ARGS + 4), 30);
	pefrun_put32(pefrun_host(data + SLOT_ARGS + 8), 2);
	CHECK("main returns what the 68k routine returned", cfm_run(&caller_frag, &ppc, 0, &result, &err) == CFM_OK
		&& result == 0x00020046u);
	CHECK("through the crossing, once", pefrun.bridge_call_count == 1 && pefrun.bridge_calls[0] == &routine
		&& pefrun.bridge_args[0] == vec_sub3);

	/* A5 during the call is the vector's: geta5 returns it */
	pefrun_put32(pefrun_host(data + SLOT_ROUTINE), vec_geta5);
	CHECK("A5 in the 68k routine is the one in its vector", cfm_run(&caller_frag, &ppc, 0, &result, &err) == CFM_OK
		&& result == pefrun_be32(pefrun_host(vec_geta5 + 4)) && result != 0);

	/* the same call with the arguments in another order gives another value */
	pefrun_put32(pefrun_host(data + SLOT_ROUTINE), vec_sub3);
	pefrun_put32(pefrun_host(data + SLOT_ARGS), 30);
	pefrun_put32(pefrun_host(data + SLOT_ARGS + 4), 100);
	CHECK("another order of arguments, another result", cfm_run(&caller_frag, &ppc, 0, &result, &err) == CFM_OK
		&& result == 0x0001FFBAu);

	cfm_fragment_free(&lib_frag);
	cfm_fragment_free(&caller_frag);
	cfm_m68k_close(&engine);
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
