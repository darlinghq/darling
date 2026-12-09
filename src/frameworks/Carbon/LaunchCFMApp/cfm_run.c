/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_run.h"

#include <string.h>

int cfm_init_error(uint32_t r3)
{
	uint32_t low = r3 & 0xFFFFu;

	return low >= 0x8000u ? (int)low - 0x10000 : (int)low;
}

enum cfm_status cfm_run(const struct cfm_fragment *f, const struct cfm_host *host, uint32_t init_block,
	uint32_t *main_result, struct cfm_error *err)
{
	const struct pef_entry_points *e = &f->entries;

	memset(err, 0, sizeof *err);
	if (!e->main.present) {  /* a CFM-68K library is not run, it is called through cfm_find_export */
		err->status = CFM_ERR_NO_MAIN;
		return CFM_ERR_NO_MAIN;
	}
	if (e->init.present) {
		int code = cfm_init_error(host->call(host->ctx, e->init.address, init_block));

		if (code != 0) {
			err->status = CFM_ERR_INIT;
			err->value = (uint64_t)(int64_t)code;
			return CFM_ERR_INIT;
		}
	}
	if (e->term.present)
		host->at_exit(host->ctx, e->term.address);
	*main_result = host->call(host->ctx, e->main.address, 0);
	return CFM_OK;
}
