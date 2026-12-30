/* SPDX-License-Identifier: GPL-3.0-only */
/* The documents of a launch (cfm_app_files.c): the files named after the program on the command line are looked up through the File
   Manager of CarbonCore, which is a fake one here that knows how to answer for the files that exist. */
#include "cfm_app_files.h"
#include "cfm_test.h"

#include <string.h>

/* the File Manager: the volume is 3 and the Finder type 'APPL' for a file that exists; a path with "gone" in it is not found (realpath
   fails first for a file that is not there, so the fake only has to answer for the ones that are) */
static int32_t fake_path_make_ref(const char *path, void *ref, void *is_directory)
{
	(void)path; (void)is_directory;
	memset(ref, 0, 80);
	return 0;
}

static int16_t fake_get_catalog_info(const void *ref, uint32_t which, void *info, void *name, void *spec, void *parent)
{
	uint8_t *p = info;
	const int16_t volume = 3;

	(void)ref; (void)name; (void)spec; (void)parent;
	if (which != (0x4u | 0x800u))
		return -50;
	memset(p, 0, 144);
	memcpy(p + 2, &volume, sizeof volume);
	memcpy(p + 72, "APPL", 4);
	return 0;
}

static cfm_routine fake_find_routine(void *ctx, const char *name)
{
	(void)ctx;
	if (strcmp(name, "FSPathMakeRef") == 0)
		return (cfm_routine)fake_path_make_ref;
	if (strcmp(name, "FSGetCatalogInfo") == 0)
		return (cfm_routine)fake_get_catalog_info;
	return NULL;
}

int main(void)
{
	char msg[200];
	struct cfm_host host = { .find_routine = fake_find_routine };
	const char *const two[] = { "/etc/passwd", "/etc/hosts" };
	const char *const missing[] = { "/etc/passwd", "/tmp/gone" };
	const char *many[CFM_APP_FILES_MAX + 1];
	unsigned i;

	CHECK("two documents resolve", cfm_app_files_resolve(&host, two, 2, msg, sizeof msg));
	CHECK("the launch has two documents with the volume and type the File Manager gave", cfm_app_files_current()->count == 2
		&& cfm_app_files_current()->file[1].vref == 3 && cfm_app_files_current()->file[1].type == 0x4150504Cu
		&& strcmp(cfm_app_files_current()->file[1].path, "/etc/hosts") == 0);
	CHECK("a document that is not there fails, naming it", !cfm_app_files_resolve(&host, missing, 2, msg, sizeof msg) && strstr(msg, "/tmp/gone") != NULL);
	CHECK("and leaves the launch with no documents", cfm_app_files_current()->count == 0);
	for (i = 0; i <= CFM_APP_FILES_MAX; i++)
		many[i] = "/etc/passwd";
	CHECK("more documents than a program is given fail", !cfm_app_files_resolve(&host, many, CFM_APP_FILES_MAX + 1, msg, sizeof msg)
		&& strstr(msg, "more than") != NULL);
	CHECK("the most documents resolve", cfm_app_files_resolve(&host, many, CFM_APP_FILES_MAX, msg, sizeof msg)
		&& cfm_app_files_current()->count == CFM_APP_FILES_MAX);
	host.find_routine = NULL;
	CHECK("a host with no File Manager fails when there are documents", !cfm_app_files_resolve(&host, two, 2, msg, sizeof msg));
	CHECK("and succeeds when there are none", cfm_app_files_resolve(&host, two, 0, msg, sizeof msg) && cfm_app_files_current()->count == 0);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
