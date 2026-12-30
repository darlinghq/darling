/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 4: File Manager, Desktop Manager, Resource Manager.
   Bridge routines (CFM_TOOLBOX_ROUTINE, declared in cfm_pkg4.h, listed in cfm_pkg4_rows.inc). The parameter block calls that go to
   the classic layer (PBEject, PBMountVol, PBOffLine and their forms, OpenRFPerm) are in cfm_classic_files.c; the Desktop Manager,
   file sharing and volume mounting calls run Darling's Carbon (CarbonCore FileManagerHFS), and the Async forms add the completion
   routine, which is a PowerPC procedure that Carbon cannot call.
   Sources: Inside Macintosh: Files (File Manager and Desktop Manager chapters: completion routines, FInitQueue, AddDrive,
   GetAppParms in "Introduction to File Management"); Inside Macintosh: More Macintosh Toolbox (Resource Manager: InitResources,
   RsrcZoneInit, OpenRFPerm); multiversal (MIT) Finder.yaml, FileMgr.yaml, ResourceMgr.yaml for signatures; the Resource
   Manager Reference for GetNextFOND (implemented in CarbonCore). Choices: cfm_pkg4_GUESS.tsv. */
#include "cfm_pkg4.h"
#include "classic_appfiles.h"

#include <string.h>

enum { PB_COMPLETION = 12, PB_RESULT = 16, PB_HEADER = 24, IN_PROGRESS = 1, PARAM_ERR = -50 };

static void put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v >> 8);
	p[1] = (uint8_t)v;
}

static void put32(uint8_t *p, uint32_t v)
{
	put16(p, (uint16_t)(v >> 16));
	put16(p + 2, (uint16_t)v);
}

static uint32_t get32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint8_t *guest_bytes(const struct cfm_bridge_env *env, uint32_t address, uint32_t length)
{
	return address != 0 && env->guest != NULL ? env->guest(env->ctx, address, length) : NULL;
}

/* Darling's Carbon routine name, with up to one argument */
static const char *carbon(const struct cfm_bridge_env *env, const char *name, uint32_t a0, uint32_t *r3)
{
	uint32_t code, args[CFM_INVOKE_ARGS] = { a0 };

	if (env->tb == NULL || env->tb->carbon == NULL || env->call == NULL || !env->tb->carbon(env->tb->ctx, name, &code))
		return "package 4: this environment cannot call Darling's Carbon";
	*r3 = env->call(env->ctx, code, args);
	return NULL;
}

/* PBxxxSync(paramBlock) of a call that is Carbon's */
static const char *pb_sync(const struct cfm_bridge_env *env, const uint32_t *args, uint32_t *result, const char *name)
{
	uint32_t r3 = 0;
	const char *why;

	if (guest_bytes(env, args[0], PB_HEADER) == NULL) {
		*result = (uint32_t)(int32_t)PARAM_ERR;
		return NULL;
	}
	if ((why = carbon(env, name, args[0], &r3)) != NULL)
		return why;
	*result = (uint32_t)(int32_t)(int16_t)r3;
	return NULL;
}

/* PBxxxAsync(paramBlock): Darling queues nothing, so the call is made at once: ioResult is inProgress while it runs and then holds
   the result, and the completion routine (ioCompletion), if there is one, runs before the call returns with the block as its
   parameter (Inside Macintosh: Files, "Using the File Manager") */
static const char *pb_async(const struct cfm_bridge_env *env, const uint32_t *args, uint32_t *result, const char *routine,
	const char *name)
{
	uint8_t *pb = guest_bytes(env, args[0], PB_HEADER);
	uint32_t proc, a[CFM_INVOKE_ARGS] = { args[0] };
	const char *why;

	if (pb == NULL) {
		*result = (uint32_t)(int32_t)PARAM_ERR;
		return NULL;
	}
	proc = get32(pb + PB_COMPLETION);
	put16(pb + PB_RESULT, IN_PROGRESS);
	if ((why = pb_sync(env, args, result, name)) != NULL)
		return why;
	put16(pb + PB_RESULT, (uint16_t)*result);
	if (proc == 0)
		return NULL;
	if ((why = cfm_tb_upp_to_thunk(env, routine, &proc)) != NULL)
		return why;
	env->call(env->ctx, proc, a);
	return NULL;
}

