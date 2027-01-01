/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_main.h"
#include "cfm_appheap.h"
#include "cfm_fragments.h"

#include <stdlib.h>
#include <string.h>

#include "cfm_app_files.h"
#include "cfm_file.h"
#include "cfm_gestalt.h"
#include "cfm_initblock.h"
#include "cfm_resfork.h"
#include "cfm_unpack.h"
#include "cfm_run.h"
#include "cfm_toolbox.h"
#include "classic_launch.h"

static int failed;

int cfm_main_failed(void)
{
	return failed;
}

static int16_t (*top_resource_file)(int16_t *);
static int16_t (*next_resource_file)(int16_t, int16_t *);
static void (*update_resource_file)(int16_t);

/* A program that quits has what it added or changed in its resource files written (Inside Macintosh: Processes, ExitToShell;
   volume I, "The Resource Manager": the files are closed, which updates them): all of the chain but the bottom one, the System
   file. The files are updated and left open, as the process ends next. A process that ends for a failure writes nothing. An
   atexit handler, registered before the program's fragments register their termination routines, so that it runs after them. */
static void update_resource_files(void)
{
	int16_t ref = 0, next;

	if (!cfm_tb_program_has_quit() || top_resource_file(&ref) != 0)
		return;
	for (; ref > 0; ref = next) {
		next = 0;
		if (next_resource_file(ref, &next) != 0 || next <= 0)
			break;
		update_resource_file(ref);
	}
}

static void update_resource_files_at_exit(const struct cfm_host *host)
{
	static int registered;

	if (registered || host->find_routine == NULL)
		return;
	top_resource_file = (int16_t (*)(int16_t *))host->find_routine(host->ctx, "GetTopResourceFile");
	next_resource_file = (int16_t (*)(int16_t, int16_t *))host->find_routine(host->ctx, "GetNextResourceFile");
	update_resource_file = (void (*)(int16_t))host->find_routine(host->ctx, "UpdateResFile");
	if (top_resource_file != NULL && next_resource_file != NULL && update_resource_file != NULL)
		registered = atexit(update_resource_files) == 0;
}

static int fail(FILE *err, const char *path, const char *what)
{
	failed = 1;
	fprintf(err, "LaunchCFMApp: %s: %s\n", path, what);
	return 1;
}

static int fail_error(FILE *err, const char *path, const struct cfm_error *e)
{
	char msg[400];

	cfm_error_message(e, msg, sizeof msg);
	return fail(err, path, msg);
}

static int readable(const struct cfm_file *file)
{
	struct pef_container container;
	struct pef_loader loader;

	return pef_open(file->data, file->length, &container) == PEF_OK && pef_loader_open(&container, &loader) == PEF_OK;
}

/* Nonzero when the fragment imports CarbonLib: a carbon program, which runs on Mac OS X too */
static int imports_carbonlib(const struct cfm_file *file)
{
	struct pef_container container;
	struct pef_loader loader;

	if (pef_open(file->data, file->length, &container) != PEF_OK || pef_loader_open(&container, &loader) != PEF_OK)
		return 0;
	return cfm_gestalt_imports_carbon(&loader);
}

/* A classic program (one that imports InterfaceLib, not CarbonLib) runs in the partition that its 'SIZE' resource asks for:
   'SIZE' 0, which the Finder writes when the user changes the size in the program's information window, else the program's own
   'SIZE' -1 (Inside Macintosh: Macintosh Toolbox Essentials, chapter 2, "The Size Resource"). The heap is a zone of that size (cfm_appheap.h). Without the zone the system's heap is held to the size. */
