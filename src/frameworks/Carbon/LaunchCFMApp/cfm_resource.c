/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_resource.h"

#include <stdint.h>
#include <stdio.h>

/* The records of CoreServices/FileManager.h as the 32-bit guest lays them out: an FSRef is 80 opaque bytes, an HFSUniStr255 a
   length and 255 UTF-16 units (no padding either way) */
struct rm_fsref { uint8_t hidden[80]; };
struct rm_forkname { uint16_t length; uint16_t unicode[255]; };

enum { RM_FNFERR = -43, RM_EOFERR = -39, RM_FSRDPERM = 1, RM_FSRDWRPERM = 3, RM_FILE_NOT_OPENED = -1 };  /* MacErrors.h, Files.h, Resources.h */

enum { PATH_MAKE_REF, OPEN_RES_FILE, GET_DATA_FORK_NAME, OPEN_RESOURCE_FILE, USE_RES_FILE, RES_ERROR, ROUTINE_COUNT };

static const char *const names[ROUTINE_COUNT] = {
	[PATH_MAKE_REF] = "FSPathMakeRef",
	[OPEN_RES_FILE] = "FSOpenResFile",
	[GET_DATA_FORK_NAME] = "FSGetDataForkName",
	[OPEN_RESOURCE_FILE] = "FSOpenResourceFile",
	[USE_RES_FILE] = "UseResFile",
	[RES_ERROR] = "ResError",
};

static enum cfm_resfork_status rm_error(int16_t e, char *err, size_t cap)
{
	if (e == RM_EOFERR)
		return CFM_RESFORK_NONE;
	snprintf(err, cap, "the Resource Manager says error %d", e);
	return CFM_RESFORK_FAILED;
}

enum cfm_resfork_status cfm_rm_open(cfm_rm_find find, void *ctx, const char *path, int data_fork, char *err, size_t cap)
{
	cfm_rm_fn fn[ROUTINE_COUNT];
	struct rm_fsref ref;
	struct rm_forkname fork;
	int32_t status;
	int16_t refnum = RM_FILE_NOT_OPENED, e;
	int i;

	for (i = 0; i < ROUTINE_COUNT; i++) {
		fn[i] = find(ctx, names[i]);
		if (fn[i] == NULL) {
			snprintf(err, cap, "%s is not in CarbonCore", names[i]);
			return CFM_RESFORK_FAILED;
		}
	}
	status = ((int32_t (*)(const uint8_t *, struct rm_fsref *, uint8_t *))fn[PATH_MAKE_REF])((const uint8_t *)path, &ref, NULL);
	if (status != 0) {
		snprintf(err, cap, "cannot make a file reference: error %d", (int)status);
		return CFM_RESFORK_FAILED;
	}
	if (data_fork != 1) {
		/* a program may keep what it writes in its own file: that of a MacBinary file is opened for writing when it can be */
		if (data_fork == 2) {
			refnum = ((int16_t (*)(const struct rm_fsref *, int8_t))fn[OPEN_RES_FILE])(&ref, RM_FSRDWRPERM);
			if (refnum != RM_FILE_NOT_OPENED)
				return CFM_RESFORK_OPENED;
		}
		refnum = ((int16_t (*)(const struct rm_fsref *, int8_t))fn[OPEN_RES_FILE])(&ref, RM_FSRDPERM);
		if (refnum != RM_FILE_NOT_OPENED)
			return CFM_RESFORK_OPENED;
		e = ((int16_t (*)(void))fn[RES_ERROR])();
		if (e == 0) {
			snprintf(err, cap, "the Resource Manager did not open the file and reports no error");
			return CFM_RESFORK_FAILED;
		}
		return rm_error(e, err, cap);
	}
	e = ((int16_t (*)(struct rm_forkname *))fn[GET_DATA_FORK_NAME])(&fork);
	if (e == 0)
		e = ((int16_t (*)(const struct rm_fsref *, uint32_t, const uint16_t *, int8_t, int16_t *))fn[OPEN_RESOURCE_FILE])(
			&ref, fork.length, fork.unicode, RM_FSRDPERM, &refnum);
	if (e != 0)
		return rm_error(e, err, cap);
	((void (*)(int16_t))fn[USE_RES_FILE])(refnum);
	return CFM_RESFORK_OPENED;
}

enum cfm_resfork_status cfm_rm_open_system(cfm_rm_find find, void *ctx, const char *path, char *err, size_t cap)
{
	cfm_rm_fn fn[ROUTINE_COUNT];
	struct rm_fsref ref;
	struct rm_forkname fork;
	int32_t status;
	int16_t refnum = RM_FILE_NOT_OPENED, e;
	int i;

	/* the routines of cfm_rm_open are all looked for, so that the two report the same missing routine; this one calls three */
	for (i = 0; i < ROUTINE_COUNT; i++) {
		fn[i] = find(ctx, names[i]);
		if (fn[i] == NULL) {
			snprintf(err, cap, "%s is not in CarbonCore", names[i]);
			return CFM_RESFORK_FAILED;
		}
	}
	status = ((int32_t (*)(const uint8_t *, struct rm_fsref *, uint8_t *))fn[PATH_MAKE_REF])((const uint8_t *)path, &ref, NULL);
	if (status == RM_FNFERR)
		return CFM_RESFORK_NONE;
	if (status != 0) {
		snprintf(err, cap, "cannot make a file reference: error %d", (int)status);
		return CFM_RESFORK_FAILED;
	}
	e = ((int16_t (*)(struct rm_forkname *))fn[GET_DATA_FORK_NAME])(&fork);
	if (e == 0)
		e = ((int16_t (*)(const struct rm_fsref *, uint32_t, const uint16_t *, int8_t, int16_t *))fn[OPEN_RESOURCE_FILE])(
			&ref, fork.length, fork.unicode, RM_FSRDPERM, &refnum);
	if (e != 0)
		return rm_error(e, err, cap);
	return CFM_RESFORK_OPENED;
}
