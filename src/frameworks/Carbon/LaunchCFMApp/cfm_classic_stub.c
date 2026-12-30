/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic 68k back end for a build that does not have it (no Multiversal submodule, so no generated tables): no file is a classic
   application, and cfm_main fails a file that is not a PEF container as it did before the back end existed. A test that
   defines its own classic_launch does not pull this one from the archive. */
#include "classic_launch.h"
#include "classic_menus.h"
#include "classic_ppcmem.h"

int classic_ppc_application(const char *path, const struct cfm_host *host, struct classic_ppc_range *ppc, FILE *err)
{
	(void)path; (void)host; (void)ppc; (void)err;
	return 0;
}

int classic_launch(const char *path, const struct cfm_file *file, const struct cfm_host *host, const struct cfm_app_files *documents,
	FILE *err, struct classic_ppc_range *ppc)
{
	(void)ppc;
	(void)path; (void)file; (void)host; (void)documents; (void)err;
	return CLASSIC_LAUNCH_NOT_CLASSIC;
}

classic_ppcmem_fn classic_ppcmem_routine(const char *name)
{
	(void)name;
	return NULL;
}

void classic_menus_bind_cfm(const struct classic_glue_env *env)
{
	(void)env;
}

classic_ppcmem_fn classic_menu_cfm_routine(const char *name, classic_ppcmem_fn next)
{
	(void)name; (void)next;
	return NULL;
}
