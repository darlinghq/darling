/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_gate.h"

#include <stdio.h>
#include <unistd.h>

#include "cfm_trace.h"

#define ARGS_AT 56  /* the eight words in the entry's frame: 24 bytes of linkage and 32 of parameter area come first */
#define FRAME 96    /* ... and 8 spare bytes follow them, so that the frame is a multiple of 16 */

static const struct cfm_bridge_env *current_env;

void cfm_gate_entry_words(uint32_t dispatch, uint32_t w[CFM_GATE_ENTRY_WORDS])
{
	unsigned i, n = 0;

	w[n++] = 0x7C0802A6u;                               /* mflr r0 */
	w[n++] = 0x90010008u;                               /* stw r0,8(r1) */
	w[n++] = 0x94210000u | (0x10000u - FRAME);          /* stwu r1,-96(r1) */
	for (i = 0; i < CFM_BRIDGE_ARGS; i++)
		w[n++] = 0x90010000u | ((3 + i) << 21) | (ARGS_AT + 4 * i);  /* stw r(3+i),56+4i(r1) */
	w[n++] = 0x7D635B78u;                               /* mr r3,r11 */
	w[n++] = 0x38810000u | ARGS_AT;                     /* addi r4,r1,56 */
	w[n++] = 0x3D800000u | (dispatch >> 16);            /* lis r12,hi16(dispatch) */
	w[n++] = 0x618C0000u | (dispatch & 0xFFFFu);        /* ori r12,r12,lo16(dispatch) */
	w[n++] = 0x7D8903A6u;                               /* mtctr r12 */
	w[n++] = 0x4E800421u;                               /* bctrl */
	w[n++] = 0x38210000u | FRAME;                       /* addi r1,r1,96 */
	w[n++] = 0x80010008u;                               /* lwz r0,8(r1) */
	w[n++] = 0x7C0803A6u;                               /* mtlr r0 */
	w[n++] = 0x4E800020u;                               /* blr */
}

void cfm_gate_thunk_words(uint32_t entry, uint32_t index, uint32_t w[CFM_GATE_THUNK_WORDS])
{
	w[0] = 0x39600000u | index;                  /* li r11,index */
	w[1] = 0x3D800000u | (entry >> 16);          /* lis r12,hi16(entry) */
	w[2] = 0x618C0000u | (entry & 0xFFFFu);      /* ori r12,r12,lo16(entry) */
	w[3] = 0x7D8903A6u;                          /* mtctr r12 */
	w[4] = 0x4E800420u;                          /* bctr */
}

void cfm_gate_init(struct cfm_gate *g, const struct cfm_host *host, const struct cfm_bridge_env *env, uint32_t dispatch)
{
	cfm_codepool_init(&g->pool, host);
	g->dispatch = dispatch;
	g->entry = 0;
	current_env = env;
}

int cfm_gate_routine(struct cfm_gate *g, const struct cfm_bridge_routine *routine, uint32_t *address)
{
	uint32_t entry_words[CFM_GATE_ENTRY_WORDS], thunk_words[CFM_GATE_THUNK_WORDS];

	if (g->dispatch == 0 || routine == NULL || cfm_bridge_at(cfm_bridge_index(routine)) != routine)
		return 0;
	if (g->entry == 0) {
		cfm_gate_entry_words(g->dispatch, entry_words);
		if (!cfm_codepool_put(&g->pool, entry_words, CFM_GATE_ENTRY_WORDS, &g->entry))
			return 0;
	}
	cfm_gate_thunk_words(g->entry, cfm_bridge_index(routine), thunk_words);
	return cfm_codepool_put(&g->pool, thunk_words, CFM_GATE_THUNK_WORDS, address);
}

const char *cfm_gate_run(uint32_t index, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	static _Thread_local char message[60];
	const struct cfm_bridge_routine *routine = cfm_bridge_at(index);

	*result = args[0];
	if (current_env == NULL)
		return "a bridge routine was called before the gate was made";
	if (routine == NULL) {
		snprintf(message, sizeof message, "no bridge routine has the number %u", index);
		return message;
	}
	cfm_bridge_set_stack_args(args);
	if (cfm_trace_flags() & CFM_TRACE_CALLS) {
		const char *message;

		cfm_trace_bridge_enter(routine->library, routine->name, args);
		message = cfm_bridge_call(current_env, routine, args, result);
		cfm_trace_bridge_leave(routine->library, routine->name, *result, message);
		return message;
	}
	return cfm_bridge_call(current_env, routine, args, result);
}

uint32_t cfm_gate_dispatch(uint32_t index, const uint32_t args[CFM_BRIDGE_ARGS])
{
	uint32_t result;
	const char *message = cfm_gate_run(index, args, &result);

	if (message != NULL) {
		fprintf(stderr, "LaunchCFMApp: %s\n", message);
		fflush(NULL);  /* what the process wrote before is not lost; the termination routines are skipped */
		_exit(1);
	}
	return result;
}
