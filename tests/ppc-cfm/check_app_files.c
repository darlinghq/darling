/* SPDX-License-Identifier: GPL-3.0-only */
/* The documents of a launch (cfm_app_files.c) and the bridge routines that give them to a PowerPC program: CountAppFiles, GetAppFiles and
   ClrAppFiles (Inside Macintosh: Files, "Introduction to File Management"), on a fake guest memory of 256 bytes at a fixed address and a
   File Manager that knows two files. */
#include "cfm_app_files.h"
#include "cfm_bridge.h"
#include "cfm_test.h"

#include <stdio.h>
#include <string.h>

enum { GUEST_BASE = 0x20000u, GUEST_SIZE = 256 };

static uint8_t memory[GUEST_SIZE];

static uint8_t *guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < GUEST_BASE || length > GUEST_SIZE || address - GUEST_BASE > GUEST_SIZE - length)
		return NULL;
	return memory + (address - GUEST_BASE);
}

/* the File Manager: the volume is 7 and the Finder type 'TEXT' for a file called a.txt, 3 and 'APPL' for any
   other that exists; every folder but that of "hosts" is its root; none for "gone" */
static int32_t fake_path_make_ref(const char *path, void *ref, void *is_directory)
{
	const char *base = strrchr(path, '/');

	(void)is_directory;
	memset(ref, 0, 80);
	snprintf(ref, 80, "%s", base != NULL ? base + 1 : path);
	return strstr(path, "gone") != NULL ? -43 : 0;
}

static int16_t fake_get_catalog_info(const void *ref, uint32_t which, void *info, void *name, void *spec, void *parent)
{
	uint8_t *p = info;
	const int16_t volume = strcmp(ref, "a.txt") == 0 ? 7 : 3;
	const int32_t folder = strcmp(ref, "hosts") == 0 ? 100 : 2;  /* 2: the root folder */
	uint8_t *s = spec;

	(void)name; (void)parent;
	if (which != 0x800u)
		return -50;
	memset(p, 0, 144);
	memcpy(s, &volume, sizeof volume);
	memcpy(s + 2, &folder, sizeof folder);
	s[6] = (uint8_t)strlen(ref);
	memcpy(s + 7, ref, s[6]);
	memcpy(p + 72, volume == 7 ? "TEXT" : "APPL", 4);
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

static void call(const char *name, uint32_t a0, uint32_t a1)
{
	const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", name);
	struct cfm_bridge_env env = { .guest = guest };
	uint32_t args[CFM_BRIDGE_ARGS] = { a0, a1 }, result = 0;

	if (r == NULL || r->fn == NULL || r->fn(&env, args, &result) != NULL) {
		printf("no result from %s\n", name);
		failures++;
	}
}

static uint16_t rd16(const uint8_t *p)
{
	return (uint16_t)(p[0] << 8 | p[1]);
}

int main(void)
{
	char msg[200];
	struct cfm_host host = { .find_routine = fake_find_routine };
	const char *const two[] = { "/etc/passwd", "/etc/hosts" };
	const char *const missing[] = { "/etc/passwd", "/tmp/gone" };
	const char *many[CFM_APP_FILES_MAX + 1];
	unsigned i;

	memset(memory, 0xEE, sizeof memory);
	call("CountAppFiles", GUEST_BASE, GUEST_BASE + 2);
	CHECK("CountAppFiles before any document is given: appOpen and none", rd16(memory) == 0 && rd16(memory + 2) == 0);

	{
		/* the paths must exist for realpath, so the test uses two files every host has */
		const char *const real[] = { "/etc/passwd", "/etc/hosts" };

		int16_t hosts;

		CHECK("two documents resolve", cfm_app_files_resolve(&host, real, 2, msg, sizeof msg));
		CHECK("a file in the root folder is found through the volume", cfm_app_files_current()->file[0].vref == 3
			&& cfm_app_files_current()->file[0].name[0] == 6 && memcmp(cfm_app_files_current()->file[0].name + 1, "passwd", 6) == 0);
		hosts = cfm_app_files_current()->file[1].vref;
		CHECK("the launch has two documents, the second found through a working directory of its folder", cfm_app_files_current()->count == 2
			&& hosts < 0 && cfm_app_files_current()->file[0].type == 0x4150504Cu);
		call("CountAppFiles", GUEST_BASE, GUEST_BASE + 2);
		CHECK("CountAppFiles: appOpen and 2", rd16(memory) == 0 && rd16(memory + 2) == 2);
		memset(memory, 0xEE, sizeof memory);
		call("GetAppFiles", 2, GUEST_BASE);
		CHECK("GetAppFiles 2: the working directory, type, version 0 and the name of /etc/hosts", rd16(memory) == (uint16_t)hosts && memory[2] == 'A' && memory[5] == 'L'
			&& rd16(memory + 6) == 0 && memory[8] == 5 && !memcmp(memory + 9, "hosts", 5) && memory[14] == 0xEE);
		memset(memory, 0xEE, sizeof memory);
		call("GetAppFiles", 3, GUEST_BASE);
		CHECK("GetAppFiles of an index past the last leaves the record as it was", memory[0] == 0xEE);
		call("GetAppFiles", 0, GUEST_BASE);
		CHECK("GetAppFiles 0 leaves it too", memory[0] == 0xEE);
		call("ClrAppFiles", 1, 0);
		call("GetAppFiles", 1, GUEST_BASE);
		CHECK("ClrAppFiles sets the type of the document to 0 and keeps the rest", memory[2] == 0 && memory[5] == 0 && rd16(memory) == 3 && memory[8] == 6);
		call("CountAppFiles", GUEST_BASE, GUEST_BASE + 2);
		CHECK("the count is still 2", rd16(memory + 2) == 2);
	}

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
