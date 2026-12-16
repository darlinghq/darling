/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_run.h"

#include <string.h>

int cfm_init_error(uint32_t r3)
{
	uint32_t low = r3 & 0xFFFFu;

	return low >= 0x8000u ? (int)low - 0x10000 : (int)low;
}

static uint32_t call_fragment(const struct cfm_fragment *f, const struct cfm_host *host, uint32_t tvect, uint32_t arg)
{
	if (f->arch == PEF_ARCH_M68K && host->m68k_call != NULL)
		return host->m68k_call(host->m68k_ctx, tvect, arg);
	return host->call(host->ctx, tvect, arg);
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
		int code = cfm_init_error(call_fragment(f, host, e->init.address, init_block));

		if (code != 0) {
			err->status = CFM_ERR_INIT;
			err->value = (uint64_t)(int64_t)code;
			return CFM_ERR_INIT;
		}
	}
	if (e->term.present) {
		if (f->arch == PEF_ARCH_M68K && host->at_exit_m68k != NULL)
			host->at_exit_m68k(host->ctx, e->term.address);
		else
			host->at_exit(host->ctx, e->term.address);
	}
	/* a CFM-68K main takes no parameter (GUESS L3), so nothing is pushed for it; r3 = 0 is all a PowerPC one can be given */
	if (f->arch == PEF_ARCH_M68K && host->m68k_call0 != NULL)
		*main_result = host->m68k_call0(host->m68k_ctx, e->main.address);
	else
		*main_result = host->call(host->ctx, e->main.address, 0);
	return CFM_OK;
}
