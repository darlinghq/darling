/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_bridge.h"
#include "cfm_records.h"
#include "cfm_classic_files.h"
#include "cfm_pkg1.h"
#include "cfm_pkg2.h"
#include "cfm_pkg3.h"
#include "cfm_pkg4.h"
#include "cfm_pkg5.h"
#include "cfm_pkg6.h"
#include "cfm_pkg7.h"
#include "cfm_toolbox.h"
#include "cfm_trap_export.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "cfm_adapt.h"
#include "cfm_fragments.h"
#include "cfm_libmap.h"
#include "cfm_lm.h"
#include "cfm_upp.h"
#include "classic_toolbox.h"

static _Thread_local const uint32_t *gate_args;

void cfm_bridge_set_stack_args(const uint32_t *args)
{
	gate_args = args;
}

const uint32_t *cfm_bridge_stack_args(const uint32_t *args)
{
	return args != NULL && args == gate_args ? args + 24 : NULL;
}

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

/* InitGraf(globalPtr): fills the application's QuickDraw globals through the pointer to thePort (cfm_qd.h) */
static const char *init_graf(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	uint32_t the_port = args[0];
	uint8_t *block;

	(void)result;
	if (the_port < CFM_QD_BELOW_THEPORT || (block = env->guest(env->ctx, the_port - CFM_QD_BELOW_THEPORT,
		CFM_QD_SPAN)) == NULL)
		return "InitGraf: the pointer to thePort does not have the QuickDraw globals below it in guest memory";
	if (env->the_port_at == NULL)
		return "InitGraf: the host has no place to keep the address of thePort";
	cfm_qd_init(block, env->qd);
	*env->the_port_at = the_port;
	return NULL;
}

/* Nothing to do (GUESS I4): Darling's managers keep their state in static storage that is ready at process
   start, fonts are read when used, and there is no application heap zone to grow. */
static const char *nothing_to_do(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result)
{
	(void)env; (void)args; (void)result;
	return NULL;
}

static const char *init_cursor(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result)
{
	(void)args; (void)result;
	env->init_cursor(env->ctx);
	return NULL;
}

/* The message of a refused Mixed Mode call, with the name of the routine */
static const char *mm_refusal(const char *routine, enum cfm_mm_status status)
{
	static _Thread_local char message[200];

	snprintf(message, sizeof message, "%s: %s", routine, cfm_mm_message(status));
	return message;
}

/* NewRoutineDescriptor(proc, procInfo, isa): the descriptor is the reverse thunk of proc (cfm_mixedmode.h). The ISA is
   a byte, and a byte parameter arrives as a whole word (GUESS M2). */
static const char *new_routine_descriptor(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result)
{
	enum cfm_mm_status st;
	struct cfm_procinfo info;

	if (env->upp == NULL)
		return "NewRoutineDescriptor: this environment has no routine descriptor pool";
	/* The address of an implemented trap (GetToolTrapAddress and its siblings) wrapped for the 68K instruction set: the descriptor
	   stands for the trap, which CallUniversalProc runs natively (there is no 68K engine for any other 68K routine) */
	if ((args[2] & 0xFFu) == CFM_ISA_M68K && env->classic != NULL && (*result = classic_tb_descriptor_of_trap(env->classic, args[0])) != 0) {
		st = cfm_procinfo_decode(args[1], &info);
		return st == CFM_MM_OK ? NULL : mm_refusal("NewRoutineDescriptor", st);
	}
	/* a 68K routine of the application's own: the descriptor is the thunk of the 68K engine (cfm_mm68k.h) */
	if ((args[2] & 0xFFu) == CFM_ISA_M68K && args[0] != 0 && env->m68k != NULL) {
		st = cfm_procinfo_decode(args[1], &info);
		if (st != CFM_MM_OK)
			return mm_refusal("NewRoutineDescriptor", st);
		return env->m68k->new_descriptor(env->m68k->ctx, args[0], args[1], result) ? NULL
			: "NewRoutineDescriptor: no memory for the descriptor of a 68K routine";
	}
	/* a PowerPC routine of a 68K program that loaded PowerPC code: a descriptor the 68K engine can run */
	if ((args[2] & 0xFFu) == CFM_ISA_POWERPC && args[0] != 0 && env->m68k != NULL && env->m68k->new_powerpc_descriptor != NULL) {
		st = cfm_procinfo_decode(args[1], &info);
		if (st != CFM_MM_OK)
			return mm_refusal("NewRoutineDescriptor", st);
		return env->m68k->new_powerpc_descriptor(env->m68k->ctx, args[0], args[1], result) ? NULL
			: "NewRoutineDescriptor: no memory for the descriptor of a PowerPC routine";
	}
	st = cfm_new_routine_descriptor(env->upp, args[0], args[1], args[2] & 0xFFu, result);
	/* the procedure information of a PowerPC routine is what 68K code that calls it will need */
	if (st == CFM_MM_OK && args[0] != 0 && env->m68k != NULL)
		env->m68k->note_powerpc(env->m68k->ctx, *result, args[0], args[1]);
	return st == CFM_MM_OK ? NULL : mm_refusal("NewRoutineDescriptor", st);
}

static int call_named(const struct cfm_bridge_env *env, const char *name, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *r3,
	const char **message)
{
	const struct cfm_bridge_routine *routine = cfm_bridge_find("InterfaceLib", name);
	const struct cfm_library_group *group = cfm_library_group("InterfaceLib");
	uint32_t code;

	*message = NULL;
	if (routine != NULL) {
		*r3 = args[0];
		if ((*message = cfm_bridge_call(env, routine, args, r3)) != NULL)
			return -1;
		return 1;
	}
	if (env->host != NULL && env->call != NULL && group != NULL && cfm_lookup_in_group(env->host, group, name, &code)) {
		*r3 = env->call(env->ctx, code, args);
		return 1;
	}
	return 0;
}

int cfm_bridge_call_named(const struct cfm_bridge_env *env, const char *name, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *r3,
	const char **message)
{
	struct cfm_records_signature signature;
	uint32_t a[CFM_BRIDGE_ARGS];
	cfm_routine own = cfm_records_routine(name);
	int status = 1;

	memcpy(a, args, sizeof a);
	*message = NULL;
	cfm_records_before(&signature, name, a);
	if (own != NULL && env->call != NULL)
		*r3 = env->call(env->ctx, (uint32_t)(uintptr_t)own, a);
	else
		status = call_named(env, name, a, r3, message);
	if (status == 1)
		*r3 = cfm_records_after(&signature, a, *r3);
	return status;
}

/* The parameters of the routine that CallUniversalProc gets: six in registers and, in a call through the gate, two more from the caller's
   stack. Returns how many there are. */
static unsigned universal_params(const uint32_t args[CFM_BRIDGE_ARGS], uint32_t params[CFM_MM_CALL_PARAMS])
{
	const uint32_t *stack = cfm_bridge_stack_args(args);

	memset(params, 0, CFM_MM_CALL_PARAMS * sizeof params[0]);
	memcpy(params, args + 2, CFM_MM_REG_PARAMS * sizeof params[0]);
	if (stack == NULL)
		return CFM_MM_REG_PARAMS;
	memcpy(params + CFM_MM_REG_PARAMS, stack, (CFM_MM_CALL_PARAMS - CFM_MM_REG_PARAMS) * sizeof params[0]);
	return CFM_MM_CALL_PARAMS;
}

/* CallUniversalProc of the descriptor of a trap: the routine that serves the trap runs, with the parameters the procedure
   information describes. The bridge routine of the same name is the one an import of it would get, else the routine of the Toolbox
   images (Carbon's); a trap that neither has is reported by name. */
