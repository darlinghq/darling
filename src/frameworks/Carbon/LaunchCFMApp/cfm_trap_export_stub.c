/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The exports of the classic traps (cfm_trap_export.h) for a build that has no generated list of traps: there are none. */
#include "cfm_trap_export.h"

const struct cfm_bridge_routine *cfm_trap_export_find(const char *name)
{
	(void)name;
	return NULL;
}

enum cfm_trap_class cfm_trap_signature(const char *name, char kinds[8])
{
	(void)name; (void)kinds;
	return CFM_TRAP_NONE;
}

unsigned cfm_trap_export_count(void)
{
	return 0;
}

const struct cfm_bridge_routine *cfm_trap_export_at(unsigned index)
{
	(void)index;
	return NULL;
}

const char *cfm_trap_export_call(const struct cfm_bridge_env *env, const struct cfm_bridge_routine *routine,
	const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	(void)env; (void)routine; (void)args; (void)result;
	return "no classic trap can be called: this build has no list of traps";
}
