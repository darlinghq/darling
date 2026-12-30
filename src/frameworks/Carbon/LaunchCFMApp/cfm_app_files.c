/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_app_files.h"
#include "classic_segload.h"
#include "classic_toolbox.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* Files.h: an FSRef is 80 bytes and an FSCatalogInfo 144; with kFSCatInfoFinderInfo asked for, the Finder information, as the bytes on
   disk (big-endian), is at offset 72, its first four the file type. An FSSpec is 70 bytes: vRefNum, parID (both as the host stores them)
   and the name. */
enum { FSREF_SIZE = 80, CATINFO_SIZE = 144, CATINFO_FINDER_INFO = 0x800, FINDER_INFO_AT = 72,
	FSSPEC_SIZE = 70, SPEC_PARID_AT = 2, SPEC_NAME_AT = 6 };

static struct cfm_app_files current;

int cfm_app_files_resolve(const struct cfm_host *host, const char *const *paths, unsigned count, char *msg, size_t msglen)
{
	int32_t (*make_ref)(const char *, void *, void *);
	int16_t (*catalog_info)(const void *, uint32_t, void *, void *, void *, void *);
	unsigned i;

	memset(&current, 0, sizeof current);
	if (count == 0)
		return 1;
	if (count > CFM_APP_FILES_MAX) {
		snprintf(msg, msglen, "%u documents are more than the %u a program is given", count, CFM_APP_FILES_MAX);
		return 0;
	}
	make_ref = host->find_routine != NULL ? (int32_t (*)(const char *, void *, void *))host->find_routine(host->ctx, "FSPathMakeRef") : NULL;
	catalog_info = host->find_routine != NULL
		? (int16_t (*)(const void *, uint32_t, void *, void *, void *, void *))host->find_routine(host->ctx, "FSGetCatalogInfo") : NULL;
	if (make_ref == NULL || catalog_info == NULL) {
		snprintf(msg, msglen, "there is no File Manager to look the documents up in");
		return 0;
	}
	for (i = 0; i < count; i++) {
		char absolute[PATH_MAX];
		uint8_t ref[FSREF_SIZE], info[CATINFO_SIZE], spec[FSSPEC_SIZE];
		int16_t vol;
		int32_t folder;
		struct cfm_app_file *f = &current.file[i];

		if (realpath(paths[i], absolute) == NULL
			|| make_ref(absolute, ref, NULL) != 0
			|| catalog_info(ref, CATINFO_FINDER_INFO, info, NULL, spec, NULL) != 0 || spec[SPEC_NAME_AT] > 63) {
			snprintf(msg, msglen, "cannot open the document %s: it cannot be found", paths[i]);
			memset(&current, 0, sizeof current);
			return 0;
		}
		f->path = paths[i];
		/* the File Manager finds a file by its name and the working directory of its folder (Inside Macintosh: Files,
		   "Working Directories") */
		memcpy(&vol, spec, sizeof vol);
		memcpy(&folder, spec + SPEC_PARID_AT, sizeof folder);
		f->vref = classic_tb_wd_ref(classic_tb_process(), vol, folder, 0);
		if (f->vref == 0) {
			snprintf(msg, msglen, "cannot open the document %s: no working directory is left for its folder", paths[i]);
			memset(&current, 0, sizeof current);
			return 0;
		}
		memcpy(f->name, spec + SPEC_NAME_AT, 1u + spec[SPEC_NAME_AT]);
		f->type = (uint32_t)info[FINDER_INFO_AT] << 24 | (uint32_t)info[FINDER_INFO_AT + 1] << 16
			| (uint32_t)info[FINDER_INFO_AT + 2] << 8 | info[FINDER_INFO_AT + 3];
	}
	current.count = count;
	return 1;
}

void cfm_app_files_to_print(void)
{
	current.message = 1;
}

uint8_t *cfm_app_files_info(uint32_t *length)
{
	static uint8_t info[4 + CFM_APP_FILES_MAX * 72];
	static uint32_t used;
	struct classic_app_file files[CFM_APP_FILES_MAX];
	unsigned i;

	if (used == 0) {
		for (i = 0; i < current.count; i++) {
			files[i] = (struct classic_app_file){ current.file[i].vref, current.file[i].type, 0, { 0 } };
			memcpy(files[i].name, current.file[i].name, sizeof files[i].name);
		}
		used = classic_app_files_put(info, current.message, files, current.count);
	}
	*length = used;
	return info;
}

const struct cfm_app_files *cfm_app_files_current(void)
{
	return &current;
}
