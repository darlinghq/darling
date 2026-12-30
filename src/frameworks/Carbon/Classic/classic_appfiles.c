/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_appfiles.h. The File Manager is Darling's, found by name, as LaunchCFMApp links no framework. */
#include <stdlib.h>
#include <string.h>

#include "cfm_host.h"
#include "classic_appfiles.h"
#include "classic_be.h"
#include "classic_toolbox.h"

/* The File Manager's records as the 32-bit calls take them (this file is compiled by the launcher's host tests too, which
   have no Darling headers) */
struct app_fsref {
	uint8_t hidden[80];
};
#pragma pack(push, 2)
struct app_fsspec {
	int16_t vRefNum;
	int32_t parID;
	uint8_t name[64];
};
#pragma pack(pop)
struct app_finfo {
	uint32_t type, creator;
	uint8_t rest[8];
};

static char *const *document_paths;
static int document_count, documents_print;

void classic_appfiles_request(char *const *paths, int count, int print)
{
	document_paths = paths;
	document_count = count < 0x7FFF ? count : 0x7FFF;
	documents_print = print;
}

uint32_t classic_appfiles_bound(void)
{
	/* a record: vRefNum, fType, versNum and a name of at most 63 characters */
	return 4 + (uint32_t)document_count * (8 + 64);
}

uint8_t *classic_appfiles(const struct cfm_host *host, uint32_t *length)
{
	static uint8_t none[4], *info;
	static uint32_t used;
	int32_t (*make_ref)(const uint8_t *, struct app_fsref *, uint8_t *);
	int16_t (*catalog)(const struct app_fsref *, uint32_t, void *, void *, struct app_fsspec *, struct app_fsref *);
	int16_t (*finder_info)(const struct app_fsspec *, struct app_finfo *);
	int files = 0, i;

	if (used != 0) {
		*length = used;
		return info;
	}
	used = 4;
	info = document_count > 0 ? malloc(classic_appfiles_bound()) : NULL;
	if (info == NULL) {
		info = none;
		document_count = 0;
	}
	if (document_count > 0 && host != NULL && host->find_routine != NULL) {
		make_ref = (__typeof__(make_ref))host->find_routine(host->ctx, "FSPathMakeRef");
		catalog = (__typeof__(catalog))host->find_routine(host->ctx, "FSGetCatalogInfo");
		finder_info = (__typeof__(finder_info))host->find_routine(host->ctx, "FSpGetFInfo");
		for (i = 0; make_ref && catalog && finder_info && i < document_count; i++) {
			struct app_fsref ref;
			struct app_fsspec spec;
			struct app_finfo finder;
			uint8_t *record = info + used;
			unsigned name;
			int16_t directory;

			if (make_ref((const uint8_t *)document_paths[i], &ref, NULL) != 0
					|| catalog(&ref, 0 /* kFSCatInfoNone */, NULL, NULL, &spec, NULL) != 0 || spec.name[0] > 63)
				continue;
			if (finder_info(&spec, &finder) != 0)
				memset(&finder, 0, sizeof finder);
			directory = classic_tb_wd_ref(classic_tb_process(), spec.vRefNum, spec.parID, 0);
			name = spec.name[0];
			classic_put16(record, (uint16_t)directory);
			classic_put32(record + 2, finder.type);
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