static void set_partition(const struct cfm_file *file, const struct cfm_host *host, const char *path)
{
	uint8_t **(*get)(uint32_t type, int16_t id);
	uint8_t **size;
	uint32_t preferred = 0;

	if (imports_carbonlib(file) || host->find_routine == NULL)
		return;
	get = (uint8_t **(*)(uint32_t, int16_t))host->find_routine(host->ctx, "Get1Resource");
	/* flags (2 bytes), preferred size, minimum size (4 bytes each, big endian) */
	if (get != NULL && ((size = get(0x53495A45 /* 'SIZE' */, 0)) != NULL || (size = get(0x53495A45, -1)) != NULL) && *size != NULL) {
		const uint8_t *s = *size;

		preferred = (uint32_t)s[2] << 24 | (uint32_t)s[3] << 16 | (uint32_t)s[4] << 8 | s[5];
	}
	if (!cfm_appheap_init(host, path, preferred) && preferred != 0)
		cfm_tb_set_partition(preferred, (long (*)(void))host->find_routine(host->ctx, "_MemoryBytesInUse"));
}

static int is_pef(const struct cfm_file *file)
{
	return file->length >= 8 && memcmp(file->data, "Joy!peff", 8) == 0;
}

/* Narrows the file to the fragment that cfrg 0 names; nonzero when the range or what is in it is no PowerPC PEF */
static const char *select_fragment(const struct cfm_file *file, const struct classic_ppc_range *ppc, struct cfm_file *container)
{
	if (ppc->offset >= file->length || ppc->length > file->length - ppc->offset)
		return "cfrg 0 application outside the data fork";
	*container = *file;
	container->data += ppc->offset;
	container->address += ppc->offset;
	container->length = ppc->length ? ppc->length : file->length - ppc->offset;
	if (container->length < 12 || memcmp(container->data, "Joy!peffpwpc", 12) != 0)
		return "cfrg 0 application is not a PowerPC PEF";
	return NULL;
}

/* A data-fork locator gives the initializer the file containing the fragment. Keep the FSSpec after the
   Pascal name in the same guest page. If the file cannot be represented by an FSSpec, retain the memory locator. */
static void locate_on_disk(const struct cfm_host *host, const char *path, uint8_t *block, uint32_t at,
	uint32_t offset, uint32_t length)
{
	enum { FSREF_SIZE = 80 };  /* Files.h, 32-bit PowerPC */
	typedef int32_t (*make_ref_fn)(const uint8_t *, void *, uint8_t *);
	typedef int32_t (*catalog_fn)(const void *, uint32_t, void *, void *, void *, void *);
	make_ref_fn make_ref;
	catalog_fn catalog;
	_Alignas(uint32_t) uint8_t ref[FSREF_SIZE];

	_Static_assert(CFM_INIT_BLOCK_AREA + CFM_FSSPEC_SIZE <= CFM_PAGE_SIZE, "the file specification fits the block page");
	if (host->find_routine == NULL)
		return;
	make_ref = (make_ref_fn)host->find_routine(host->ctx, "FSPathMakeRef");
	catalog = (catalog_fn)host->find_routine(host->ctx, "FSGetCatalogInfo");
	if (make_ref && catalog && make_ref((const uint8_t *)path, ref, NULL) == 0
		&& catalog(ref, 0, NULL, NULL, block + CFM_INIT_BLOCK_AREA, NULL) == 0)
		cfm_init_block_disk(block, at + CFM_INIT_BLOCK_AREA, offset, length);
}

static struct cfm_fragments *program_table;

void cfm_main_set_fragments(struct cfm_fragments *fragments)
{
	program_table = fragments;
}