static const char *call_trap(const struct cfm_bridge_env *env, const struct classic_tb_trap *trap, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result)
{
	static _Thread_local char message[200];
	struct cfm_procinfo info;
	uint32_t params[CFM_MM_CALL_PARAMS], slots[CFM_BRIDGE_ARGS] = { 0 }, r3 = 0;
	unsigned available = universal_params(args, params);
	enum cfm_mm_status st = cfm_procinfo_decode(args[1], &info);
	const char *m;

	if (st != CFM_MM_OK)
		return mm_refusal("CallUniversalProc", st);
	if (info.count > available)
		return mm_refusal("CallUniversalProc", CFM_MM_ERR_STACK_PARAMS);
	memcpy(slots, params, info.count * sizeof slots[0]);
	r3 = slots[0];
	switch (cfm_bridge_call_named(env, trap->name, slots, &r3, &m)) {
	case -1:
		return m;
	case 0:
		snprintf(message, sizeof message, "CallUniversalProc: the trap %s has no native routine here", trap->name);
		return message;
	}
	*result = info.result_size == 0 ? 0 : info.result_size == 4 ? r3 : r3 & ((1u << (8 * info.result_size)) - 1);
	return NULL;
}

static int guest_read(void *ctx, uint32_t address, unsigned size, uint32_t *value)
{
	const struct cfm_bridge_env *env = ctx;
	const uint8_t *p = env->guest(env->ctx, address, size);
	uint32_t v = 0;
	unsigned i;

	if (p == NULL)
		return 0;
	for (i = 0; i < size; i++)
		v = v << 8 | p[i];
	*value = v;
	return 1;
}

/* The fragments that static descriptors prepared (kFragmentNeedsPreparing), by the place of the container: a descriptor is called
   again and again, and a container is prepared once. The headers of the container (up to 512 bytes: its header and section table)
   are kept with the entry, so a container that a code resource's memory was reused for is prepared afresh. */
enum { PREPARED_MAX = 32, PREPARED_KEY = 512 };
static struct prepared {
	uint32_t at, length, main_vector;
	uint8_t key[PREPARED_KEY];
} prepared[PREPARED_MAX];
static unsigned prepared_count, prepared_next;
static pthread_mutex_t prepared_lock = PTHREAD_MUTEX_INITIALIZER;

static uint32_t prepared_main(uint32_t at, uint32_t length, const uint8_t *container)
{
	unsigned i, key = length < PREPARED_KEY ? length : PREPARED_KEY;
	uint32_t vector = 0;

	pthread_mutex_lock(&prepared_lock);
	for (i = 0; i < prepared_count && vector == 0; i++)
		if (prepared[i].at == at && prepared[i].length == length && memcmp(prepared[i].key, container, key) == 0)
			vector = prepared[i].main_vector;
	pthread_mutex_unlock(&prepared_lock);
	return vector;
}

static void prepared_add(uint32_t at, uint32_t length, const uint8_t *container, uint32_t vector)
{
	struct prepared *p;

	pthread_mutex_lock(&prepared_lock);
	if (prepared_count < PREPARED_MAX)
		p = &prepared[prepared_count++];
	else {
		p = &prepared[prepared_next];
		prepared_next = (prepared_next + 1) % PREPARED_MAX;
	}
	memset(p, 0, sizeof *p);
	p->at = at; p->length = length; p->main_vector = vector;
	memcpy(p->key, container, length < PREPARED_KEY ? length : PREPARED_KEY);
	pthread_mutex_unlock(&prepared_lock);
}

const char *cfm_bridge_prepare_fragment(const struct cfm_bridge_env *env, uint32_t address, uint32_t *vector)
{
	static _Thread_local char message[240];
	struct cfm_connection *connection = NULL;
	uint32_t length = cfm_pef_container_length(guest_read, (void *)env, address), at;
	const uint8_t *container = length != 0 ? env->guest(env->ctx, address, length) : NULL;
	int16_t err;

	if (container == NULL)
		return "CallUniversalProc: the routine descriptor needs its fragment prepared, and its procDescriptor is not a PEF container";
	if ((*vector = prepared_main(address, length, container)) != 0)
		return NULL;
	if (env->fragments == NULL)
		return "CallUniversalProc: the routine descriptor needs its fragment prepared, and this environment has no fragment table";
	err = cfm_get_mem_fragment(env->fragments, container, length, "", CFM_LOAD_PRIVATE, &connection, &at);
	if (err != CFM_FRAG_OK || at == 0) {
		snprintf(message, sizeof message, err != CFM_FRAG_OK
			? "CallUniversalProc: the fragment of the routine descriptor cannot be prepared (error %d)"
			: "CallUniversalProc: the fragment of the routine descriptor has no main symbol", (int)err);
		return message;
	}
	*vector = at;
	prepared_add(address, length, container, at);
	return NULL;
}

/* CallUniversalProc of a static RoutineDescriptor: a descriptor that is data in a code resource or a fragment's data section and not one
   that NewRoutineDescriptor made ("Inside Macintosh: PowerPC System Software", Mixed Mode Manager, "Routine Descriptors" and "Routine
   Flags"). The PowerPC record is the routine (the descriptor of a 68K routine alone was served earlier, by the 68K engine); its
   procDescriptor, an offset from the descriptor when kProcDescriptorIsRelative is set, is the transition vector of the routine, or, when
   kFragmentNeedsPreparing is set, a PEF container to prepare first, as GetMemFragment does, whose main symbol is the routine. The routine
   is called with the record's procedure information. *handled is zero when upp is no descriptor at all. */
static const char *call_static_descriptor(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result, int *handled)
{
	const char *message;
	struct cfm_rd_record r;
	uint32_t params[CFM_MM_CALL_PARAMS], proc, vector, thunk;
	enum cfm_mm_status st;

	*handled = 0;
	if (env->guest == NULL || !cfm_rd_parse(guest_read, (void *)env, args[0], CFM_ISA_POWERPC, &r))
		return NULL;
	*handled = 1;
	if (r.isa != CFM_ISA_POWERPC)
		return "CallUniversalProc: the descriptor holds a 68K routine only, and there is no 68K emulator here";
	proc = cfm_rd_proc_address(args[0], &r);
	vector = proc;
	if (r.flags & CFM_RD_FLAG_NEEDS_PREPARING && (message = cfm_bridge_prepare_fragment(env, proc, &vector)) != NULL)
		return message;
	if (!cfm_upp_thunk(env->upp, vector, &thunk))
		return "CallUniversalProc: out of memory for a routine descriptor";
	st = cfm_call_universal(env->upp, env->call, env->ctx, thunk, r.proc_info, params, universal_params(args, params), result);
	return st == CFM_MM_OK ? NULL : mm_refusal("CallUniversalProc", st);
}

/* Whether a routine descriptor, served or not, starts at address */
static int starts_with_mixed_mode_trap(const struct cfm_bridge_env *env, uint32_t address)
{
	const uint8_t *word = env->guest != NULL ? env->guest(env->ctx, address, 2) : NULL;

	return word != NULL && word[0] == (CFM_RD_TRAP_WORD >> 8) && word[1] == (CFM_RD_TRAP_WORD & 0xFF);
}

/* Whether there is memory at address for a routine or a descriptor to start at */
static int is_mapped(const struct cfm_bridge_env *env, uint32_t address)
{
	const uint8_t *word = env->guest != NULL ? env->guest(env->ctx, address, 2) : NULL;
	uintptr_t page_size = (uintptr_t)sysconf(_SC_PAGESIZE);

	return word != NULL && msync((void *)((uintptr_t)word & ~(page_size - 1)), 1, MS_ASYNC) == 0;
}

/* CallUniversalProc of a 68K routine, a descriptor or (code) a bare address */
static const char *call_68k(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], int code, uint32_t *result)
{
	uint32_t params[CFM_MM_CALL_PARAMS];
	unsigned available = universal_params(args, params);
	struct cfm_procinfo info;

	/* a procedure information that does not decode is the engine's to report */
	if (cfm_procinfo_decode(args[1], &info) == CFM_MM_OK && info.count > available)
		return mm_refusal("CallUniversalProc", CFM_MM_ERR_STACK_PARAMS);
	return (code ? env->m68k->call_code : env->m68k->call)(env->m68k->ctx, args[0], args[1], params, result);
}

