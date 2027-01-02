/* SPDX-License-Identifier: GPL-3.0-only */
/* cfm_main (cfm_main.c) as the launcher runs it, on files in the temporary directory: the command line, how a file that
   cannot be used is reported (cfm_file_load's own refusals are in check_file.c), then the fixtures through the real POSIX host (mmap below 4 GiB, mprotect) with the library lookups
   and the call faked. The fake call returns what the test says per call and records the vector and r3; the fragment
   initialization block is read back from the memory the launcher gave it. */
#define _GNU_SOURCE
#include "cfm_host_posix.h"
#include "cfm_fragments.h"
#include "cfm_launch.h"
#include "cfm_initblock.h"
#include "cfm_low_probe.h"
#include "cfm_main.h"
#include "cfm_resfork.h"
#include "cfm_test.h"
#include "cfm_tmp.h"
#include "classic_launch.h"

#include "fixture.h"
#include "fixture_carbonlib.h"

enum { HINT = 0x50000000u, HINT_STEP = 0x01000000u, RECORD_MAX = 8 };

static struct cfm_posix posix_state;
static struct { uint32_t tvect, arg; } calls[RECORD_MAX];
static uint32_t results[RECORD_MAX];  /* what the fake call returns, per call */
static unsigned call_count;

static uint32_t fake_call(uint32_t tvect, uint32_t arg)
{
	unsigned n = call_count++;

	if (n < RECORD_MAX) {
		calls[n].tvect = tvect;
		calls[n].arg = arg;
	}
	return n < RECORD_MAX ? results[n] : 0;
}

/* A CarbonLib program is prepared against a host that accepts any library and any symbol (its routines are never called) */
static int permissive;

static int fake_open(void *ctx, const char *path)
{
	(void)ctx;
	return permissive || strcmp(path, "/usr/lib/libSystem.B.dylib") == 0;
}

static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	(void)ctx; (void)path;
	*address = 0x5000;
	return permissive || strcmp(name, "write") == 0;
}

static uint32_t fake_call0(void *ctx, uint32_t tvect)
{
	(void)ctx;
	return fake_call(tvect, 0);
}

/* A 68k stub for any import */
static enum cfm_m68k_stub_status fake_m68k_stub(void *ctx, const char *library, const char *symbol,
	uint32_t target_address, const struct cfm_bridge_routine *routine, uint32_t *stub_address)
{
	(void)ctx; (void)library; (void)symbol; (void)target_address; (void)routine;
	*stub_address = 0x7000;
	return CFM_M68K_STUB_OK;
}

/* An entry for the routines that the launcher serves itself */
static int fake_bridge(void *ctx, const struct cfm_bridge_routine *routine, uint32_t *address)
{
	(void)ctx; (void)routine;
	*address = 0x6000;
	return 1;
}

/* The resource file the launcher was asked to open: how often, which file, which fork, the first bytes of the file when asked
   and how many guest calls had been made by then */
static struct {
	unsigned calls;
	char path[TMP_PATH];
	int data_fork;
	uint8_t seen[64];
	size_t seen_length;
	unsigned guest_calls, seq;
	enum cfm_resfork_status answer;
} rf;

/* The System resources the launcher was asked to open, and the order of that call and the application's fork (seq) */
static struct { unsigned calls; char path[TMP_PATH]; unsigned seq; enum cfm_resfork_status answer; } sysres;
static unsigned open_seq;

static enum cfm_resfork_status fake_open_system_resources(void *ctx, const char *path, char *err, size_t cap)
{
	(void)ctx;
	sysres.calls++;
	sysres.seq = ++open_seq;
	snprintf(sysres.path, sizeof sysres.path, "%s", path);
	if (sysres.answer == CFM_RESFORK_FAILED)
		snprintf(err, cap, "the fake cannot open the System file");
	return sysres.answer;
}

static enum cfm_resfork_status fake_open_resource_file(void *ctx, const char *path, int data_fork, char *err, size_t cap)
{
	FILE *f;

	(void)ctx;
	rf.seq = ++open_seq;
	rf.calls++;
	snprintf(rf.path, sizeof rf.path, "%s", path);
	rf.data_fork = data_fork;
	rf.guest_calls = call_count;
	f = fopen(path, "rb");
	rf.seen_length = 0;
	if (f != NULL) {
		rf.seen_length = fread(rf.seen, 1, sizeof rf.seen, f);
		fclose(f);
	}
	if (rf.answer == CFM_RESFORK_FAILED)
		snprintf(err, cap, "the fake cannot open it");
	return rf.answer;
}

