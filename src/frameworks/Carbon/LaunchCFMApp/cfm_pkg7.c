/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 7: the Display Manager calls that Carbon does not have. The rest of the Display Manager is Darling's
   (QD/src/QDDisplayManager.c), which the toolbox group resolves by name; the state of the configuration and the notification
   procedures are there, so suspension goes to it (_DMConfigureSuspension).

   Sources: the Display Manager Reference (Carbon; notification messages kDMNotifySuspendConfigure and
   kDMNotifyResumeConfigure, the displayState argument), Displays.h of the Universal Interfaces (DMGetDisplayMgrA5World).
   Choices they leave open are rows of cfm_pkg7_GUESS.tsv (K7-n). */
#include "cfm_pkg7.h"

#include <string.h>

/* DMSuspendConfigure(displayState, reserved) and DMResumeConfigure(displayState, reserved) (K7-1) */
static const char *suspension(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result, uint32_t resume)
{
	uint32_t code, call_args[CFM_BRIDGE_ARGS] = { args[0], resume };

	if (env->tb == NULL || env->tb->carbon == NULL || env->call == NULL ||
		!env->tb->carbon(env->tb->ctx, "_DMConfigureSuspension", &code))
		return "a Display Manager call cannot reach Darling's Carbon";
	/* the OSErr, sign-extended */
	*result = (uint32_t)(int32_t)(int16_t)env->call(env->ctx, code, call_args);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_dm_suspend_configure)
{
	return suspension(env, args, result, 0);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_dm_resume_configure)
{
	return suspension(env, args, result, 1);
}

/* DMGetDisplayMgrA5World(dmA5): the Display Manager has no A5 world (K7-2) */
CFM_TOOLBOX_ROUTINE(cfm_tb_dm_get_a5_world)
{
	uint8_t *out = args[0] != 0 && env->guest != NULL ? env->guest(env->ctx, args[0], 4) : NULL;

	if (out == NULL) {
		*result = (uint32_t)(int32_t)-50;  /* paramErr */
		return NULL;
	}
	memset(out, 0, 4);
	*result = 0;
	return NULL;
}
