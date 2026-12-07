/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_bridge.h"

#include <string.h>

/* InitGraf(globalPtr): fills the application's QuickDraw globals through the pointer to thePort (cfm_qd.h) */
static const char *init_graf(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	uint32_t the_port = args[0];
	uint8_t *block;

	(void)result;
	if (the_port < CFM_QD_BELOW_THEPORT || (block = env->guest(env->ctx, the_port - CFM_QD_BELOW_THEPORT,
		CFM_QD_SPAN)) == NULL)
		return "InitGraf: the pointer to thePort does not have the QuickDraw globals below it in guest memory";
	cfm_qd_init(block, env->qd);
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

static const struct cfm_bridge_routine routines[] = {
	{ "InterfaceLib", "InitGraf", init_graf },
	{ "InterfaceLib", "InitFonts", nothing_to_do },
	{ "InterfaceLib", "InitWindows", nothing_to_do },
	{ "InterfaceLib", "InitMenus", nothing_to_do },
	{ "InterfaceLib", "InitDialogs", nothing_to_do },
	{ "InterfaceLib", "InitCursor", init_cursor },
	{ "InterfaceLib", "MaxApplZone", nothing_to_do },
};

const struct cfm_bridge_routine *cfm_bridge_find(const char *library, const char *name)
{
	size_t i;

	for (i = 0; i < sizeof routines / sizeof routines[0]; i++)
		if (strcmp(library, routines[i].library) == 0 && strcmp(name, routines[i].name) == 0)
			return &routines[i];
	return NULL;
}

int cfm_bridge_has_library(const char *library)
{
	size_t i;

	for (i = 0; i < sizeof routines / sizeof routines[0]; i++)
		if (strcmp(library, routines[i].library) == 0)
			return 1;
	return 0;
}