#define SYNC(fn, routine, name) CFM_TOOLBOX_ROUTINE(fn) { return pb_sync(env, args, result, name); }
#define ASYNC(fn, routine, name) CFM_TOOLBOX_ROUTINE(fn) { return pb_async(env, args, result, routine, name); }

ASYNC(cfm_tb_PBDTAddAPPLAsync, "PBDTAddAPPLAsync", "PBDTAddAPPLSync")
ASYNC(cfm_tb_PBDTAddIconAsync, "PBDTAddIconAsync", "PBDTAddIconSync")
ASYNC(cfm_tb_PBDTDeleteAsync, "PBDTDeleteAsync", "PBDTDeleteSync")
ASYNC(cfm_tb_PBDTFlushAsync, "PBDTFlushAsync", "PBDTFlushSync")
ASYNC(cfm_tb_PBDTGetAPPLAsync, "PBDTGetAPPLAsync", "PBDTGetAPPLSync")
ASYNC(cfm_tb_PBDTGetCommentAsync, "PBDTGetCommentAsync", "PBDTGetCommentSync")
ASYNC(cfm_tb_PBDTGetIconAsync, "PBDTGetIconAsync", "PBDTGetIconSync")
ASYNC(cfm_tb_PBDTGetIconInfoAsync, "PBDTGetIconInfoAsync", "PBDTGetIconInfoSync")
ASYNC(cfm_tb_PBDTGetInfoAsync, "PBDTGetInfoAsync", "PBDTGetInfoSync")
ASYNC(cfm_tb_PBDTRemoveAPPLAsync, "PBDTRemoveAPPLAsync", "PBDTRemoveAPPLSync")
ASYNC(cfm_tb_PBDTRemoveCommentAsync, "PBDTRemoveCommentAsync", "PBDTRemoveCommentSync")
ASYNC(cfm_tb_PBDTResetAsync, "PBDTResetAsync", "PBDTResetSync")
ASYNC(cfm_tb_PBDTSetCommentAsync, "PBDTSetCommentAsync", "PBDTSetCommentSync")
ASYNC(cfm_tb_PBDTCloseDownAsync, "PBDTCloseDownAsync", "PBDTCloseDown")
ASYNC(cfm_tb_PBDTGetPathAsync, "PBDTGetPathAsync", "PBDTGetPath")
SYNC(cfm_tb_PBDTGetPathSync, "PBDTGetPathSync", "PBDTGetPath")
ASYNC(cfm_tb_PBDTOpenInformAsync, "PBDTOpenInformAsync", "PBDTOpenInform")
SYNC(cfm_tb_PBDTOpenInformSync, "PBDTOpenInformSync", "PBDTOpenInform")
ASYNC(cfm_tb_PBGetForeignPrivsAsync, "PBGetForeignPrivsAsync", "PBGetForeignPrivsSync")
ASYNC(cfm_tb_PBSetForeignPrivsAsync, "PBSetForeignPrivsAsync", "PBSetForeignPrivsSync")
ASYNC(cfm_tb_PBGetUGEntryAsync, "PBGetUGEntryAsync", "PBGetUGEntrySync")
ASYNC(cfm_tb_PBHGetLogInInfoAsync, "PBHGetLogInInfoAsync", "PBHGetLogInInfoSync")
ASYNC(cfm_tb_PBShareAsync, "PBShareAsync", "PBShareSync")
ASYNC(cfm_tb_PBUnShareAsync, "PBUnShareAsync", "PBUnshareSync")
ASYNC(cfm_tb_PBVolumeMountAsync, "PBVolumeMountAsync", "PBVolumeMount")
ASYNC(cfm_tb_PBGetVolMountInfoAsync, "PBGetVolMountInfoAsync", "PBGetVolMountInfo")
ASYNC(cfm_tb_PBGetVolMountInfoSizeAsync, "PBGetVolMountInfoSizeAsync", "PBGetVolMountInfoSize")
SYNC(cfm_tb_PBUnShareSync, "PBUnShareSync", "PBUnshareSync")
SYNC(cfm_tb_PBVolumeMountSync, "PBVolumeMountSync", "PBVolumeMount")
SYNC(cfm_tb_PBGetVolMountInfoSync, "PBGetVolMountInfoSync", "PBGetVolMountInfo")
SYNC(cfm_tb_PBGetVolMountInfoSizeSync, "PBGetVolMountInfoSizeSync", "PBGetVolMountInfoSize")

