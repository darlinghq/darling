/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See cfm_classic_files.h. A guest address is a host address in this process; env->guest only says whether it is guest memory. */
#include <string.h>

#include "cfm_bridge.h"
#include "cfm_classic_files.h"
#include "classic_be.h"
#include "classic_files.h"
#include "classic_toolbox.h"

enum {
	PB_COMPLETION = 12, PB_RESULT = 16, PB_NAMEPTR = 18, PB_VREFNUM = 22, PB_REFNUM = 24, PB_WDPROCID = 28, PB_WDVREFNUM = 32, PB_REQCOUNT = 36,
	PB_ACTCOUNT = 40, PB_WDDIRID = 48, PB_VALBLKSIZ = 48, PB_VFRBLK = 62,
	PB_HEADER = 24,        /* qLink to ioVRefNum, which every parameter block starts with */
	PB_LOCAL = 128,        /* room for the longest block that a high-level call makes */
	IN_PROGRESS = 1,
};

/* PBxxxSync(paramBlock) */
static const char *pb_sync(const struct cfm_bridge_env *env, const uint32_t *args, uint32_t *result, int16_t (*call)(void *))
{
	uint8_t *pb = args[0] != 0 && env->guest != NULL ? env->guest(env->ctx, args[0], PB_HEADER) : NULL;

	*result = (uint32_t)(int32_t)(pb != NULL ? call(pb) : CLASSIC_TB_PARAMERR);
	return NULL;
}

/* PBxxxAsync(paramBlock): Darling's File Manager queues nothing, so the call is made at once. ioResult is inProgress while it runs and then
   holds the result, and the completion routine (ioCompletion), if there is one, runs before the call returns, with the block as its
   parameter (Inside Macintosh: Files, "Using the File Manager"). begin answers the block, NULL for one that is not in guest memory, and
   keeps the completion routine; finish sets the result and runs that routine */
static uint8_t *async_begin(const struct cfm_bridge_env *env, const uint32_t *args, uint32_t *result, uint32_t *proc)
{
	uint8_t *pb = args[0] != 0 && env->guest != NULL ? env->guest(env->ctx, args[0], PB_HEADER) : NULL;

	if (pb == NULL) {
		*result = (uint32_t)(int32_t)CLASSIC_TB_PARAMERR;
		return NULL;
	}
	*proc = classic_get32(pb + PB_COMPLETION);
	classic_put16(pb + PB_RESULT, IN_PROGRESS);
	return pb;
}

static const char *async_finish(const struct cfm_bridge_env *env, const uint32_t *args, uint32_t *result, const char *routine,
	uint8_t *pb, uint32_t proc, int16_t err)
{
	uint32_t a[CFM_INVOKE_ARGS] = { args[0] };
	const char *why;

	classic_put16(pb + PB_RESULT, (uint16_t)err);
	*result = (uint32_t)(int32_t)err;
	if (proc == 0)
		return NULL;
	if ((why = cfm_tb_upp_to_thunk(env, routine, &proc)) != NULL)
		return why;
	env->call(env->ctx, proc, a);
	return NULL;
}

