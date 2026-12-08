/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_bridge.h"
#include "cfm_toolbox.h"

#include <stdio.h>
#include <string.h>

#include "cfm_adapt.h"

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

	if (env->upp == NULL)
		return "NewRoutineDescriptor: this environment has no routine descriptor pool";
	st = cfm_new_routine_descriptor(env->upp, args[0], args[1], args[2] & 0xFFu, result);
	return st == CFM_MM_OK ? NULL : mm_refusal("NewRoutineDescriptor", st);
}

/* CallUniversalProc(proc, procInfo, ...): the parameters are r5 to r10 */
static const char *call_universal_proc(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS],
	uint32_t *result)
{
	enum cfm_mm_status st;

	if (env->upp == NULL || env->call == NULL)
		return "CallUniversalProc: this environment has no routine descriptor pool or no way to call code";
	st = cfm_call_universal(env->upp, env->call, env->ctx, args[0], args[1], args + 2, result);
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
	{ "CarbonLib", "SetPort", set_port },
	{ "CarbonLib", "SetGWorld", set_gworld },
	{ "CarbonLib", "SetPortWindowPort", set_port_window_port },
	{ "CarbonLib", "SetPortDialogPort", set_port_dialog_port },
	{ "InterfaceLib", "EnableItem", cfm_tb_enable_item },
	{ "InterfaceLib", "DisableItem", cfm_tb_disable_item },
	{ "InterfaceLib", "CheckItem", cfm_tb_check_item },
	{ "InterfaceLib", "CountMItems", cfm_tb_count_mitems },
	{ "InterfaceLib", "InvalRect", cfm_tb_inval_rect },
	{ "InterfaceLib", "ValidRect", cfm_tb_valid_rect },
	{ "InterfaceLib", "GetWTitle", cfm_tb_get_wtitle },
	{ "InterfaceLib", "UpdateDialog", cfm_tb_update_dialog },
	{ "AppearanceLib", "SetControlFontStyle", cfm_tb_set_control_font_style },
	{ "InterfaceLib", "GetVRefNum", cfm_tb_get_vrefnum },
	{ "InterfaceLib", "PBDTAddAPPLSync", cfm_tb_dt_add_appl },
	{ "InterfaceLib", "PBDTAddIconSync", cfm_tb_dt_add_icon },
	{ "InterfaceLib", "PBDTFlushSync", cfm_tb_dt_flush },
	{ "InterfaceLib", "PBDTCloseDown", cfm_tb_dt_close_down },
	{ "InterfaceLib", "OpenDeskAcc", cfm_tb_open_desk_acc },
	{ "InterfaceLib", "StandardGetFile", cfm_tb_standard_get_file },
	{ "InterfaceLib", "StandardPutFile", cfm_tb_standard_put_file },
	{ "InterfaceLib", "GetMCInfo", cfm_tb_get_mcinfo },
	{ "InterfaceLib", "SetMCInfo", nothing_to_do },  /* the menu color table does not exist (GUESS T7) */
	{ "InterfaceLib", "DisposeMCInfo", nothing_to_do },
	{ "InterfaceLib", "ApplicationZone", cfm_tb_application_zone },
	{ "InterfaceLib", "LMGetApplLimit", cfm_tb_get_appl_limit },
	{ "InterfaceLib", "LMGetCurApName", cfm_tb_get_cur_ap_name },
	{ "InterfaceLib", "GetDefFontSize", cfm_tb_get_def_font_size },
	{ "InterfaceLib", "MeasureText", cfm_tb_measure_text },
	{ "InterfaceLib", "SystemTask", nothing_to_do },  /* no desk accessories (GUESS T5) */
	{ "InterfaceLib", "SystemClick", nothing_to_do },
	{ "InterfaceLib", "CloseDeskAcc", nothing_to_do },
	{ "InterfaceLib", "SystemEdit", cfm_tb_system_edit },
	{ "InterfaceLib", "Delay", cfm_tb_delay },
	{ "InterfaceLib", "GetScrap", cfm_tb_get_scrap },
	{ "InterfaceLib", "PutScrap", cfm_tb_put_scrap },
	{ "InterfaceLib", "ZeroScrap", cfm_tb_zero_scrap },
	{ "OTClientUtilLib", "InitOpenTransportPriv", cfm_tb_init_open_transport },
	{ "OTClientUtilLib", "CloseOpenTransportPriv", cfm_tb_close_open_transport },
	{ "OTClientUtilLib", "OTAllocMemPriv", cfm_tb_alloc_mem },
	{ "OTClientUtilLib", "OTExitPatchPriv", nothing_to_do },  /* the process ends with its endpoints (GUESS T22) */
	{ "OTClientLib", "OTOpenEndpointPriv", cfm_tb_open_endpoint },
	{ "OTClientLib", "OTCloseProviderPriv", cfm_tb_close_provider },
	{ "InterfaceLib", "SysBeep", nothing_to_do },  /* silent until CarbonSound has a ppc slice (GUESS T12) */
};

const struct cfm_bridge_routine *cfm_bridge_find(const char *library, const char *name)
{
	size_t i;

	for (i = 0; i < sizeof routines / sizeof routines[0]; i++)
		if (strcmp(library, routines[i].library) == 0 && strcmp(name, routines[i].name) == 0)
			return &routines[i];
	return NULL;
}

const char *cfm_bridge_call(const struct cfm_bridge_env *env, const struct cfm_bridge_routine *routine,
	const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	const char *message = routine->fn(env, args, result);
	uint8_t *the_port;

	if (message != NULL || env->the_port_at == NULL || *env->the_port_at == 0)
		return message;
	the_port = env->guest(env->ctx, *env->the_port_at, 4);
	if (the_port == NULL)
		return "thePort is no longer guest memory, after a bridged call";
	put32(the_port, env->qd->the_port(env->qd->ctx));
	return NULL;
}

#define ROUTINE_COUNT (sizeof routines / sizeof routines[0])

unsigned cfm_bridge_index(const struct cfm_bridge_routine *routine)
{
	size_t i;

	for (i = 0; i < ROUTINE_COUNT; i++)
		if (routine == &routines[i])
			return (unsigned)i;
	return (unsigned)ROUTINE_COUNT + cfm_adapter_index(routine);
}

const struct cfm_bridge_routine *cfm_bridge_at(unsigned index)
{
	if (index < ROUTINE_COUNT)
		return &routines[index];
	return index - ROUTINE_COUNT < cfm_adapter_count() ? &cfm_adapter_at(index - (unsigned)ROUTINE_COUNT)->routine : NULL;
}
