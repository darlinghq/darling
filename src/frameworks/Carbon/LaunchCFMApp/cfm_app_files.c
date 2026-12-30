/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_app_files.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* Files.h: an FSRef is 80 bytes and an FSCatalogInfo 144; with kFSCatInfoVolume and kFSCatInfoFinderInfo asked for, the volume reference
   number is at offset 2 and the Finder information, as the bytes on disk (big-endian), at offset 72, its first four the file type */
enum { FSREF_SIZE = 80, CATINFO_SIZE = 144, CATINFO_VOLUME = 0x4, CATINFO_FINDER_INFO = 0x800, VOLUME_AT = 2, FINDER_INFO_AT = 72 };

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
		uint8_t ref[FSREF_SIZE], info[CATINFO_SIZE];
		struct cfm_app_file *f = &current.file[i];

		if (realpath(paths[i], absolute) == NULL
			|| make_ref(absolute, ref, NULL) != 0
			|| catalog_info(ref, CATINFO_VOLUME | CATINFO_FINDER_INFO, info, NULL, NULL, NULL) != 0) {
			snprintf(msg, msglen, "cannot open the document %s: it cannot be found", paths[i]);
			memset(&current, 0, sizeof current);
			return 0;
		}
		f->path = paths[i];
		memcpy(&f->vref, info + VOLUME_AT, sizeof f->vref);
		f->type = (uint32_t)info[FINDER_INFO_AT] << 24 | (uint32_t)info[FINDER_INFO_AT + 1] << 16
			| (uint32_t)info[FINDER_INFO_AT + 2] << 8 | info[FINDER_INFO_AT + 3];
	}
	current.count = count;
	return 1;
}

const struct cfm_app_files *cfm_app_files_current(void)
{
	return &current;
}
