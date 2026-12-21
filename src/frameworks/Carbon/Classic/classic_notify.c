/* SPDX-License-Identifier: GPL-3.0-only */
/* See classic_notify.h. */
#include "classic_notify.h"

#include <stddef.h>

#include "classic_be.h"
#include "classic_callable.h"
#include "classic_glue.h"

#ifdef CLASSIC_LATE_BIND
#include "classic_late.h"

CLASSIC_LATE(int16_t, NMInstall, (void *request), (request))
#else
extern int16_t NMInstall(void *request);
#endif

/* the NMRec: qType 4, nmResp 28, size 36 (P-107, 108, 118; Multiversal NotifyMgr.yaml) */
enum { NM_QTYPE = 4, NM_RESP = 28, NM_TYPE = 8 };
/* a Pascal routine with one four-byte parameter and no result (GUESS C120) */
enum { NM_PROC_INFO = 0x00C0 };

void classic_nm_respond(void *request)
{
	const struct classic_glue_env *env = classic_callable_enter();
	uint32_t args[1], result = 0;

	if (env == NULL)
		return;
	if (env->call68k != NULL && env->call_ctx != NULL) {
		args[0] = cg_guest(env, request);
		(void)env->call68k(env->call_ctx, classic_get32((uint8_t *)request + NM_RESP), NM_PROC_INFO, args, NULL, 0, &result);
	}
	classic_callable_leave();
}

int16_t classic_NMInstall(void *request)
{
	if (request != NULL && classic_get16((uint8_t *)request + NM_QTYPE) == NM_TYPE) {
		uint32_t resp = classic_get32((uint8_t *)request + NM_RESP);

		if (resp != 0 && resp != 0xFFFFFFFFu)  /* NIL calls nothing and -1 removes the request: Darling's */
			classic_callable_register_or_end(resp, (void *)classic_nm_respond);
	}
	return NMInstall(request);
}