#define PB_SYNC(name) \
	CFM_TOOLBOX_ROUTINE(cfm_tb_##name##Sync) { return pb_sync(env, args, result, classic_##name##Sync); }
#define PB_ASYNC(name) \
	CFM_TOOLBOX_ROUTINE(cfm_tb_##name##Async) \
	{ \
		uint32_t proc; \
		uint8_t *pb = async_begin(env, args, result, &proc); \
		return pb == NULL ? NULL : async_finish(env, args, result, #name "Async", pb, proc, classic_##name##Sync(pb)); \
	}
#define PB_PLAIN(name) \
	CFM_TOOLBOX_ROUTINE(cfm_tb_##name) { return pb_sync(env, args, result, classic_##name); }
#define PB_BOTH(name) PB_SYNC(name) PB_ASYNC(name)
/* a call with no Sync or Async name of its own: the Sync one is the call, the Async one adds the completion routine */
#define PB_FORMS(name) \
	CFM_TOOLBOX_ROUTINE(cfm_tb_##name##Sync) { return pb_sync(env, args, result, classic_##name); } \
	CFM_TOOLBOX_ROUTINE(cfm_tb_##name##Async) \
	{ \
		uint32_t proc; \
		uint8_t *pb = async_begin(env, args, result, &proc); \
		return pb == NULL ? NULL : async_finish(env, args, result, #name "Async", pb, proc, classic_##name(pb)); \
	}

/* PBOpenAsync: a name that starts with a period is a driver's, and there is no driver to open (classic_tb_open_driver,
   Inside Macintosh: Devices); any other name is a file */
static int16_t open_file_or_driver(const struct cfm_bridge_env *env, uint32_t address, uint8_t *pb)
{
	uint32_t name = classic_get32(pb + PB_NAMEPTR);
	const uint8_t *n = name != 0 ? env->guest(env->ctx, name, 2) : NULL;
	struct classic_tb_env ce;
	int32_t err = 0;

	if (n == NULL || n[0] == 0 || n[1] != '.' || env->classic == NULL)
		return classic_PBOpenSync(pb);
	cfm_tb_classic_env(env, &ce);
	if (classic_tb_open_driver(env->classic, &ce, name, address + PB_REFNUM, &err) != NULL)
		err = CLASSIC_TB_PARAMERR;
	return (int16_t)err;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_PBOpenAsync)
{
	uint32_t proc;
	uint8_t *pb = async_begin(env, args, result, &proc);

	return pb == NULL ? NULL : async_finish(env, args, result, "PBOpenAsync", pb, proc, open_file_or_driver(env, args[0], pb));
}

CFM_CLASSIC_PB_BOTH(PB_BOTH)
CFM_CLASSIC_PB_ASYNC(PB_ASYNC)
CFM_CLASSIC_PB_PLAIN(PB_PLAIN)
CFM_CLASSIC_PB_FORMS(PB_FORMS)

/* ---- the high-level calls: each makes the parameter block of the low-level call that it is ---- */

/* The host address of the length bytes of a VAR parameter, NULL if they are not guest memory */
static uint8_t *var_parameter(const struct cfm_bridge_env *env, uint32_t address, uint32_t length)
{
	return address != 0 && env->guest != NULL ? env->guest(env->ctx, address, length) : NULL;
}

static void os_result(uint32_t *result, int32_t err)
{
	*result = (uint32_t)err;
}

/* OpenRF(fileName, vRefNum, VAR refNum) and OpenDF: the resource or data fork, with the permission fsCurPerm (0) */
static const char *open_fork(const struct cfm_bridge_env *env, const uint32_t *args, uint32_t *result, int16_t (*call)(void *))
{
	uint8_t pb[PB_LOCAL] = { 0 }, *ref = var_parameter(env, args[2], 2);
	int16_t err;

	if (ref == NULL) {
		os_result(result, CLASSIC_TB_PARAMERR);
		return NULL;
	}
	classic_put32(pb + PB_NAMEPTR, args[0]);
	classic_put16(pb + PB_VREFNUM, (uint16_t)args[1]);
	if ((err = call(pb)) == 0)
		classic_put16(ref, classic_get16(pb + PB_REFNUM));
	os_result(result, err);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_open_rf) { return open_fork(env, args, result, classic_PBOpenRFSync); }
CFM_TOOLBOX_ROUTINE(cfm_tb_open_df) { return open_fork(env, args, result, classic_PBOpenDFSync); }

/* GetVInfo(drvNum, volName, VAR vRefNum, VAR freeBytes): PBGetVInfo of the drive (0: the default volume) */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_vinfo)
{
	uint8_t pb[PB_LOCAL] = { 0 }, *vref = var_parameter(env, args[2], 2), *free_bytes = var_parameter(env, args[3], 4);
	int16_t err;

	if (vref == NULL || free_bytes == NULL) {
		os_result(result, CLASSIC_TB_PARAMERR);
		return NULL;
	}
	classic_put32(pb + PB_NAMEPTR, args[1]);
	classic_put16(pb + PB_VREFNUM, (uint16_t)args[0]);
	if ((err = classic_PBGetVInfoSync(pb)) == 0) {
		classic_put16(vref, classic_get16(pb + PB_VREFNUM));
		classic_put32(free_bytes, (uint32_t)classic_get16(pb + PB_VFRBLK) * classic_get32(pb + PB_VALBLKSIZ));
	}
	os_result(result, err);
	return NULL;
}

/* GetWDInfo(wdRefNum, VAR vRefNum, VAR dirID, VAR procID) */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_wd_info_fields)
{
	uint8_t pb[PB_LOCAL] = { 0 }, *vref = var_parameter(env, args[1], 2), *dir = var_parameter(env, args[2], 4),
		*proc = var_parameter(env, args[3], 4);
	int16_t err;

	if (vref == NULL || dir == NULL || proc == NULL) {
		os_result(result, CLASSIC_TB_PARAMERR);
		return NULL;
	}
	classic_put16(pb + PB_VREFNUM, (uint16_t)args[0]);
	if ((err = classic_PBGetWDInfoSync(pb)) == 0) {
		classic_put16(vref, classic_get16(pb + PB_WDVREFNUM));
		classic_put32(dir, classic_get32(pb + PB_WDDIRID));
		classic_put32(proc, classic_get32(pb + PB_WDPROCID));
	}
	os_result(result, err);
	return NULL;
}

/* AllocContig(refNum, VAR count): count is the number of bytes asked for, and then the number allocated */
CFM_TOOLBOX_ROUTINE(cfm_tb_alloc_contig)
{
	uint8_t pb[PB_LOCAL] = { 0 }, *count = var_parameter(env, args[1], 4);
	int16_t err;

	if (count == NULL) {
		os_result(result, CLASSIC_TB_PARAMERR);
		return NULL;
	}
	classic_put16(pb + PB_REFNUM, (uint16_t)args[0]);
	classic_put32(pb + PB_REQCOUNT, classic_get32(count));
	err = classic_PBAllocContigSync(pb);
	classic_put32(count, classic_get32(pb + PB_ACTCOUNT));
	os_result(result, err);
	return NULL;
}

/* UnmountVol(volName, vRefNum) and Eject(volName, vRefNum), which also ejects the media: PBUnmountVol ejects a disk image */
CFM_TOOLBOX_ROUTINE(cfm_tb_unmount_vol)
{
	uint8_t pb[PB_LOCAL] = { 0 };

	(void)env;
	classic_put32(pb + PB_NAMEPTR, args[0]);
	classic_put16(pb + PB_VREFNUM, (uint16_t)args[1]);
	os_result(result, classic_PBEject(pb));
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_eject) { return cfm_tb_unmount_vol(env, args, result); }

/* OpenRFPerm(fileName, vRefNum, permission): a reference number, -1 with ResError set on failure (Inside Macintosh: More Macintosh Toolbox,
   Resource Manager) */
CFM_TOOLBOX_ROUTINE(cfm_tb_open_rf_perm)
{
	const uint8_t *name = var_parameter(env, args[0], 1);

	if (name != NULL && var_parameter(env, args[0], 1u + name[0]) == NULL)
		name = NULL;
	*result = (uint32_t)(int32_t)classic_OpenRFPerm(name, (int16_t)args[1], (uint8_t)args[2]);
	return NULL;
}

/* Darling's Carbon function of that name. A guest address is a host address in this process. */
static const char *carbon_call(const struct cfm_bridge_env *env, const char *name, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	struct classic_tb_env ce;

	cfm_tb_classic_env(env, &ce);
	return ce.carbon(ce.ctx, name, args, result) ? NULL : "Darling's Carbon has no such File Manager or Resource Manager call";
}

/* The volume and the directory in place of a working directory reference number: the directory of the working directory is taken when the call
   gives none (Inside Macintosh: Files, "Working Directories" and "Specifying a Volume"). A number that is not an open working directory
   is left as it is, and Carbon answers nsvErr to it. */
static int working_directory(uint32_t *vref, uint32_t *dir)
{
	int16_t volume;
	int32_t directory, proc;

	if (!classic_tb_is_wd_ref((int16_t)*vref) || !classic_tb_wd_lookup(classic_tb_process(), (int16_t)*vref, &volume, &directory, &proc))
		return 0;
	*vref = (uint32_t)(int32_t)volume;
	if (*dir == 0)
		*dir = (uint32_t)directory;
	return 1;
}

/* name(vRefNum, dirID, ...), or with other parameters before these two */
static const char *directory_call(const struct cfm_bridge_env *env, const char *name, const uint32_t *args, unsigned first, uint32_t *result)
{
	uint32_t a[CFM_BRIDGE_ARGS];

	memcpy(a, args, sizeof a);
	working_directory(&a[first], &a[first + 1]);
	return carbon_call(env, name, a, result);
}

/* name(spec, ...): a program makes such a specification from the vRefNum and the name of a Standard File reply */
static const char *spec_call(const struct cfm_bridge_env *env, const char *name, const uint32_t *args, uint32_t *result)
{
	enum { SPEC_VREFNUM = 0, SPEC_PARID = 2, SPEC_SIZE = 70 };
	uint32_t a[CFM_BRIDGE_ARGS], vref, dir;
	const uint8_t *spec = var_parameter(env, args[0], SPEC_SIZE);
	struct classic_tb_env ce;
	uint8_t *copy;

	memcpy(a, args, sizeof a);
	if (spec != NULL) {
		vref = classic_get16(spec + SPEC_VREFNUM);
		dir = classic_get32(spec + SPEC_PARID);
		if (working_directory(&vref, &dir)) {
			cfm_tb_classic_env(env, &ce);
			a[0] = ce.scratch(ce.ctx, SPEC_SIZE);
			if ((copy = var_parameter(env, a[0], SPEC_SIZE)) == NULL)
				return "there is no guest memory for a file specification";
			memcpy(copy, spec, SPEC_SIZE);
			classic_put16(copy + SPEC_VREFNUM, (uint16_t)vref);
			classic_put32(copy + SPEC_PARID, dir);
		}
	}
	return carbon_call(env, name, a, result);
}

#define DIR_CALL(name) CFM_TOOLBOX_ROUTINE(cfm_tb_##name) { return directory_call(env, #name, args, 0, result); }
#define SPEC_CALL(name) CFM_TOOLBOX_ROUTINE(cfm_tb_##name) { return spec_call(env, #name, args, result); }
CFM_CLASSIC_DIR_CALLS(DIR_CALL)
CFM_CLASSIC_SPEC_CALLS(SPEC_CALL)
/* HSetVol(volName, vRefNum, dirID) */
CFM_TOOLBOX_ROUTINE(cfm_tb_HSetVol) { return directory_call(env, "HSetVol", args, 1, result); }