/* The classic back end that cfm_main hands a file to when its data fork is not a PEF container: the real one is tested in
   tests/m68k-classic (check_launch.c). This one records the call and answers what the test says; the archive's stub is not pulled
   because this definition comes first. */
static struct {
	unsigned calls;
	char path[TMP_PATH];
	int has_file, wrapped;
	const struct cfm_host *host;
	int result;
	unsigned ndocuments;
	char first_document[TMP_PATH];
	int16_t first_vref;
	uint32_t first_type;
} cl;

/* cfrg 0 of the application's resource file: none here (check_launch.c has the real one) */
int classic_ppc_application(const char *path, const struct cfm_host *host, struct classic_ppc_range *ppc, FILE *err)
{
	(void)path; (void)host; (void)ppc; (void)err;
	return 0;
}

int classic_launch(const char *path, const struct cfm_file *file, const struct cfm_host *host, const struct cfm_app_files *documents,
	FILE *err, struct classic_ppc_range *ppc)
{
	(void)ppc;
	cl.calls++;
	cl.ndocuments = documents->count;
	snprintf(cl.first_document, sizeof cl.first_document, "%s", documents->count > 0 ? documents->file[0].path : "");
	cl.first_vref = documents->count > 0 ? documents->file[0].vref : 0;
	cl.first_type = documents->count > 0 ? documents->file[0].type : 0;
	snprintf(cl.path, sizeof cl.path, "%s", path);
	cl.has_file = file != NULL;
	cl.wrapped = file && file->wrapped;
	cl.host = host;
	if (cl.result != CLASSIC_LAUNCH_NOT_CLASSIC)
		fprintf(err, "classic: %s\n", path);
	return cl.result;
}

/* SetGestaltValue of the fake host: the calls, and how many guest calls had been made by the first */
static struct { uint32_t selector; int32_t value; unsigned guest_calls; } gestalt[2];
static unsigned gestalt_calls;
static int16_t gestalt_result;

static int16_t fake_set_gestalt(uint32_t selector, int32_t value)
{
	if (gestalt_calls < 2) {
		gestalt[gestalt_calls].selector = selector;
		gestalt[gestalt_calls].value = value;
		gestalt[gestalt_calls].guest_calls = call_count;
	}
	gestalt_calls++;
	return gestalt_result;
}

/* The File Manager of CarbonCore as the launcher finds it by name: a file that is there has the volume 5 and the Finder type 'TEXT' (the
   first four bytes of the Finder information, at offset 72 of the FSCatalogInfo), one named "missing" is not found */
static int32_t fake_path_make_ref(const char *path, void *ref, void *is_directory)
{
	(void)is_directory;
	memset(ref, 0, 80);
	snprintf(ref, 80, "%s", strrchr(path, '/') != NULL ? strrchr(path, '/') + 1 : path);
	return strstr(path, "missing") != NULL ? -43 : 0;
}