/* CallUniversalProc(proc, procInfo, ...): the parameters are r5 to r10 and then the caller's stack */
static const char *call_universal_proc(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result)
{
	enum cfm_mm_status st;
	const struct classic_tb_trap *trap;
	uint32_t params[CFM_MM_CALL_PARAMS];
	unsigned available;

	if (env->upp == NULL || env->call == NULL)
		return "CallUniversalProc: this environment has no routine descriptor pool or no way to call code";
	if (env->classic != NULL && (trap = classic_tb_trap_of_descriptor(env->classic, args[0])) != NULL)
		return call_trap(env, trap, args, result);
	/* 68K code: a descriptor of a 68K routine */
	if (env->m68k != NULL && env->m68k->is_68k(env->m68k->ctx, args[0]))
		return call_68k(env, args, 0, result);
	available = universal_params(args, params);
	if (!cfm_upp_is_thunk(env->upp, args[0])) {
		static _Thread_local char message[80];
		int handled;
		const char *why;

		if (args[0] != 0 && env->guest != NULL && !is_mapped(env, args[0])) {
			snprintf(message, sizeof message, "CallUniversalProc: there is no routine at 0x%08x, which is not mapped", (unsigned)args[0]);
			return message;
		}
		why = call_static_descriptor(env, args, result, &handled);

		if (handled)
			return why;
		/* a function of Darling: a Toolbox call gave its address to the program as a universal procedure pointer */
		if (env->is_native != NULL && args[0] != 0 && env->is_native(env->ctx, args[0])) {
			st = cfm_call_native(env->call, env->ctx, args[0], args[1], params, available, result);
			return st == CFM_MM_OK ? NULL : mm_refusal("CallUniversalProc", st);
		}
		/* A universal procedure pointer is the address of a routine descriptor or an ordinary 68K procedure pointer, and a
		   PowerPC program calls the latter through CallUniversalProc too ("Inside Macintosh: PowerPC System Software", chapter 2) */
		if (env->m68k != NULL && args[0] != 0 && !starts_with_mixed_mode_trap(env, args[0])) {
			/* 68K instructions start at even addresses */
			if (args[0] & 1) {
				snprintf(message, sizeof message, "CallUniversalProc: there is no routine at 0x%08x, an odd address", (unsigned)args[0]);
				return message;
			}
			return call_68k(env, args, 1, result);
		}
	}
	st = cfm_call_universal(env->upp, env->call, env->ctx, args[0], args[1], params, available, result);
	return st == CFM_MM_OK ? NULL : mm_refusal("CallUniversalProc", st);
}

static const char *set_port(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	(void)result;
	env->change_port(env->ctx, CFM_PORT_SET_PORT, args[0], 0);
	return NULL;
}

static const char *set_gworld(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	(void)result;
	env->change_port(env->ctx, CFM_PORT_SET_GWORLD, args[0], args[1]);
	return NULL;
}

static const char *set_port_window_port(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result)
{
	(void)result;
	env->change_port(env->ctx, CFM_PORT_SET_WINDOW_PORT, args[0], 0);
	return NULL;
}

static const char *set_port_dialog_port(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result)
{
	(void)result;
	env->change_port(env->ctx, CFM_PORT_SET_DIALOG_PORT, args[0], 0);
	return NULL;
}

/* The thunk of a 68K routine's descriptor jumps here with the parameters in r3 to r9 and the descriptor's number in r10 */
static const char *call_68k_direct(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	if (env->m68k == NULL)
		return "a 68K routine was called, and this environment has no 68K engine";
	return env->m68k->call_direct(env->m68k->ctx, args, result);
}

/* CFBundleGetFunctionPointerForName: Darling's CFBundle gives the address of a Mach-O function's code, and a program of CarbonLib
   that looks Carbon's functions up by name (QueryCSV does, for at least 40) calls what it gets through the address of a transition
   vector, as it would a pointer in its own fragment. So the pointer is returned as a vector {code, 0} (cfm_vectors.h); NULL stays NULL
   (GUESS V1). */
static const char *bundle_function_pointer(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result)
{
	static const char name[] = "CFBundleGetFunctionPointerForName";
	const struct cfm_library_group *group = cfm_library_group("CarbonLib");
	uint32_t call[CFM_INVOKE_ARGS], function, code;

	if (env->call == NULL || env->host == NULL || env->vectors == NULL)
		return "CFBundleGetFunctionPointerForName: this environment has no way to call code, no host or no transition vectors";
	if (group == NULL || !cfm_lookup_in_group(env->host, group, name, &function))
		return "CFBundleGetFunctionPointerForName: the Mach-O function cannot be found";
	memcpy(call, args, sizeof call);
	code = env->call(env->ctx, function, call);
	if (code == 0) {
		*result = 0;
		return NULL;
	}
	if (!cfm_vector_of(env->vectors, env->host, code, result))
		return "CFBundleGetFunctionPointerForName: no memory for a transition vector";
	return NULL;
}

/* A CFM PowerPC indirect call expects a transition vector, while CGL's Mach-O
   dispatch table contains code addresses. AGL keeps a separate creation entry
   point that presents its public CGLMacro.h prefix in the CFM ABI. */
static const char *agl_create_context(const struct cfm_bridge_env *env,
	const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	static const char name[] = "_AGLCreateContextForCFM";
	const struct cfm_library_group *group = cfm_library_group("OpenGLLibrary");
	uint32_t function;

	if (env->call == NULL || env->host == NULL)
		return "aglCreateContext: this environment has no way to call AGL";
	if (group == NULL || !cfm_lookup_in_group(env->host, group, name, &function))
		return "aglCreateContext: AGL has no CFM context creator";
	*result = env->call(env->ctx, function, args);
	return NULL;
}

/* New<X>UPP(userRoutine) of the Carbon managers: Mach-O code calls the UPP it returns as a function, so the UPP of a PEF procedure
   is its reverse thunk (cfm_upp.h), the same one each time; a UPP that is already a thunk, and NULL, are returned as they are.
   Dispose<X>UPP does nothing with it (GUESS U2), as Darling's own UPP functions do nothing. */
static const char *new_upp(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	if (env->upp == NULL)
		return "New...UPP: this environment has no thunk pool";
	if (args[0] == 0 || cfm_upp_is_thunk(env->upp, args[0])) {
		*result = args[0];
		return NULL;
	}
	return cfm_upp_thunk(env->upp, args[0], result) ? NULL : "New...UPP: no memory for the thunk of a procedure";
}

/* The library names of the routines that serve every New<X>UPP and Dispose<X>UPP name, matched by
   cfm_bridge_find and by no import. */
#define NEW_UPP_LIBRARY "*"
#define DISPOSE_UPP_LIBRARY "**"

