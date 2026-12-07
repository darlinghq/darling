/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_toolbox.h"

#include <stdio.h>

#include "cfm_bridge.h"

/* The message of a refused call: the classic routine's name, then why */
static const char *refusal(const char *routine, const char *what, const char *name)
{
	static _Thread_local char message[200];

	snprintf(message, sizeof message, "%s: %s%s", routine, what, name);
	return message;
}

/* Runs Darling's Carbon routine called name with args (r3 to r8, the rest 0) and stores its r3 in *r3. NULL, or the
   reason the call could not be made: no way to reach Carbon, or no such routine. */
static const char *carbon(const struct cfm_bridge_env *env, const char *routine, const char *name,
	const uint32_t args[CFM_MM_REG_PARAMS], uint32_t *r3)
{
	uint32_t code;

	if (env->tb == NULL || env->tb->carbon == NULL || env->call == NULL)
		return refusal(routine, "this environment cannot call Darling's Carbon for ", name);
	if (!env->tb->carbon(env->tb->ctx, name, &code))
		return refusal(routine, "Darling's Carbon has no ", name);
	*r3 = env->call(env->ctx, code, args);
	return NULL;
}

/* A short is a whole word in a register (GUESS M2, M3, T1): only the low 16 bits are the value */
static uint32_t low16(uint32_t word)
{
	return word & 0xFFFFu;
}

/* ---- Menu Manager ---- */

/* EnableItem(theMenu, item), DisableItem(theMenu, item): EnableMenuItem and DisableMenuItem. Both take item 0 for
   the whole menu, as the classic calls do (Macintosh Toolbox Essentials, Menu Manager Reference), and every item
   number goes through as it is, above 31 too (GUESS T1, T2). */
static const char *set_item_enabled(const struct cfm_bridge_env *env, const uint32_t *args, const char *routine,
	const char *carbon_name)
{
	uint32_t a[CFM_MM_REG_PARAMS] = { args[0], low16(args[1]) };
	uint32_t ignored;

	return carbon(env, routine, carbon_name, a, &ignored);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_enable_item)
{
	(void)result;
	return set_item_enabled(env, args, "EnableItem", "EnableMenuItem");
}

CFM_TOOLBOX_ROUTINE(cfm_tb_disable_item)
{
	(void)result;
	return set_item_enabled(env, args, "DisableItem", "DisableMenuItem");
}

/* CheckItem(theMenu, item, checked): CheckMenuItem. A Boolean is a byte. */
CFM_TOOLBOX_ROUTINE(cfm_tb_check_item)
{
	uint32_t a[CFM_MM_REG_PARAMS] = { args[0], low16(args[1]), args[2] & 0xFFu };
	uint32_t ignored;

	(void)result;
	return carbon(env, "CheckItem", "CheckMenuItem", a, &ignored);
}

/* CountMItems(theMenu): CountMenuItems, the count as a short */
CFM_TOOLBOX_ROUTINE(cfm_tb_count_mitems)
{
	uint32_t a[CFM_MM_REG_PARAMS] = { args[0] };
	uint32_t count;
	const char *m = carbon(env, "CountMItems", "CountMenuItems", a, &count);

	if (m == NULL)
		*result = low16(count);
	return m;
}
