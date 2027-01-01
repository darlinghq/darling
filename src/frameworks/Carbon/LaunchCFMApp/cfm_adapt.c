/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_adapt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfm_libmap.h"

struct callback_row {
	const char *name;
	uint32_t params;  /* bit i: parameter i takes a procedure pointer */
};

static const struct callback_row callbacks[] = {
#include "cfm_callbacks.inc"
};

enum {
#define CFM_ADAPT(library, name, param, flags) ADAPTER_##library##_##name,
#include "cfm_adapters.inc"
#undef CFM_ADAPT
	ADAPTER_COUNT
};

static const char *adapt(const struct cfm_bridge_env *env, unsigned index, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result);

#define CFM_ADAPT(library, name, param, flags) \
	_Static_assert((param) < CFM_BRIDGE_ARGS, "the procedure pointer of " #name " is in a register an adapter sees"); \
	static const char *adapt_##library##_##name(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], \
		uint32_t *result) \
	{ \
		return adapt(env, ADAPTER_##library##_##name, args, result); \
	}
#include "cfm_adapters.inc"
#undef CFM_ADAPT

static const struct cfm_adapter adapters[ADAPTER_COUNT] = {
#define CFM_ADAPT(library, name, param, flags) { { #library, #name, adapt_##library##_##name }, param, flags },
#include "cfm_adapters.inc"
#undef CFM_ADAPT
};

/* The message of a refusal, with the name of the function; the host reports it and ends the process */
static const char *refuse(const struct cfm_adapter *a, const char *what)
{
	static _Thread_local char message[200];

	snprintf(message, sizeof message, "%s: %s", a->routine.name, what);
	return message;
}

/* The call of adapters[index] with the vector in its parameter replaced by the thunk of that vector */
static const char *adapt(const struct cfm_bridge_env *env, unsigned index, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result)
{
	const struct cfm_adapter *a = &adapters[index];
	const struct cfm_library_group *group = cfm_library_group(a->routine.library);
	uint32_t call[CFM_INVOKE_ARGS], function, vector = args[a->param], thunk, inner;
	const uint8_t *descriptor;
	char what[80];

	if (env->upp == NULL || env->call == NULL || env->host == NULL || env->guest == NULL)
		return refuse(a, "this environment has no thunk pool, no way to call code or no host");
	if (group == NULL || !cfm_lookup_in_group(env->host, group, a->routine.name, &function))
		return refuse(a, "the Mach-O function cannot be found");
	if (a->flags == CFM_ADAPT_STORE_ADDRESS || vector == 0
		|| cfm_upp_is_thunk(env->upp, vector)  /* NULL, or a UPP that NewRoutineDescriptor made */
		|| (a->flags == CFM_ADAPT_SIGNAL_VALUES && (vector == 1 || vector == 0xFFFFFFFFu)))
		thunk = vector;
	else if ((descriptor = env->guest(env->ctx, vector, 24)) != NULL && (inner = cfm_upp_static_descriptor_vector(descriptor)) != 0
		&& env->guest(env->ctx, inner, 8) != NULL) {
		/* a routine descriptor that the program built as static data: the routine is the transition vector it holds */
		if (!cfm_upp_thunk(env->upp, inner, &thunk))
			return refuse(a, "no memory for the thunk of the procedure pointer");
	} else if (env->guest(env->ctx, vector, 8) == NULL) {
		snprintf(what, sizeof what, "parameter %u is not a transition vector in guest memory", a->param);
		return refuse(a, what);
	} else if (!cfm_upp_thunk(env->upp, vector, &thunk))
		return refuse(a, "no memory for the thunk of the procedure pointer");
	memcpy(call, args, sizeof call);
	call[a->param] = thunk;
	*result = env->call(env->ctx, function, call);
	return NULL;
}

unsigned cfm_adapter_count(void)
{
	return ADAPTER_COUNT;
}

const struct cfm_adapter *cfm_adapter_at(unsigned index)
{
	return index < ADAPTER_COUNT ? &adapters[index] : NULL;
}

unsigned cfm_adapter_index(const struct cfm_bridge_routine *routine)
{
	unsigned i;

	for (i = 0; i < ADAPTER_COUNT; i++)
		if (routine == &adapters[i].routine)
			return i;
	return ADAPTER_COUNT;
}

const struct cfm_adapter *cfm_adapter_find(const char *library, const char *name)
{
	size_t i;

	for (i = 0; i < ADAPTER_COUNT; i++)
		if (strcmp(library, adapters[i].routine.library) == 0 && strcmp(name, adapters[i].routine.name) == 0)
			return &adapters[i];
	return NULL;
}

static int row_cmp(const void *name, const void *row)
{
	return strcmp(name, ((const struct callback_row *)row)->name);
}

int cfm_unadapted_callback(const char *library, const char *name, unsigned *param)
{
	const struct callback_row *row = bsearch(name, callbacks, sizeof callbacks / sizeof callbacks[0], sizeof callbacks[0],
		row_cmp);
	const struct cfm_adapter *a = cfm_adapter_find(library, name);
	uint32_t left;
	unsigned i;

	if (row == NULL)
		return 0;
	left = row->params & ~(a != NULL ? 1u << a->param : 0);
	for (i = 0; i < 32 && left != 0; i++)
		if (left & (1u << i)) {
			*param = i;
			return 1;
		}
	return 0;
}

int cfm_callbacks_in_order(void)
{
	size_t i;

	for (i = 1; i < sizeof callbacks / sizeof callbacks[0]; i++)
		if (strcmp(callbacks[i - 1].name, callbacks[i].name) >= 0)
			return 0;
	return 1;
}