/* InitResources(): the System resource file's reference number. RsrcZoneInit does nothing. The system has done both already. */
CFM_TOOLBOX_ROUTINE(cfm_tb_init_resources)
{
	uint32_t r3 = 0, ignored;
	const char *why;

	(void)args;
	if ((why = carbon(env, "LMSetResErr", 0, &ignored)) != NULL
		|| (why = carbon(env, "LMGetSysMap", 0, &r3)) != NULL)
		return why;
	*result = (uint32_t)(int32_t)(int16_t)r3;
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_rsrc_zone_init)
{
	uint32_t ignored;

	(void)args; (void)result;
	return carbon(env, "LMSetResErr", 0, &ignored);
}

/* GetAppParms(VAR apName: Str255; VAR apRefNum: INTEGER; VAR apParam: Handle): the application's name, the resource file that is
   current (K4-3) and a handle to the Finder information of the files the program was opened with (classic_appfiles.h), made once */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_app_parms)
{
	static uint32_t parameters;
	uint8_t *name_out, *ref_out, *handle_out;
	const uint8_t *name = NULL;
	uint32_t name_at = 0, refnum = 0;
	const char *why;

	(void)result;
	if (env->tb != NULL && env->tb->application_name != NULL)
		name_at = env->tb->application_name(env->tb->ctx);
	if (name_at != 0)
		name = guest_bytes(env, name_at, 32);
	name_out = guest_bytes(env, args[0], name != NULL ? 1u + (name[0] > 31 ? 31u : name[0]) : 1u);
	ref_out = guest_bytes(env, args[1], 2);
	handle_out = guest_bytes(env, args[2], 4);
	if (name_out != NULL) {
		name_out[0] = name != NULL ? (uint8_t)(name[0] > 31 ? 31 : name[0]) : 0;
		if (name != NULL)
			memcpy(name_out + 1, name + 1, name_out[0]);
	}
	if (ref_out != NULL) {
		if ((why = carbon(env, "CurResFile", 0, &refnum)) != NULL)
			return why;
		put16(ref_out, (uint16_t)refnum);
	}
	if (handle_out != NULL) {
		if (parameters == 0) {
			uint32_t length;
			const uint8_t *info = classic_appfiles(env->host, &length);
			uint8_t *master, *block;

			if ((why = carbon(env, "NewHandleClear", length, &parameters)) != NULL)
				return why;
			master = guest_bytes(env, parameters, 4);
			block = master != NULL ? guest_bytes(env, ((uint32_t)master[0] << 24) | ((uint32_t)master[1] << 16)
				| ((uint32_t)master[2] << 8) | master[3], length) : NULL;
			if (block != NULL)
				memcpy(block, info, length);
		}
		put32(handle_out, parameters);
	}
	return NULL;
}

/* FInitQueue(): clears the queued File Manager calls, of which there are none */
CFM_TOOLBOX_ROUTINE(cfm_tb_finit_queue)
{
	(void)env; (void)args; (void)result;
	return NULL;
}

/* AddDrive(drvrRefNum, drvNum, qEl): adds nothing (K4-4) */
CFM_TOOLBOX_ROUTINE(cfm_tb_add_drive)
{
	(void)env; (void)args; (void)result;
	return NULL;
}
