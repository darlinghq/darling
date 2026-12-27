/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The File Manager calls of cfm_classic_files.h for a build that does not have the classic layer's File Manager calls: each says so. The host
   tests of the launcher link it, the tests of the classic layer through cfm_front too: LaunchCFMApp with the classic layer links
   cfm_classic_files.c instead. */
#include <stddef.h>

#include "cfm_classic_files.h"

#define REFUSE(fn) \
	CFM_TOOLBOX_ROUTINE(fn) \
	{ \
		(void)env; (void)args; (void)result; \
		return "this build has no classic File Manager calls"; \
	}
#define REFUSE_BOTH(name) REFUSE(cfm_tb_##name##Sync) REFUSE(cfm_tb_##name##Async)
#define REFUSE_ASYNC(name) REFUSE(cfm_tb_##name##Async)
#define REFUSE_PLAIN(name) REFUSE(cfm_tb_##name)
#define REFUSE_HIGH(name, fn) REFUSE(fn)

CFM_CLASSIC_PB_BOTH(REFUSE_BOTH)
CFM_CLASSIC_PB_ASYNC(REFUSE_ASYNC)
CFM_CLASSIC_PB_PLAIN(REFUSE_PLAIN)
CFM_CLASSIC_PB_FORMS(REFUSE_BOTH)
CFM_CLASSIC_FILE_CALLS(REFUSE_HIGH)
CFM_CLASSIC_DIR_CALLS(REFUSE_PLAIN)
CFM_CLASSIC_SPEC_CALLS(REFUSE_PLAIN)
REFUSE(cfm_tb_HSetVol)
REFUSE(cfm_tb_PBOpenAsync)
