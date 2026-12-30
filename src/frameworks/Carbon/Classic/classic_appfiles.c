/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_appfiles.h. The File Manager is Darling's, found by name, as LaunchCFMApp links no framework. */
#include <string.h>

#include <CarbonCore/Files.h>
#include <CarbonCore/Finder.h>

#include "cfm_toolbox.h"
#include "classic_appfiles.h"
#include "classic_be.h"
#include "classic_toolbox.h"

static char *const *document_paths;
static int document_count, documents_print;

void classic_appfiles_request(char *const *paths, int count, int print)
{
	document_paths = paths;
	document_count = count;
	documents_print = print;
}

uint8_t *classic_appfiles(const struct cfm_host *host, uint32_t *length)
{
	static uint8_t info[CLASSIC_APPFILES_BYTES];
	static uint32_t used;
	OSStatus (*make_ref)(const UInt8 *, FSRef *, Boolean *);
	OSErr (*catalog)(const FSRef *, FSCatalogInfoBitmap, FSCatalogInfo *, HFSUniStr255 *, FSSpec *, FSRef *);
	OSErr (*finder_info)(const FSSpec *, FInfo *);
	int files = 0, i;

	if (used != 0) {
		*length = used;
		return info;
	}
	used = 4;
	if (document_count > 0 && host != NULL && host->find_routine != NULL) {
		make_ref = (__typeof__(make_ref))host->find_routine(host->ctx, "FSPathMakeRef");
		catalog = (__typeof__(catalog))host->find_routine(host->ctx, "FSGetCatalogInfo");
		finder_info = (__typeof__(finder_info))host->find_routine(host->ctx, "FSpGetFInfo");
		for (i = 0; make_ref && catalog && finder_info && i < document_count && files < CLASSIC_APPFILES_MAX; i++) {
			FSRef ref;
			FSSpec spec;
			FInfo finder;
			uint8_t *record = info + used;
			unsigned name;
			int16_t directory;

			if (make_ref((const UInt8 *)document_paths[i], &ref, NULL) != noErr
					|| catalog(&ref, kFSCatInfoNone, NULL, NULL, &spec, NULL) != noErr)
				continue;
			if (finder_info(&spec, &finder) != noErr)
				memset(&finder, 0, sizeof finder);
			directory = classic_tb_wd_ref(classic_tb_process(), spec.vRefNum, spec.parID, 0);
			name = spec.name[0];
			classic_put16(record, (uint16_t)directory);
			classic_put32(record + 2, finder.fdType);
			record[6] = 0;  /* versNum */
			record[7] = 0;
			memcpy(record + 8, spec.name, 1 + name);
			if (!(name & 1))
				record[9 + name] = 0;
			used += 8 + ((name + 2) & ~1u);
			files++;
		}
	}
	classic_put16(info, documents_print ? 1 : 0);
	classic_put16(info + 2, (uint16_t)files);
	*length = used;
	return info;
}