static const struct cfm_bridge_routine routines[] = {
	{ "InterfaceLib", "InitGraf", init_graf },
	{ "InterfaceLib", "InitFonts", nothing_to_do },
	{ "InterfaceLib", "InitWindows", nothing_to_do },
	{ "InterfaceLib", "InitMenus", nothing_to_do },
	{ "InterfaceLib", "InitDialogs", nothing_to_do },
	{ "InterfaceLib", "InitCursor", init_cursor },
	{ "InterfaceLib", "MaxApplZone", nothing_to_do },
	{ "InterfaceLib", "NewRoutineDescriptor", new_routine_descriptor },
	{ "InterfaceLib", "DisposeRoutineDescriptor", nothing_to_do },  /* every descriptor lives to the end (GUESS U2) */
	{ "InterfaceLib", "CallUniversalProc", call_universal_proc },
	/* The calls that change the port, so that cfm_bridge_call sees the change. SetPortWindowPort and
	   SetPortDialogPort are Carbon calls, from CarbonLib. */
	{ "InterfaceLib", "SetPort", set_port },
	{ "InterfaceLib", "SetGWorld", set_gworld },
	{ "CarbonLib", "CFBundleGetFunctionPointerForName", bundle_function_pointer },
	{ "OpenGLLibrary", "aglCreateContext", agl_create_context },
	{ "CarbonLib", "SetPort", set_port },
	{ "CarbonLib", "SetGWorld", set_gworld },
	{ "CarbonLib", "SetPortWindowPort", set_port_window_port },
	{ "CarbonLib", "SetPortDialogPort", set_port_dialog_port },
	{ "InterfaceLib", "SndSoundManagerVersion", cfm_tb_snd_sound_manager_version },
	{ "InterfaceLib", "SPBVersion", cfm_tb_spb_version },
	{ "InterfaceLib", "IUCompString", cfm_tb_iu_comp_string },
	{ "InterfaceLib", "IUCompPString", cfm_tb_iu_comp_string },
	{ "InterfaceLib", "IUEqualString", cfm_tb_iu_equal_string },
	{ "InterfaceLib", "IUEqualPString", cfm_tb_iu_equal_string },
	{ "InterfaceLib", "CloseDialog", cfm_tb_close_dialog },
	{ "InterfaceLib", "EnableItem", cfm_tb_enable_item },
	{ "InterfaceLib", "DisableItem", cfm_tb_disable_item },
	{ "InterfaceLib", "CheckItem", cfm_tb_check_item },
	{ "InterfaceLib", "CountMItems", cfm_tb_count_mitems },
	{ "InterfaceLib", "InvalRect", cfm_tb_inval_rect },
	{ "InterfaceLib", "ValidRect", cfm_tb_valid_rect },
	{ "InterfaceLib", "GetWTitle", cfm_tb_get_wtitle },
	{ "InterfaceLib", "UpdateDialog", cfm_tb_update_dialog },
	{ "AppearanceLib", "SetControlFontStyle", cfm_tb_set_control_font_style },
	{ "CarbonLib", "SetControlFontStyle", cfm_tb_set_control_font_style },
	{ "InterfaceLib", "GetVRefNum", cfm_tb_get_vrefnum },
	{ "InterfaceLib", "PBDTAddAPPLSync", cfm_tb_dt_add_appl },
	{ "InterfaceLib", "PBDTAddIconSync", cfm_tb_dt_add_icon },
	{ "InterfaceLib", "PBDTFlushSync", cfm_tb_dt_flush },
	{ "InterfaceLib", "PBDTCloseDown", cfm_tb_dt_close_down },
	{ "InterfaceLib", "OpenDeskAcc", cfm_tb_open_desk_acc },
	{ "InterfaceLib", "StandardGetFile", cfm_tb_standard_get_file },
	{ "InterfaceLib", "StandardPutFile", cfm_tb_standard_put_file },
	{ "InterfaceLib", "GetMCInfo", cfm_tb_get_mcinfo },
	{ "InterfaceLib", "SetMCInfo", cfm_tb_set_mcinfo },
	{ "InterfaceLib", "DisposeMCInfo", cfm_tb_dispose_mcinfo },
	{ "InterfaceLib", "ApplicationZone", cfm_tb_application_zone },
	{ "InterfaceLib", "LMGetApplLimit", cfm_tb_get_appl_limit },
	{ "InterfaceLib", "FreeMem", cfm_tb_free_mem },
	{ "InterfaceLib", "MaxBlock", cfm_tb_max_block },
	{ "InterfaceLib", "MaxMem", cfm_tb_max_mem },
	{ "InterfaceLib", "PurgeSpace", cfm_tb_purge_space },
	{ "InterfaceLib", "CompactMem", cfm_tb_compact_mem },
	{ "InterfaceLib", "LMGetCurApName", cfm_tb_get_cur_ap_name },
	{ "CarbonLib", "LMGetCurApName", cfm_tb_get_cur_ap_name },
	{ "InterfaceLib", "LMGetFinderName", cfm_tb_get_finder_name },
	{ "InterfaceLib", "GetDefFontSize", cfm_tb_get_def_font_size },
	{ "CarbonLib", "GetDefFontSize", cfm_tb_get_def_font_size },
	{ "InterfaceLib", "MeasureText", cfm_tb_measure_text },
	{ "InterfaceLib", "SystemTask", cfm_tb_system_task },
	{ "InterfaceLib", "SystemClick", nothing_to_do },
	{ "InterfaceLib", "CloseDeskAcc", nothing_to_do },
	{ "InterfaceLib", "SystemEdit", cfm_tb_system_edit },
	{ "InterfaceLib", "Delay", cfm_tb_delay },
	{ "InterfaceLib", "GetScrap", cfm_tb_get_scrap },
	{ "InterfaceLib", "PutScrap", cfm_tb_put_scrap },
	{ "InterfaceLib", "ZeroScrap", cfm_tb_zero_scrap },
	{ "InterfaceLib", "InfoScrap", cfm_tb_info_scrap },
	/* the classic-only calls of cfm_classic_calls.c */
	{ "InterfaceLib", "NewPtrSysClear", cfm_tb_new_ptr_sys_clear },
	{ "InterfaceLib", "LockMemory", cfm_tb_lock_memory },
	{ "InterfaceLib", "UnlockMemory", cfm_tb_unlock_memory },
	{ "InterfaceLib", "GetZone", cfm_tb_get_zone },
	{ "InterfaceLib", "SetZone", cfm_tb_set_zone },
	{ "InterfaceLib", "SystemZone", cfm_tb_system_zone },
	{ "InterfaceLib", "LMGetCurDirStore", cfm_tb_lm_get_cur_dir_store },
	{ "InterfaceLib", "LMGetSFSaveDisk", cfm_tb_lm_get_sf_save_disk },
	{ "InterfaceLib", "LMGetROM85", cfm_tb_lm_get_rom85 },
	{ "InterfaceLib", "LMGetTicks", cfm_tb_lm_get_ticks },
	{ "InterfaceLib", "SetA5", cfm_tb_return_zero },
	{ "InterfaceLib", "SetCurrentA5", cfm_tb_return_zero },
	{ "InterfaceLib", "FlushFonts", cfm_tb_return_zero },
	/* SystemEvent is not yet connected to the 68K Device Manager from a PowerPC process (GUESS T5). */
	{ "InterfaceLib", "SystemEvent", cfm_tb_return_zero },
	{ "InterfaceLib", "LMSetMBarHeight", cfm_tb_lm_set_mbar_height },
	{ "InterfaceLib", "LMGetSysEvtMask", cfm_tb_lm_get_sys_evt_mask },
	{ "InterfaceLib", "LMSetSysEvtMask", cfm_tb_lm_set_sys_evt_mask },
	{ "InterfaceLib", "GetOSEvent", cfm_tb_get_os_event },
	{ "InterfaceLib", "OSEventAvail", cfm_tb_os_event_avail },
	{ "InterfaceLib", "HandleZone", cfm_tb_handle_zone },
	{ "InterfaceLib", "PBStatusSync", cfm_tb_pb_status },
	{ "InterfaceLib", "SetApplLimit", nothing_to_do },  /* the heap of the program is Carbon's: there is no application zone to limit (GUESS I4) */
/* the calls of cfm_classic_absent.c: subsystems that Darling does not have, answered as a system without them answers */
	{ "InterfaceLib", "PLookupName", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "PRegisterName", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "PConfirmName", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "PRemoveName", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "PWriteDDP", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "NBPSetEntity", cfm_tb_nbp_set_entity },
	{ "InterfaceLib", "NBPExtract", cfm_tb_nbp_extract },
	{ "InterfaceLib", "NBPSetNTE", cfm_tb_nothing_to_fill },
	{ "InterfaceLib", "BuildDDPwds", cfm_tb_nothing_to_fill },
	{ "InterfaceLib", "GetDCtlEntry", cfm_tb_get_dctl_entry },
	{ "InterfaceLib", "DrvrInstall", cfm_tb_drvr_install },
	{ "InterfaceLib", "DILoad", cfm_tb_di_load },
	{ "InterfaceLib", "DIUnload", cfm_tb_di_load },
	{ "InterfaceLib", "DIBadMount", cfm_tb_di_bad_mount },
	{ "InterfaceLib", "InitEditionPackVersion", cfm_tb_init_edition_pack_version },
	/* the Edition Manager is not present: every call says it is not initialized */
	{ "InterfaceLib", "NewSection", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "RegisterSection", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "UnRegisterSection", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "IsRegisteredSection", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "AssociateSection", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "CreateEditionContainerFile", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "DeleteEditionContainerFile", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "OpenEdition", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "OpenNewEdition", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "CloseEdition", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "EditionHasFormat", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "ReadEdition", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "WriteEdition", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "GetEditionFormatMark", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "SetEditionFormatMark", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "GetEditionInfo", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "GoToPublisherSection", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "GetLastEditionContainerUsed", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "GetStandardFormats", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "GetEditionOpenerProc", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "SetEditionOpenerProc", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "CallEditionOpenerProc", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "CallFormatIOProc", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "NewSubscriberDialog", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "NewSubscriberExpDialog", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "NewPublisherDialog", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "NewPublisherExpDialog", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "SectionOptionsDialog", cfm_tb_init_edition_pack_version },
	{ "InterfaceLib", "SectionOptionsExpDialog", cfm_tb_init_edition_pack_version },
	/* no serial ports */
	{ "InterfaceLib", "SerClrBrk", cfm_tb_close_driver },
	{ "InterfaceLib", "SerSetBrk", cfm_tb_close_driver },
	{ "InterfaceLib", "SerHShake", cfm_tb_close_driver },
	{ "InterfaceLib", "RAMSDOpen", cfm_tb_ram_sd_open },
	{ "InterfaceLib", "RAMSDClose", nothing_to_do },
	/* Communications Resource Manager: nothing is registered */
	{ "InterfaceLib", "CRMGetHeader", cfm_tb_crm_get_header },
	{ "InterfaceLib", "CRMInstall", nothing_to_do },
	{ "InterfaceLib", "CRMRemove", cfm_tb_crm_remove },
	{ "InterfaceLib", "CRMGetCRMVersion", cfm_tb_return_zero },
	{ "InterfaceLib", "DIFormat", cfm_tb_no_such_drive },
	{ "InterfaceLib", "DIVerify", cfm_tb_no_such_drive },
	{ "InterfaceLib", "DIZero", cfm_tb_no_such_drive },
	{ "InterfaceLib", "DiskEject", cfm_tb_no_such_drive },
	{ "InterfaceLib", "DriveStatus", cfm_tb_no_such_drive },
	{ "InterfaceLib", "SetTagBuffer", cfm_tb_no_error },
	/* the machine is not shut down, restarted or reconfigured by a program */
	{ "InterfaceLib", "ShutDwnPower", nothing_to_do },
	{ "InterfaceLib", "ShutDwnStart", nothing_to_do },
	{ "InterfaceLib", "ShutDwnInstall", nothing_to_do },
	{ "InterfaceLib", "ShutDwnRemove", nothing_to_do },
	{ "InterfaceLib", "Restart", nothing_to_do },
	{ "InterfaceLib", "SetTime", nothing_to_do },
	{ "InterfaceLib", "SetDefaultStartup", nothing_to_do },
	{ "InterfaceLib", "SetOSDefault", nothing_to_do },
	{ "InterfaceLib", "ADBReInit", nothing_to_do },
	{ "InterfaceLib", "GetDefaultStartup", cfm_tb_get_default_startup },
	{ "InterfaceLib", "GetOSDefault", cfm_tb_get_os_default },
	{ "InterfaceLib", "ADBOp", cfm_tb_adb_op },
	{ "InterfaceLib", "CountAppFiles", cfm_tb_count_app_files },
	{ "InterfaceLib", "GetAppFiles", cfm_tb_get_app_files },
	{ "InterfaceLib", "ClrAppFiles", cfm_tb_clr_app_files },
	{ "InterfaceLib", "PostEvent", cfm_tb_post_event },
	{ "InterfaceLib", "PPostEvent", cfm_tb_ppost_event },
	{ "InterfaceLib", "GetEvQHdr", cfm_tb_lm_get_event_queue },
	{ "InterfaceLib", "GetVBLQHdr", cfm_tb_get_vbl_q_hdr },
	{ "InterfaceLib", "GetFSQHdr", cfm_tb_get_fs_q_hdr },
	{ "InterfaceLib", "MakeDataExecutable", cfm_tb_make_data_executable },
	/* CarbonLib programs that generate code import it too; the frameworks do not export it (Mac OS X 10.14.4 has none) */
	{ "CarbonLib", "MakeDataExecutable", cfm_tb_make_data_executable },
	{ "InterfaceLib", "SetUpA5", cfm_tb_return_zero },
	{ "InterfaceLib", "RestoreA5", cfm_tb_return_zero },
	{ "InterfaceLib", "Environs", cfm_tb_environs },
	{ "InterfaceLib", "GetMMUMode", cfm_tb_get_mmu_mode },
	{ "DriverServicesLib", "CurrentExecutionLevel", cfm_tb_return_zero },
	{ "DriverServicesLib", "SetProcessorCacheMode", cfm_tb_return_zero },
	{ "DriverServicesLib", "DelayForHardware", cfm_tb_delay_duration },
	{ "DriverServicesLib", "DelayFor", cfm_tb_delay_duration },
	{ "DriverServicesLib", "SynchronizeIO", cfm_tb_synchronize_io },
	{ "DriverServicesLib", "SysDebug", nothing_to_do },
	{ "DriverServicesLib", "SysDebugStr", nothing_to_do },
	{ "DriverServicesLib", "BlockCopy", cfm_tb_block_copy },
	{ "DriverServicesLib", "GetLogicalPageSize", cfm_tb_get_logical_page_size },
	{ "NameRegistryLib", "RegistryEntryIDInit", cfm_tb_registry_entry_id_init },
	{ "NameRegistryLib", "RegistryEntryIDDispose", cfm_tb_registry_entry_id_init },
	{ "NameRegistryLib", "RegistryEntryIDCopy", cfm_tb_registry_entry_id_copy },
	{ "NameRegistryLib", "RegistryEntryIDCompare", cfm_tb_registry_entry_id_compare },
	{ "NameRegistryLib", "RegistryEntryIterateCreate", cfm_tb_registry_iterate_create },
	{ "NameRegistryLib", "RegistryEntryIterateDispose", cfm_tb_no_error },
	{ "NameRegistryLib", "RegistryEntryIterate", cfm_tb_registry_iterate },
	{ "NameRegistryLib", "RegistryEntrySearch", cfm_tb_registry_iterate },
	{ "NameRegistryLib", "RegistryCStrEntryLookup", cfm_tb_registry_not_found },
	{ "NameRegistryLib", "RegistryPropertyGet", cfm_tb_registry_not_found },
	{ "NameRegistryLib", "RegistryPropertyGetSize", cfm_tb_registry_not_found },
	{ "PCILib", "ExpMgrConfigReadByte", cfm_tb_config_read_byte },
	{ "PCILib", "ExpMgrConfigReadWord", cfm_tb_config_read_word },
	{ "PCILib", "ExpMgrConfigReadLong", cfm_tb_config_read_long },
	{ "PCILib", "ExpMgrConfigWriteByte", cfm_tb_unimplemented },
	{ "PCILib", "ExpMgrConfigWriteWord", cfm_tb_unimplemented },
	{ "PCILib", "ExpMgrConfigWriteLong", cfm_tb_unimplemented },
	/* the configuration file calls of the classic Internet Config: there is one configuration and it needs no file */
	{ "InternetConfigLib", "ICFindConfigFile", cfm_tb_no_error },
	{ "InternetConfigLib", "ICFindUserConfigFile", cfm_tb_no_error },
	{ "InternetConfigLib", "ICGeneralFindConfigFile", cfm_tb_no_error },
	{ "InternetConfigLib", "ICChooseConfig", cfm_tb_no_error },
	{ "InternetConfigLib", "ICChooseNewConfig", cfm_tb_no_error },
	{ "InternetConfigLib", "ICSpecifyConfigFile", cfm_tb_no_error },
	{ "InternetConfigLib", "ICRefreshCaches", cfm_tb_no_error },
	{ "InternetConfigLib", "ICSetConfigReference", cfm_tb_no_error },
	{ "InternetConfigLib", "ICGetConfigReference", cfm_tb_unimplemented },
	{ "InterfaceLib", "SetWinColor", cfm_tb_set_win_color },
	{ "InterfaceLib", "GetAuxWin", cfm_tb_get_aux_win },
	{ "InterfaceLib", "AngleFromSlope", cfm_tb_angle_from_slope },
	{ "InterfaceLib", "DeltaPoint", cfm_tb_delta_point },
	{ "InterfaceLib", "HMGetHelpMenuHandle", cfm_tb_hm_get_help_menu_handle },
	{ "InterfaceLib", "LMGetTEScrpHandle", cfm_tb_lm_get_te_scrp_handle },
	{ "InterfaceLib", "LMSetTEScrpHandle", cfm_tb_lm_set_te_scrp_handle },
	{ "InterfaceLib", "LMGetTEScrpLength", cfm_tb_lm_get_te_scrp_length },
	{ "InterfaceLib", "LMSetTEScrpLength", cfm_tb_lm_set_te_scrp_length },
	{ "InterfaceLib", "LMGetSEvtEnb", cfm_tb_lm_get_sevt_enb },
	{ "InterfaceLib", "LMSetSEvtEnb", cfm_tb_lm_set_sevt_enb },
	{ "InterfaceLib", "LMGetEventQueue", cfm_tb_lm_get_event_queue },
	{ "InterfaceLib", "LMGetFCBSPtr", cfm_tb_lm_get_fcbs_ptr },
	{ "InterfaceLib", "LMGetVCBQHdr", cfm_tb_get_vcb_q_hdr },
	{ "InterfaceLib", "GetVCBQHdr", cfm_tb_get_vcb_q_hdr },
	{ "InterfaceLib", "GetDrvQHdr", cfm_tb_get_drv_q_hdr },
	/* the same as the accessor of the low-memory global DrvQHdr */
	{ "InterfaceLib", "LMGetDrvQHdr", cfm_tb_get_drv_q_hdr },
	{ "InterfaceLib", "LMSetTheZone", cfm_tb_set_zone },
	{ "InterfaceLib", "LMGetCurrentA5", cfm_tb_lm_get_current_a5 },
	{ "InterfaceLib", "InitCM", cfm_tb_unimplemented },
	{ "InterfaceLib", "InitCRM", cfm_tb_unimplemented },
	{ "InterfaceLib", "InitCTBUtilities", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMAccept", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMListen", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMOpen", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMClose", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMRead", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMWrite", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMStatus", cfm_tb_unimplemented },
	{ "InterfaceLib", "CRMGetIndToolName", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMGetProcID", cfm_tb_return_zero },
	{ "InterfaceLib", "CMChoose", cfm_tb_return_zero },
	{ "InterfaceLib", "CMNew", cfm_tb_return_zero },
	{ "InterfaceLib", "CMDispose", cfm_tb_return_zero },
	{ "InterfaceLib", "CRMSearch", cfm_tb_return_zero },
	{ "InterfaceLib", "BuildBDS", cfm_tb_return_zero },
	{ "InterfaceLib", "PCloseSkt", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "POpenSkt", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "GetZoneList", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "GetMyZone", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "IsMPPOpen", cfm_tb_return_zero },
	{ "InterfaceLib", "CMIdle", cfm_tb_return_zero },
	{ "InterfaceLib", "CMReset", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMIOKill", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMAbort", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMActivate", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMResume", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMEvent", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMGetConnEnvirons", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMSetConfig", cfm_tb_unimplemented },
	{ "InterfaceLib", "CMGetConfig", cfm_tb_return_zero },
	{ "InterfaceLib", "CMMenu", cfm_tb_return_zero },
	{ "InterfaceLib", "CMGetToolName", cfm_tb_cm_get_tool_name },
	{ "InterfaceLib", "CMGetUserData", cfm_tb_return_zero },
	{ "InterfaceLib", "CMSetUserData", cfm_tb_return_zero },
	{ "InterfaceLib", "SerStatus", cfm_tb_close_driver },
	{ "InterfaceLib", "PGetRequest", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "PKillGetReq", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "PKillSendReq", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "POpenATPSkt", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "PRelRspCB", cfm_tb_appletalk_no_driver },
	{ "InterfaceLib", "SVersion", cfm_tb_slot_out_of_bounds },
	{ "InterfaceLib", "SGetBlock", cfm_tb_slot_out_of_bounds },
	{ "InterfaceLib", "SGetSRsrc", cfm_tb_slot_no_more_resources },
	{ "InterfaceLib", "SGetTypeSRsrc", cfm_tb_slot_no_more_resources },
	{ "InterfaceLib", "SFindStruct", cfm_tb_slot_out_of_bounds },
	{ "InterfaceLib", "Control", cfm_tb_close_driver },
	{ "InterfaceLib", "KillIO", cfm_tb_close_driver },
	{ "InterfaceLib", "SerReset", cfm_tb_close_driver },
	{ "InterfaceLib", "SerSetBuf", cfm_tb_close_driver },
	{ "InterfaceLib", "SerGetBuf", cfm_tb_close_driver },
	{ "NetSprocketLib", "NSpInitialize", cfm_tb_unimplemented },
	{ "NetSprocketLib", "NSpGame_Dispose", cfm_tb_unimplemented },
	{ "NetSprocketLib", "NSpGame_Host", cfm_tb_unimplemented },
	{ "NetSprocketLib", "NSpGame_Join", cfm_tb_unimplemented },
	{ "NetSprocketLib", "NSpMessage_Send", cfm_tb_unimplemented },
	{ "NetSprocketLib", "NSpPlayer_GetEnumeration", cfm_tb_unimplemented },
	{ "NetSprocketLib", "NSpProtocolList_New", cfm_tb_unimplemented },
	{ "NetSprocketLib", "NSpClearMessageHeader", cfm_tb_return_zero },
	{ "NetSprocketLib", "NSpDoModalHostDialog", cfm_tb_return_zero },
	{ "NetSprocketLib", "NSpDoModalJoinDialog", cfm_tb_return_zero },
	{ "NetSprocketLib", "NSpMessage_Get", cfm_tb_return_zero },
	{ "NetSprocketLib", "NSpMessage_Release", cfm_tb_return_zero },
	{ "NetSprocketLib", "NSpPlayer_GetMyID", cfm_tb_return_zero },
	{ "NetSprocketLib", "NSpPlayer_ReleaseEnumeration", cfm_tb_return_zero },
	{ "NetSprocketLib", "NSpProtocolList_Dispose", cfm_tb_return_zero },
	{ "NetSprocketLib", "NSpProtocol_CreateAppleTalk", cfm_tb_return_zero },
	{ "NetSprocketLib", "NSpProtocol_Dispose", cfm_tb_return_zero },
	{ "NetSprocketLib", "NSpReleaseAddressReference", cfm_tb_return_zero },
	{ "InterfaceLib", "DeviceLoop", cfm_tb_device_loop },
	{ "InterfaceLib", "LMGetMBarHeight", cfm_tb_lm_get_mbar_height },
	{ "InterfaceLib", "LMGetKeyThresh", cfm_tb_lm_get_key_thresh },
	{ "InterfaceLib", "LMGetKeyRepThresh", cfm_tb_lm_get_key_rep_thresh },
	{ "CarbonLib", "LMGetKeyThresh", cfm_tb_lm_get_key_thresh },
	{ "CarbonLib", "LMGetKeyRepThresh", cfm_tb_lm_get_key_rep_thresh },
	/* GetFormatOrder is a CarbonLib call too (QuickdrawText.h: CarbonLib 1.0 and later); its direction procedure is the program's code */
	{ "CarbonLib", "GetFormatOrder", cfm_tb_pkg1_get_format_order },
	{ "InterfaceLib", "LMGetMainDevice", cfm_tb_lm_get_main_device },
	{ "InterfaceLib", "LMGetApplZone", cfm_tb_application_zone },
	{ "InterfaceLib", "LMGetWindowList", cfm_tb_lm_get_window_list },
	{ "InterfaceLib", "PBDeleteSync", cfm_tb_pb_delete },
	{ "InterfaceLib", "PBGetWDInfoSync", cfm_tb_pb_get_wd_info },
	{ "InterfaceLib", "ExitToShell", cfm_tb_exit_to_shell },
	{ "CarbonLib", "ExitToShell", cfm_tb_exit_to_shell },
	{ "InterfaceLib", "PBControlSync", cfm_tb_pb_control },
	{ "InterfaceLib", "PBControlAsync", cfm_tb_pb_control_async },
	{ "InterfaceLib", "PBOpenSync", cfm_tb_pb_open },
	{ "InterfaceLib", "OpenWD", cfm_tb_open_wd },
	{ "InterfaceLib", "CloseWD", cfm_tb_close_wd },
	{ "InterfaceLib", "GetVol", cfm_tb_get_vol },
	{ "InterfaceLib", "SetVol", cfm_tb_set_vol },
	{ "InterfaceLib", "FSOpen", cfm_tb_fs_open },
	{ "InterfaceLib", "FSDelete", cfm_tb_fs_delete },
	{ "InterfaceLib", "Create", cfm_tb_create },
	{ "InterfaceLib", "create", cfm_tb_c_create },
	{ "InterfaceLib", "setwtitle", cfm_tb_c_set_wtitle },
	{ "InterfaceLib", "getwtitle", cfm_tb_c_get_wtitle },
	{ "InterfaceLib", "newwindow", cfm_tb_c_new_window },
	{ "InterfaceLib", "newcwindow", cfm_tb_c_new_c_window },
	{ "InterfaceLib", "getnamedresource", cfm_tb_c_get_named_resource },
	{ "InterfaceLib", "fsopen", cfm_tb_c_fs_open },
	{ "InterfaceLib", "fsdelete", cfm_tb_c_fs_delete },
	{ "InterfaceLib", "fsrename", cfm_tb_c_fs_rename },
	{ "InterfaceLib", "getfinfo", cfm_tb_c_get_finfo },
	{ "InterfaceLib", "setfinfo", cfm_tb_c_set_finfo },
	{ "InterfaceLib", "setflock", cfm_tb_c_set_flock },
	{ "InterfaceLib", "rstflock", cfm_tb_c_rst_flock },
	{ "InterfaceLib", "PrOpen", cfm_tb_pr_open },
	{ "InterfaceLib", "PrClose", cfm_tb_pr_nothing },
	{ "InterfaceLib", "PrError", cfm_tb_pr_error },
	{ "InterfaceLib", "PrSetError", cfm_tb_pr_set_error },
	{ "InterfaceLib", "PrStlDialog", cfm_tb_pr_none },
	{ "InterfaceLib", "PrJobDialog", cfm_tb_pr_none },
	{ "InterfaceLib", "PrOpenDoc", cfm_tb_pr_none },
	{ "InterfaceLib", "PrCloseDoc", cfm_tb_pr_nothing },
	{ "InterfaceLib", "PrOpenPage", cfm_tb_pr_nothing },
	{ "InterfaceLib", "PrClosePage", cfm_tb_pr_nothing },
	{ "InterfaceLib", "PrPicFile", cfm_tb_pr_nothing },
	{ "InterfaceLib", "GetFInfo", cfm_tb_get_finfo },
	{ "InterfaceLib", "SetFInfo", cfm_tb_set_finfo },
	{ "InterfaceLib", "SFGetFile", cfm_tb_sf_get_file },
	{ "InterfaceLib", "SFPutFile", cfm_tb_sf_put_file },
	{ "InterfaceLib", "SFPGetFile", cfm_tb_sfp_get_file },
	{ "InterfaceLib", "SFPPutFile", cfm_tb_sfp_put_file },
	{ "InterfaceLib", "CustomGetFile", cfm_tb_custom_get_file },
	{ "InterfaceLib", "CustomPutFile", cfm_tb_custom_put_file },
	{ "InterfaceLib", "OpenDriver", cfm_tb_open_driver },
	{ "InterfaceLib", "CloseDriver", cfm_tb_close_driver },
	{ "InterfaceLib", "VInstall", cfm_tb_vinstall },
	{ "InterfaceLib", "VRemove", cfm_tb_vremove },
	{ "InterfaceLib", "SlotVInstall", cfm_tb_slot_vinstall },
	{ "InterfaceLib", "SlotVRemove", cfm_tb_slot_vremove },
	{ "InterfaceLib", "PtrZone", cfm_tb_ptr_zone },
	{ "InterfaceLib", "Rename", cfm_tb_rename },
	{ "InterfaceLib", "SetFLock", cfm_tb_set_flock },
	{ "InterfaceLib", "RstFLock", cfm_tb_rst_flock },
	/* the File Manager calls that Darling's Carbon does not export (cfm_classic_files.h) */
#define PB_BOTH_ENTRIES(n) { "InterfaceLib", #n "Sync", cfm_tb_##n##Sync }, { "InterfaceLib", #n "Async", cfm_tb_##n##Async },
#define PB_ASYNC_ENTRY(n) { "InterfaceLib", #n "Async", cfm_tb_##n##Async },
#define PB_PLAIN_ENTRY(n) { "InterfaceLib", #n, cfm_tb_##n },
#define FILE_ENTRY(n, fn) { "InterfaceLib", #n, fn },
	CFM_CLASSIC_PB_BOTH(PB_BOTH_ENTRIES)
	CFM_CLASSIC_PB_ASYNC(PB_ASYNC_ENTRY)
	CFM_CLASSIC_PB_PLAIN(PB_PLAIN_ENTRY)
	CFM_CLASSIC_FILE_CALLS(FILE_ENTRY)
	CFM_CLASSIC_DIR_CALLS(PB_PLAIN_ENTRY)
	CFM_CLASSIC_SPEC_CALLS(PB_PLAIN_ENTRY)
	PB_PLAIN_ENTRY(HSetVol)
	{ "InterfaceLib", "PBOpenAsync", cfm_tb_PBOpenAsync },
	{ "InterfaceLib", "SysEnvirons", cfm_tb_sys_environs },
	{ "InterfaceLib", "NGetTrapAddress", cfm_tb_n_get_trap_address },
	{ "InterfaceLib", "GetToolTrapAddress", cfm_tb_get_tool_trap_address },
	{ "InterfaceLib", "GetToolboxTrapAddress", cfm_tb_get_tool_trap_address },
	{ "InterfaceLib", "GetOSTrapAddress", cfm_tb_get_os_trap_address },
	{ "InterfaceLib", "SetToolTrapAddress", cfm_tb_set_tool_trap_address },
	{ "InterfaceLib", "SetOSTrapAddress", cfm_tb_set_os_trap_address },
	{ "InterfaceLib", "NSetTrapAddress", cfm_tb_n_set_trap_address },
	{ "InterfaceLib", "CalcVis", cfm_tb_calc_vis },
	{ "InterfaceLib", "CalcVisBehind", cfm_tb_calc_vis_behind },
	{ "InterfaceLib", "PaintOne", cfm_tb_paint_one },
	{ "InterfaceLib", "PaintBehind", cfm_tb_paint_behind },
	{ "InterfaceLib", "GetWMgrPort", cfm_tb_get_wmgr_port },
	{ "InterfaceLib", "GetCWMgrPort", cfm_tb_get_wmgr_port },  /* the port is a CGrafPort on a system with Color QuickDraw (classic_windows.c) */
	/* the debugger calls: no debugger is installed, so they return at once (GUESS C80, as DebugStr does) */
	{ "InterfaceLib", "SysBreak", nothing_to_do },
	{ "InterfaceLib", "SysBreakStr", nothing_to_do },
	{ "StdCLib", "_BreakPoint", nothing_to_do },  /* the debugger call of the C runtime: no debugger is installed, as for SysBreakStr */
	{ "InterfaceLib", "SysBreakFunc", nothing_to_do },
	{ "InterfaceLib", "MIDISignIn", cfm_tb_midi_sign_in },
	{ "InterfaceLib", "MIDIAddPort", cfm_tb_midi_add_port },
	{ "InterfaceLib", "MIDISignOut", cfm_tb_midi_nothing },
	{ "InterfaceLib", "MIDIRemovePort", cfm_tb_midi_nothing },
	{ "OTClientUtilLib", "InitOpenTransportPriv", cfm_tb_init_open_transport },
	{ "OTClientUtilLib", "CloseOpenTransportPriv", cfm_tb_close_open_transport },
	{ "OTClientUtilLib", "OTAllocMemPriv", cfm_tb_alloc_mem },
	{ "OTClientUtilLib", "OTExitPatchPriv", nothing_to_do },  /* the process ends with its endpoints (GUESS T22) */
	{ "OTClientLib", "OTOpenEndpointPriv", cfm_tb_open_endpoint },
	{ "OTClientLib", "OTCloseProviderPriv", cfm_tb_close_provider },
	{ "OTInetClientLib", "OTOpenInternetServicesPriv", cfm_tb_open_internet_services },
	/* package 1: Script Manager, Text Utilities (and their old names), Text Services Manager, Dictionary Manager */
#include "cfm_pkg1_rows.inc"
	/* package 2: AppleTalk and Ethernet, Slot Manager */
#include "cfm_pkg2_rows.inc"
	/* package 3: Power Manager, SCSI Manager, Data Access Manager, PPC Toolbox, Device Manager, Sound Driver */
#include "cfm_pkg3_rows.inc"
	/* package 4: File Manager, Desktop Manager, Resource Manager */
#include "cfm_pkg4_rows.inc"
	/* package 5: Memory Manager, virtual memory and caches, OS and Toolbox utilities, traps, Gestalt, Mixed Mode, Segment Loader, Code Fragment Manager */
#include "cfm_pkg5_rows.inc"
	/* package 6: Window, Dialog, Control, Menu, Event and Desk Managers, Component, Translation and Help Managers, QuickDraw, fonts, printing, cursors, Sound Manager and input, Apple events */
#include "cfm_pkg6_rows.inc"
#include "cfm_pkg7_rows.inc"
#include "cfm_lm_rows.inc"
#include "cfm_c_forms_rows.inc"
	{ "MixedMode", CFM_BRIDGE_CALL_68K, call_68k_direct },
	{ NEW_UPP_LIBRARY, "New<X>UPP", new_upp },
	{ DISPOSE_UPP_LIBRARY, "Dispose<X>UPP", nothing_to_do },
};

/* Whether name is prefix<X>UPP. */
static int is_upp_name(const char *name, const char *prefix)
{
	size_t len = strlen(name);
	size_t prefix_len = strlen(prefix);

	return len >= prefix_len + 4 && strncmp(name, prefix, prefix_len) == 0 && strcmp(name + len - 3, "UPP") == 0;
}

/* The library whose rows serve library: a manager that had a library of its own beside InterfaceLib, or a second name of a library */
static const char *row_library(const char *library)
{
	static const char *const names[][2] = {
		{ "ICAp;InternetConfigLib", "InternetConfigLib" }, { "InternetConfig", "InternetConfigLib" },
		{ "PowerMgrLib", "InterfaceLib" }, { "Translation", "InterfaceLib" },
	};

	for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
		if (strcmp(library, names[i][0]) == 0)
			return names[i][1];
	return library;
}

const struct cfm_bridge_routine *cfm_bridge_find(const char *library, const char *name)
{
	size_t i;
	const struct cfm_library_group *toolbox = cfm_library_group("CarbonLib"), *ot = cfm_library_group("OTClientLib");
	const struct cfm_library_group *quicktime = cfm_library_group("QuickTimeLib");
	const struct cfm_library_group *group;

	library = row_library(library);
	for (i = 0; i < sizeof routines / sizeof routines[0]; i++)
		if (strcmp(library, routines[i].library) == 0 && strcmp(name, routines[i].name) == 0)
			return &routines[i];
	/* the UPP constructors of the Toolbox libraries (the libraries whose images are CarbonLib's), of the Open Transport
	   libraries (NewOTNotifyUPP and the others, whose procedures Open Transport calls back) and of QuickTime. A constructor
	   that the images do not have is bridged too: its UPP is the thunk all the same. */
	group = (is_upp_name(name, "New") || is_upp_name(name, "Dispose")) ? cfm_library_group(library) : NULL;
	if (group != NULL && (group == toolbox || group == ot || group == quicktime))
		for (i = 0; i < sizeof routines / sizeof routines[0]; i++)
			if ((is_upp_name(name, "New") && strcmp(routines[i].library, NEW_UPP_LIBRARY) == 0)
				|| (is_upp_name(name, "Dispose") && strcmp(routines[i].library, DISPOSE_UPP_LIBRARY) == 0))
				return &routines[i];
	return NULL;
}

const char *cfm_bridge_call(const struct cfm_bridge_env *env, const struct cfm_bridge_routine *routine,
	const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	const char *message = routine->fn != NULL ? routine->fn(env, args, result) : cfm_trap_export_call(env, routine, args, result);
	uint8_t *the_port;

	if (message != NULL || env->the_port_at == NULL || *env->the_port_at == 0)
		return message;
	the_port = env->guest(env->ctx, *env->the_port_at, 4);
	if (the_port == NULL)
		return "thePort is no longer guest memory, after a bridged call";
	put32(the_port, cfm_records_guest(env->qd->the_port(env->qd->ctx)));
	return NULL;
}

#define ROUTINE_COUNT (sizeof routines / sizeof routines[0])

unsigned cfm_bridge_index(const struct cfm_bridge_routine *routine)
{
	size_t i;

	for (i = 0; i < ROUTINE_COUNT; i++)
		if (routine == &routines[i])
			return (unsigned)i;
	{
		unsigned i;

		for (i = 0; i < cfm_trap_export_count(); i++)
			if (cfm_trap_export_at(i) == routine)
				return (unsigned)ROUTINE_COUNT + cfm_adapter_count() + i;
	}
	return (unsigned)ROUTINE_COUNT + cfm_adapter_index(routine);
}

const struct cfm_bridge_routine *cfm_bridge_at(unsigned index)
{
	if (index < ROUTINE_COUNT)
		return &routines[index];
	if (index - ROUTINE_COUNT < cfm_adapter_count())
		return &cfm_adapter_at(index - (unsigned)ROUTINE_COUNT)->routine;
	return cfm_trap_export_at(index - (unsigned)ROUTINE_COUNT - cfm_adapter_count());
}
