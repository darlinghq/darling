/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_main.h"

#include <string.h>

#include "cfm_file.h"
#include "cfm_initblock.h"
#include "cfm_resfork.h"
#include "cfm_run.h"

static int fail(FILE *err, const char *path, const char *what)
{
	fprintf(err, "LaunchCFMApp: %s: %s\n", path, what);
	return 1;
}

static int fail_error(FILE *err, const char *path, const struct cfm_error *e)
{
	char msg[400];

	cfm_error_message(e, msg, sizeof msg);
	return fail(err, path, msg);
}

int cfm_main(int argc, char **argv, const struct cfm_host *host, FILE *err)
{
	const char *path, *base;
	struct cfm_file file;
	struct cfm_fragment fragment;
	struct cfm_error e;
	char msg[200];
	uint8_t *block;
	uint32_t block_address, result;

	if (argc != 2) {
		fprintf(err, "usage: LaunchCFMApp <file.pef>\n");
		return 2;
	}
	path = argv[1];
	if (!cfm_file_load(path, host, &file, msg, sizeof msg))
		return fail(err, path, msg);
	if (cfm_prepare(file.data, file.length, host, &fragment, &e) != CFM_OK)
		return fail_error(err, path, &e);
	if (cfm_resfork_open(path, &file, host, msg, sizeof msg) == CFM_RESFORK_FAILED)
		return fail(err, path, msg);
	if (!host->map(host->ctx, CFM_PAGE_SIZE, &block, &block_address))
		return fail(err, path, "cannot map memory for the fragment initialization block");
	base = strrchr(path, '/');
	cfm_init_block_fill(block, block_address, file.address, (uint32_t)file.length, base != NULL ? base + 1 : path);
	if (cfm_run(&fragment, host, block_address, &result, &e) != CFM_OK)
		return fail_error(err, path, &e);
	return (int)result;
}