static int16_t fake_get_catalog_info(const void *ref, uint32_t which, void *info, void *name, void *spec, void *parent)
{
	uint8_t *p = info;
	const int16_t volume = 5;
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
	memcpy(p + 72, "TEXT", 4);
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

/* Each run maps in a range of its own: the ones before it are still mapped */
static void new_host(struct cfm_host *h)
{
	static uintptr_t hint = HINT;

	cfm_posix_init(&posix_state, hint, fake_call, h);
	hint += HINT_STEP;
	h->open_library = fake_open;
	h->lookup = fake_lookup;
	h->open_resource_file = fake_open_resource_file;
	h->open_system_resources = NULL;
	h->set_gestalt = NULL;
	permissive = 0;
	gestalt_calls = 0;
	gestalt_result = 0;
	h->find_routine = fake_find_routine;
	memset(&rf, 0, sizeof rf);
	memset(&sysres, 0, sizeof sysres);
	open_seq = 0;
	memset(&cl, 0, sizeof cl);
	cl.result = CLASSIC_LAUNCH_NOT_CLASSIC;
	memset(calls, 0, sizeof calls);
	memset(results, 0, sizeof results);
	call_count = 0;
}

/* cfm_main on a command line: its exit status; what it printed is in output */
static char output[1024];

static int run_args(int argc, char **argv, const struct cfm_host *h)
{
	FILE *f = tmpfile();
	int status = cfm_main(argc, argv, h, f);
	size_t n;

	rewind(f);
	n = fread(output, 1, sizeof output - 1, f);
	output[n] = 0;
	fclose(f);
	return status;
}

static int run(const char *path, const struct cfm_host *h)
{
	char *argv[3] = { "LaunchCFMApp", (char *)(uintptr_t)path, NULL };

	return run_args(path != NULL ? 2 : 1, argv, h);
}

static int said(const char *needle)
{
	return strstr(output, needle) != NULL;
}

static void test_command_line(void)
{
	struct cfm_host h;
	new_host(&h);
	CHECK("no file: exit 2 and the usage line", run(NULL, &h) == 2 && said("usage: LaunchCFMApp <file.pef>"));
	CHECK("nothing ran", call_count == 0);
}

/* What cfm_main says of a file it cannot use: the file name and the reason, on one line, and exit status 1 */
static void test_bad_files(void)
{
	struct cfm_host h;
	uint8_t pef[FX_MAX];
	char path[TMP_PATH], want[400];
	size_t len = fixture_build("hello", pef, sizeof pef);

	new_host(&h);
	snprintf(path, sizeof path, "%s/missing", tmp_dir);
	CHECK("a file that does not exist: exit 1, with its name and the reason",
		run(path, &h) == 1 && said(path) && said("cannot open: No such file or directory") && said("LaunchCFMApp: "));
	tmp_write("cut", pef, 20, path);
	snprintf(want, sizeof want, "LaunchCFMApp: %s: ", path);
	CHECK("a container cut after its tag is refused by libpef, with the file name",
		run(path, &h) == 1 && said(want) && !said("neither"));
	pef[33] = 200;  /* 200 sections: the table runs past the end of the file */
	tmp_write("badsections", pef, len, path);
	snprintf(want, sizeof want, "LaunchCFMApp: %s: ", path);
	CHECK("a container libpef refuses is refused with the file name, not as a wrong kind of file",
		run(path, &h) == 1 && said(want) && !said("neither"));
	CHECK("none of them ran anything", call_count == 0);
}

static void test_run(void)
{
	struct cfm_host h;
	uint8_t pef[FX_MAX], wrapped[MACBINARY_HEADER + FX_MAX + MACBINARY_TRAILER];
	char path[TMP_PATH];
	size_t len = fixture_build("hello", pef, sizeof pef);

	new_host(&h);
	results[0] = 0;
	tmp_write("hello.pef", pef, len, path);
	CHECK("hello: main's result 0 is exit 0", run(path, &h) == 0 && call_count == 1 && calls[0].arg == 0);
	CHECK("and the output is empty", output[0] == 0);

	new_host(&h);
	results[0] = 7;
	CHECK("main's result is the exit status", run(path, &h) == 7);

	tmp_write("hello.bin", wrapped, tmp_macbinary(wrapped, pef, len), path);
	new_host(&h);
	results[0] = 9;
	CHECK("the data fork of a MacBinary file runs the same", run(path, &h) == 9 && call_count == 1);
}

/* The resource fork is made current before anything of the application runs, from the file itself or from the fork a MacBinary
   file carries, and a fork that cannot be opened stops the launch */
static void test_resource_fork(void)
{
	struct cfm_host h;
	uint8_t pef[FX_MAX], rsrc[40], wrapped[MACBINARY_HEADER + FX_MAX + 128 + sizeof rsrc + MACBINARY_TRAILER];
	char path[TMP_PATH], want[400];
	size_t len = fixture_build("hello", pef, sizeof pef), wlen;
	unsigned i;

	new_host(&h);
	tmp_write("rf.pef", pef, len, path);
	rf.answer = CFM_RESFORK_OPENED;
	CHECK("a bare file: its fork is opened, by its path, and the application runs", run(path, &h) == 0 && call_count == 1
		&& rf.calls == 1 && strcmp(rf.path, path) == 0 && rf.data_fork == 0);
	CHECK("before any guest code ran", rf.guest_calls == 0);
	new_host(&h);
	rf.answer = CFM_RESFORK_NONE;
	CHECK("a file with no fork runs all the same", run(path, &h) == 0 && call_count == 1 && rf.calls == 1 && output[0] == 0);
	new_host(&h);
	rf.answer = CFM_RESFORK_FAILED;
	snprintf(want, sizeof want, "LaunchCFMApp: %s: the fake cannot open it\n", path);
	CHECK("a fork that cannot be opened is exit 1, with the file name and the reason, and nothing ran",
		run(path, &h) == 1 && strcmp(output, want) == 0 && call_count == 0);

	for (i = 0; i < sizeof rsrc; i++)
		rsrc[i] = (uint8_t)(0xA0 + i);
	wlen = tmp_macbinary_forked(wrapped, pef, len, rsrc, sizeof rsrc);
	tmp_write("rf.bin", wrapped, wlen, path);
	setenv("TMPDIR", tmp_dir, 1);
	new_host(&h);
	rf.answer = CFM_RESFORK_OPENED;
	CHECK("a MacBinary file: the fork it carries is opened as a data fork from a temporary file, and the application runs",
		run(path, &h) == 0 && call_count == 1 && rf.calls == 1 && rf.data_fork == 1 && strcmp(rf.path, path) != 0
		&& rf.guest_calls == 0);
	CHECK("which held the fork's bytes", rf.seen_length == sizeof rsrc && memcmp(rf.seen, rsrc, sizeof rsrc) == 0);
	CHECK("and stays while the fork is open", access(rf.path, F_OK) == 0);
	cfm_resfork_remove_temporaries();
	CHECK("and is gone when the temporaries are removed (at exit)", access(rf.path, F_OK) != 0);
	unsetenv("TMPDIR");

	new_host(&h);
	tmp_write("cut.bin", wrapped, wlen - MACBINARY_TRAILER - 1, path);
	rf.answer = CFM_RESFORK_OPENED;
	CHECK("a MacBinary file cut inside its fork is refused before the fork is opened", run(path, &h) == 1
		&& said("ends inside its resource fork") && rf.calls == 0 && call_count == 0);
	pef[33] = 200;
	tmp_write("badsections2.pef", pef, len, path);
	new_host(&h);
	rf.answer = CFM_RESFORK_OPENED;
	CHECK("a container that cannot be prepared does not open the fork", run(path, &h) == 1 && rf.calls == 0);
}

/* Darling's System resources are opened before the application's own fork, so that the application's is above them in the chain */
static void test_system_resources(void)
{
	struct cfm_host h;
	uint8_t pef[FX_MAX];
	char path[TMP_PATH], want[400];
	size_t len = fixture_build("hello", pef, sizeof pef);

	tmp_write("sys.pef", pef, len, path);
	new_host(&h);
	h.open_system_resources = fake_open_system_resources;
	sysres.answer = CFM_RESFORK_OPENED;
	rf.answer = CFM_RESFORK_OPENED;
	CHECK("a host with the System resources has them opened, from the fixed path, once, and the application runs",
		run(path, &h) == 0 && call_count == 1 && sysres.calls == 1 && strcmp(sysres.path, CFM_SYSTEM_RESOURCES_PATH) == 0
		&& output[0] == 0);
	CHECK("before the application's own fork", rf.calls == 1 && sysres.seq == 1 && rf.seq == 2);
	new_host(&h);
	h.open_system_resources = fake_open_system_resources;
	sysres.answer = CFM_RESFORK_OPENED;
	rf.answer = CFM_RESFORK_NONE;
	CHECK("also for an application with no fork", run(path, &h) == 0 && sysres.calls == 1 && rf.calls == 1);
	new_host(&h);
	h.open_system_resources = fake_open_system_resources;
	sysres.answer = CFM_RESFORK_NONE;
	rf.answer = CFM_RESFORK_OPENED;
	CHECK("a System file that is not there is a warning, and the application runs", run(path, &h) == 0 && call_count == 1
		&& said("warning: no System resources") && rf.calls == 1);
	new_host(&h);
	h.open_system_resources = fake_open_system_resources;
	sysres.answer = CFM_RESFORK_FAILED;
	rf.answer = CFM_RESFORK_OPENED;
	snprintf(want, sizeof want, "LaunchCFMApp: %s: the fake cannot open the System file\n", path);
	CHECK("a System file the Resource Manager refuses stops the launch before the application's fork", run(path, &h) == 1
		&& strcmp(output, want) == 0 && call_count == 0 && rf.calls == 0);
	new_host(&h);
	rf.answer = CFM_RESFORK_OPENED;
	CHECK("a host with no System resources launches as before", run(path, &h) == 0 && sysres.calls == 0 && output[0] == 0);
}

/* The Pascal string at a guest address, read from the memory the launcher mapped: the guest address is the host address */
static const uint8_t *guest(uint32_t address)
{
	return (const uint8_t *)(uintptr_t)address;
}

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void test_lifecycle(void)
{
	struct cfm_host h;
	uint8_t pef[FX_MAX];
	char path[TMP_PATH];
	size_t len = fixture_build("lifecycle", pef, sizeof pef);
	const uint8_t *block;

	tmp_write("lifecycle.pef", pef, len, path);
	new_host(&h);
	results[0] = 0x00010000u;  /* init: nonzero in the word, zero in the low 16 bits: success (GUESS L2) */
	results[1] = 3;            /* main */
	CHECK("lifecycle: exit status is main's", run(path, &h) == 3 && call_count == 2);
	CHECK("init was called before main, with a block, and main with 0", calls[0].arg != 0 && calls[1].arg == 0
		&& calls[0].tvect == calls[1].tvect + 8);
	block = guest(calls[0].arg);
	CHECK("the block says: context, closure and connection ids 1", be32(block) == 1 && be32(block + 4) == 1 && be32(block + 8) == 1);
	CHECK("in memory", be32(block + 12) == CFM_WHERE_IN_MEMORY);
	CHECK("the container is the file's bytes, where the block says", be32(block + 20) == len && memcmp(guest(be32(block + 16)), pef, len) == 0);
	CHECK("in place is false", block[24] == 0);
	CHECK("the name is the file's base name, a Pascal string",
		be32(block + 28) == calls[0].arg + 48 && guest(be32(block + 28))[0] == 13 && memcmp(guest(be32(block + 28)) + 1, "lifecycle.pef", 13) == 0);
	CHECK("the reserved words are 0", be32(block + 32) == 0 && be32(block + 36) == 0 && be32(block + 40) == 0 && be32(block + 44) == 0);
	cfm_posix_run_term();
	CHECK("term runs at exit, last, with 0", call_count == 3 && calls[2].tvect == calls[1].tvect + 16 && calls[2].arg == 0);

	/* the same file as the data fork of a MacBinary file: the block gives the guest address of the fork, not of the file */
	{
		uint8_t wrapped[MACBINARY_HEADER + FX_MAX + MACBINARY_TRAILER];

		tmp_write("lifecycle.bin", wrapped, tmp_macbinary(wrapped, pef, len), path);
		new_host(&h);
		CHECK("lifecycle in a MacBinary file runs", run(path, &h) == 0 && call_count == 2);
		block = guest(calls[0].arg);
		CHECK("its block says where the data fork is, and how long", be32(block + 20) == len
			&& memcmp(guest(be32(block + 16)), pef, len) == 0);
		CHECK("and the file name is the MacBinary file's", guest(be32(block + 28))[0] == 13
			&& memcmp(guest(be32(block + 28)) + 1, "lifecycle.bin", 13) == 0);
		cfm_posix_run_term();
	}

	new_host(&h);
	results[0] = 1;  /* init fails */
	results[1] = 5;
	CHECK("a failed init is exit 1 with its error and the file name", run(path, &h) == 1 && said(path)
		&& said("initialization routine failed (error 1)"));
	CHECK("main did not run", call_count == 1);
	cfm_posix_run_term();
	CHECK("and term is not registered", call_count == 1);

	new_host(&h);
	results[0] = 0xFFFFu;  /* -1 in the low 16 bits */
	CHECK("an init error of -1 is reported as -1", run(path, &h) == 1 && said("(error -1)"));
	cfm_posix_run_term();
}

static void test_fragment_refusals(void)
{
	struct cfm_host h;
	uint8_t pef[FX_MAX];
	char path[TMP_PATH];
	size_t len = fixture_build("missing-lib", pef, sizeof pef);

	new_host(&h);
	tmp_write("missing-lib.pef", pef, len, path);
	CHECK("a library with no Mach-O mapping: exit 1, named", run(path, &h) == 1 && said("NoSuchLib") && said(path));
	CHECK("nothing ran", call_count == 0);
	memcpy(pef + 8, "m68k", 4);  /* the architecture field: a CFM-68K container */
	tmp_write("m68k.pef", pef, len, path);
	CHECK("a CFM-68K container", run(path, &h) == 1 && said("CFM-68K"));
}

/* A file whose data fork is not a PEF container is the classic back end's to take (a classic CODE application has an empty data
   fork); a PEF container, CFM-68K ones included, never reaches it; and a file the back end does not take fails here as before */
static void test_classic_handoff(void)
{
	struct cfm_host h;
	uint8_t pef[FX_MAX], wrapped[MACBINARY_HEADER + FX_MAX + MACBINARY_TRAILER], text[] = "not a container";
	char path[TMP_PATH];
	size_t len = fixture_build("hello", pef, sizeof pef);

	new_host(&h);
	tmp_write("pef.pef", pef, len, path);
	CHECK("a PEF container runs and the classic back end is not asked", run(path, &h) == 0 && call_count == 1 && cl.calls == 0);
	new_host(&h);
	tmp_write("pef.bin", wrapped, tmp_macbinary(wrapped, pef, len), path);
	CHECK("so does a MacBinary file with one", run(path, &h) == 0 && call_count == 1 && cl.calls == 0);
	memcpy(pef + 8, "m68k", 4);
	new_host(&h);
	tmp_write("m68k.pef", pef, len, path);
	CHECK("a CFM-68K container stays on the CFM path, which refuses it for now", run(path, &h) == 1 && said("CFM-68K") && cl.calls == 0);

	new_host(&h);
	tmp_write("empty", NULL, 0, path);
	cl.result = 7;
	CHECK("an empty data fork goes to the classic back end, with the path and the host, and its status is the exit status",
		run(path, &h) == 7 && cl.calls == 1 && strcmp(cl.path, path) == 0 && !cl.has_file && cl.host == &h && said("classic: "));
	CHECK("nothing of the PEF path ran", call_count == 0 && rf.calls == 0);
	{
		char first[TMP_PATH], second[TMP_PATH];
		char *docs[4] = { "LaunchCFMApp", path, first, second };
		char *missing[3] = { "LaunchCFMApp", path, "/tmp/missing.txt" };

		tmp_write("first.txt", (const uint8_t *)"a", 1, first);
		tmp_write("second.txt", (const uint8_t *)"b", 1, second);
		cl.result = 7;
		CHECK("the paths after the file reach the classic back end as the documents to open, with the volume and type the File Manager has",
			run_args(4, docs, &h) == 7 && cl.ndocuments == 2 && strcmp(cl.first_document, first) == 0 && cl.first_vref == 5
			&& cl.first_type == 0x54455854u);
		CHECK("a command line with only the file gives it none", run(path, &h) == 7 && cl.ndocuments == 0);
		cl.calls = 0;
		CHECK("a document that is not there fails the launch before the back end is asked",
			run_args(3, missing, &h) == 1 && cl.calls == 0 && said("cannot open the document /tmp/missing.txt"));
		cl.calls = 1;  /* the checks below count the calls from the first one */
	}
	cl.result = CLASSIC_EXIT_RUN_LOOP_PENDING;
	CHECK("a pending run loop's status passes through", run(path, &h) == CLASSIC_EXIT_RUN_LOOP_PENDING && cl.calls == 2);
	cl.result = CLASSIC_LAUNCH_NOT_CLASSIC;
	CHECK("an empty file the back end does not take fails as before, with the file name", run(path, &h) == 1 && cl.calls == 3
		&& said(path) && said("empty file"));

	tmp_write("text", text, sizeof text, path);
	cl.result = 9;
	CHECK("a file that is not a container goes to the back end too", run(path, &h) == 9 && cl.calls == 4
		&& strcmp(cl.path, path) == 0 && !cl.has_file);
	cl.result = CLASSIC_LAUNCH_NOT_CLASSIC;
	CHECK("and fails as before when the back end does not take it", run(path, &h) == 1 && cl.calls == 5
		&& said("neither a PEF container nor a MacBinary file"));
	snprintf(path, sizeof path, "%s/missing", tmp_dir);
	cl.result = 9;
	CHECK("a file that does not exist fails before the back end is asked", run(path, &h) == 1 && cl.calls == 5 && said("cannot open"));
	cl.result = CLASSIC_LAUNCH_NOT_CLASSIC;

	tmp_write("nopef.bin", wrapped, tmp_macbinary(wrapped, text, sizeof text), path);
	CHECK("a MacBinary file whose data fork is not a container is offered to the back end with its unwrapped forks, then refused by libpef",
		run(path, &h) == 1 && cl.calls == 6 && cl.has_file && cl.wrapped && said(path) && !said("classic:"));
	CHECK("none of them ran anything", call_count == 0);
}

/* 'sysv' is 8.1 for a PowerPC program that does not import CarbonLib, set before the program runs, and for no other (GUESS Y3) */
static void test_sysv(void)
{
	struct cfm_host h;
	uint8_t pef[FX_MAX];
	char path[TMP_PATH];
	size_t len = fixture_build("hello", pef, sizeof pef);

	tmp_write("sysv.pef", pef, len, path);
	new_host(&h);
	h.set_gestalt = fake_set_gestalt;
	gestalt_result = 0;
	CHECK("an application of StdCLib: 'sysv' is set once, to 0x0810, before it runs",
		run(path, &h) == 0 && call_count == 1 && gestalt_calls == 1 && gestalt[0].selector == 0x73797376u
		&& gestalt[0].value == 0x0810 && gestalt[0].guest_calls == 0);

	/* an import library of the program's files: its initialization routine already sees the value */
	{
		static struct cfm_fragments table;
		static struct cfm_fragment library;
		static uint8_t image[FX_MAX];
		struct cfm_error e;

		new_host(&h);
		h.set_gestalt = fake_set_gestalt;
		len = fixture_build("lifecycle", image, sizeof image);
		CHECK("a library waits for its initialization", cfm_fragments_init(&table, &h)
			&& cfm_prepare(image, len, &h, &library, &e) == CFM_OK && cfm_fragments_add_library(&table, "Lib", &library) != NULL);
		cfm_main_set_fragments(&table);
		CHECK("'sysv' is set before it", run(path, &h) == 0 && call_count == 2 && calls[0].arg != 0 && gestalt_calls == 1 && gestalt[0].guest_calls == 0);
		cfm_main_set_fragments(NULL);
		cfm_posix_run_term();
	}

	new_host(&h);
	h.set_gestalt = fake_set_gestalt;
	h.bridge = fake_bridge;
	permissive = 1;
	len = fx_carbonlib(pef);
	tmp_write("sysv-carbon.pef", pef, len, path);
	CHECK("a CarbonLib application keeps Darling's value", run(path, &h) == 0 && call_count >= 1 && gestalt_calls == 0);

	new_host(&h);
	h.set_gestalt = fake_set_gestalt;
	h.runs_m68k = 1;
	h.m68k_stub = fake_m68k_stub;
	h.m68k_call0 = fake_call0;
	len = fixture_build("lifecycle", pef, sizeof pef);
	memcpy(pef + 8, "m68k", 4);
	tmp_write("sysv-m68k.pef", pef, len, path);
	CHECK("a CFM-68K application gets its answers from the classic layer, not from here", run(path, &h) == 0 && call_count >= 1 && gestalt_calls == 0);
	cfm_posix_run_term();

	new_host(&h);
	len = fixture_build("hello", pef, sizeof pef);
	tmp_write("sysv.pef", pef, len, path);
	CHECK("a host with no SetGestaltValue runs the program", run(path, &h) == 0 && call_count == 1 && gestalt_calls == 0);

	new_host(&h);
	h.set_gestalt = fake_set_gestalt;
	gestalt_result = -5552;
	CHECK("a refusal stops the launch before the program runs, and says Gestalt",
		run(path, &h) == 1 && gestalt_calls == 1 && call_count == 0 && said("SetGestaltValue") && said(path));
}

int main(void)
{
	if (!cfm_test_has_low_space(HINT))
		return 77;
	tmp_init("cfm_main");
	test_command_line();
	test_bad_files();
	test_run();
	test_resource_fork();
	test_system_resources();
	test_lifecycle();
	test_fragment_refusals();
	test_classic_handoff();
	test_sysv();
	tmp_cleanup();
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