int cfm_main(int argc, char **argv, const struct cfm_host *host, FILE *err)
{
	const char *path, *base, *what;
	struct cfm_file file, container;
	struct classic_ppc_range ppc = { 0 };
	struct cfm_fragment fragment;
	struct cfm_error e;
	char msg[200], sysmsg[200];
	uint8_t *block;
	uint32_t block_address, result;
	int loaded, status;
	enum cfm_resfork_status sysres;
	int16_t (*current_resource_file)(void);
	int16_t app_refnum = 0;
	int print;

	if (argc < 2) {
		fprintf(err, "usage: LaunchCFMApp <file.pef> [-print] [document ...]\n");
		return 2;
	}
	path = argv[1];
	/* the paths after the program's own are the documents it is opened with, or to print; a file that is not there fails the launch */
	print = argc > 2 && strcmp(argv[2], "-print") == 0;
	if (!cfm_app_files_resolve(host, (const char *const *)argv + 2 + print, (unsigned)(argc - 2 - print), msg, sizeof msg))
		return fail(err, path, msg);
	if (print)
		cfm_app_files_to_print();
	loaded = cfm_file_load(path, host, &file, msg, sizeof msg);
	if (!loaded && !file.regular)
		return fail(err, path, msg);
	if (loaded && file.wrapped && !cfm_unpack(path, &file, host, msg, sizeof msg))
		return fail(err, path, msg);
	/* 68k and PowerPC programs run here get the classic Resource Manager's ResError after a lookup that finds nothing */
	{
		typedef void (*set_classic_fn)(unsigned char);
		set_classic_fn set = host->find_routine != NULL ? (set_classic_fn)host->find_routine(host->ctx, "_ResourceManagerSetClassicLookupErrors") : NULL;

		if (set != NULL)
			set(1);
	}
	/* Darling's System resources go into the chain first, so that the application's own file, opened after it, is above it and
	   is the current one, as the System file was after every application's file */
	sysmsg[0] = '\0';
	sysres = cfm_system_resources_open(CFM_SYSTEM_RESOURCES_PATH, host, sysmsg, sizeof sysmsg);
	if (sysres == CFM_RESFORK_FAILED)
		return fail(err, path, sysmsg);
	if (sysmsg[0] != '\0')
		fprintf(err, "LaunchCFMApp: %s: warning: no System resources: %s\n", path, sysmsg);
	/* a regular file whose data fork is not a PEF container (a classic CODE application's is empty, bare or in MacBinary) goes to
	   the classic back end's kind check, which also gets the documents named after the file. A PEF container, CFM-68K ones included, stays
	   here, and its documents reach the program through the bridge routines of cfm_app_files.c. */
	if (!loaded || !is_pef(&file)) {
		/* PowerPC code that a 68k program loads is code of a classic program */
		if (host->set_classic_program != NULL)
			host->set_classic_program(host->ctx, 1);
		status = classic_launch(path, loaded ? &file : NULL, host, cfm_app_files_current(), err, &ppc);
		if (status != CLASSIC_LAUNCH_NOT_CLASSIC) {
			/* the classic back end ends with this status when it could not prepare the program or had to stop it */
			failed = status == CLASSIC_EXIT_FAILURE;
			return status;
		}
		/* The strict reader released a bare non-PEF file. Only a data-fork application needs it back. */
		if (!loaded && (!ppc.found || !cfm_file_load_application(path, host, &file, msg, sizeof msg)))
			return fail(err, path, msg);
	}
	container = file;
	if (ppc.found && (what = select_fragment(&file, &ppc, &container)) != NULL)
		return fail(err, path, what);
	/* a container that cannot be read is refused before its resource fork is opened */
	if (!readable(&container) && cfm_prepare(container.data, container.length, host, &fragment, &e) != CFM_OK)
		return fail_error(err, path, &e);
	switch (cfm_resfork_open(path, &file, host, msg, sizeof msg)) {
	case CFM_RESFORK_FAILED:
		return fail(err, path, msg);
	case CFM_RESFORK_OPENED:
		/* the application's resource file is now the current one */
		current_resource_file = (int16_t (*)(void))(host->find_routine != NULL ? host->find_routine(host->ctx, "CurResFile") : NULL);
		if (current_resource_file != NULL)
			app_refnum = current_resource_file();
		break;
	default:
		break;
	}
	if (host->find_routine != NULL) {
		void (*set_resource_file)(int16_t) =
			(void (*)(int16_t))host->find_routine(host->ctx, "_HIClassicSetSuspendResumeResourceFile");

		if (set_resource_file != NULL)
			set_resource_file(app_refnum != 0 ? app_refnum : -1);
		/* the program's Apple events wait for its event loop: no handler of it runs while it is still starting up */
		void (*queue_apple_events)(void) = (void (*)(void))host->find_routine(host->ctx, "_HIClassicQueueAppleEvents");

		if (queue_apple_events != NULL)
			queue_apple_events();
	}
	/* a data fork that starts with a PEF container: cfrg 0, when the application has one, still says which fragment to run */
	if (!ppc.found && app_refnum != 0) {
		status = classic_ppc_application(path, host, &ppc, err);
		if (status != 0) {
			failed = 1;
			return status;
		}
		if (ppc.found && (what = select_fragment(&file, &ppc, &container)) != NULL)
			return fail(err, path, what);
	}
	/* before the imports are bound: the heap decides what the program's Memory Manager routines are */
	set_partition(&container, host, path);
	if (host->set_classic_program != NULL)
		host->set_classic_program(host->ctx, !imports_carbonlib(&container));
	if (cfm_prepare(container.data, container.length, host, &fragment, &e) != CFM_OK)
		return fail_error(err, path, &e);
	/* before any code of the program or its libraries runs: their initialization routines can ask */
	if (host->set_gestalt != NULL && fragment.arch == PEF_ARCH_PPC && !cfm_gestalt_imports_carbon(&fragment.loader)
		&& host->set_gestalt(CFM_SYSV_SELECTOR, CFM_SYSV_81) != 0)
		return fail(err, path, "SetGestaltValue refused the system version of a classic PowerPC program");
	update_resource_files_at_exit(host);
	/* the import libraries of the program's files are initialized before the program (their termination routines run after its) */
	if (program_table != NULL && cfm_fragments_run_inits(program_table, 1) != CFM_FRAG_OK)
		return fail(err, path, "the initialization routine of a library of the program failed");
	if (!host->map(host->ctx, CFM_PAGE_SIZE, &block, &block_address))
		return fail(err, path, "cannot map memory for the fragment initialization block");
	base = strrchr(path, '/');
	cfm_init_block_fill(block, block_address, container.address, (uint32_t)container.length, base != NULL ? base + 1 : path);
	/* the fragment is one of the file's data fork, unless the MacBinary file that holds it could not be unpacked */
	if (!file.wrapped || file.unpacked)
		locate_on_disk(host, path, block, block_address, ppc.found ? ppc.offset : 0, (uint32_t)container.length);
	if (!cfm_gestalt_imports_carbon(&fragment.loader) && host->find_routine != NULL) {
		void (*classic_dialogs)(uint8_t) = (void (*)(uint8_t))host->find_routine(host->ctx, "_HIDialogsSetClassicProgram");

		if (classic_dialogs != NULL)
			classic_dialogs(1);

		void (*classic_volumes)(uint8_t) = (void (*)(uint8_t))host->find_routine(host->ctx, "_FSSetClassicProgram");

		if (classic_volumes != NULL)
			classic_volumes(1);
	}
	if (!classic_process_lowmem(path, host, app_refnum, err)) {
		failed = 1;
		return 1;
	}
	classic_process_screen(path, &file, host, cfm_gestalt_imports_carbon(&fragment.loader));
	cfm_host_window_ports_on_screen(host);
	cfm_host_classic_pixels(host);
	/* the program is one of the process's fragment connections: programs find their own with GetDiskFragment to look up what
	   they export */
	if (program_table != NULL && !cfm_fragments_add_program(program_table, &fragment, container.data, (uint32_t)container.length))
		return fail(err, path, "no memory for the connection to the program");
	if (cfm_run(&fragment, host, block_address, &result, &e) != CFM_OK)
		return fail_error(err, path, &e);
	cfm_tb_program_quits();
	return (int)result;
}
