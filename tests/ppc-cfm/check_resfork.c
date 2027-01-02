/* SPDX-License-Identifier: GPL-3.0-only */
/* cfm_resfork_open (cfm_resfork.c, GUESS R1) on a fake host that records what it was asked to open: where the resource fork is for a bare
   file (the file's own, found by the Resource Manager) and for a MacBinary file (written to a temporary file that is a data-fork
   resource file and is gone again afterwards), and what happens when the host or the temporary directory refuses. */
#define _GNU_SOURCE
#include "cfm_resfork.h"
#include "cfm_test.h"
#include "cfm_tmp.h"

#include <dirent.h>
#include <limits.h>

static struct {
	unsigned calls;
	char path[TMP_PATH];
	int data_fork;
	uint8_t seen[256];  /* the first bytes of the file at path when the host was called (data_fork only) */
	size_t seen_length;
	enum cfm_resfork_status answer, sidecar_answer;
	unsigned stand_calls;  /* calls of __ResourceFileStandsFor */
	int stand_refnum;
	char stand_path[PATH_MAX];  /* a resolved path, which can be longer than the one the test made */
} fake;

enum { FAKE_CURRENT_RESFILE = 7 };

static int16_t fake_cur_res_file(void) { return FAKE_CURRENT_RESFILE; }

static int16_t fake_stands_for(int16_t refnum, const char *path)
{
	fake.stand_calls++;
	fake.stand_refnum = refnum;
	snprintf(fake.stand_path, sizeof fake.stand_path, "%s", path);
	return 0;
}

static cfm_routine fake_find(void *ctx, const char *name)
{
	(void)ctx;
	if (strcmp(name, "CurResFile") == 0)
		return (cfm_routine)fake_cur_res_file;
	if (strcmp(name, "__ResourceFileStandsFor") == 0)
		return (cfm_routine)fake_stands_for;
	return NULL;
}

static enum cfm_resfork_status fake_open(void *ctx, const char *path, int data_fork, char *err, size_t cap)
{
	FILE *f;
	enum cfm_resfork_status ans;

	(void)ctx;
	fake.calls++;
	snprintf(fake.path, sizeof fake.path, "%s", path);
	fake.data_fork = data_fork;
	fake.seen_length = 0;
	f = fopen(path, "rb");
	if (f != NULL) {
		fake.seen_length = fread(fake.seen, 1, sizeof fake.seen, f);
		fclose(f);
	}
	ans = data_fork && fake.calls > 1 ? fake.sidecar_answer : fake.answer;
	if (ans == CFM_RESFORK_FAILED)
		snprintf(err, cap, "the fake refuses");
	return ans;
}

static void new_host(struct cfm_host *h, enum cfm_resfork_status answer)
{
	memset(h, 0, sizeof *h);
	memset(&fake, 0, sizeof fake);
	h->open_resource_file = fake_open;
	h->find_routine = fake_find;
	fake.answer = answer;
}

static unsigned files_in(const char *dir)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	unsigned n = 0;

	while (d != NULL && (e = readdir(d)) != NULL)
		n += e->d_name[0] != '.';
	if (d != NULL)
		closedir(d);
	return n;
}

/* The application file is named by its resolved path (cfm_resfork.c), and the test's folder can be behind a symbolic link: macOS has
   $TMPDIR under /var, which is one. */
static int stands_for_file(const char *path)
{
	char real[PATH_MAX];

	return realpath(path, real) != NULL && fake.stand_calls == 1 && fake.stand_refnum == FAKE_CURRENT_RESFILE
		&& strcmp(fake.stand_path, real) == 0;
}

static void test_bare(void)
{
	struct cfm_host h;
	struct cfm_file file = { 0 };
	char err[100] = "";

	new_host(&h, CFM_RESFORK_OPENED);
	CHECK("a bare file's fork is opened as the resource fork of the file itself, by its path",
		cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_OPENED && fake.calls == 1
		&& strcmp(fake.path, "/the/app") == 0 && fake.data_fork == 0);
	CHECK("the fork of the file itself is not made to stand for the file: it is the file", fake.stand_calls == 0);
	new_host(&h, CFM_RESFORK_NONE);
	CHECK("a file with no fork is none, and not an error",
		cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_NONE && fake.calls == 1);
	new_host(&h, CFM_RESFORK_FAILED);
	CHECK("a host that fails is a failure, with its sentence",
		cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_FAILED && strcmp(err, "the fake refuses") == 0);
	file.wrapped = 1;
	new_host(&h, CFM_RESFORK_OPENED);
	CHECK("a MacBinary file with no fork is none, and its own attributes are not asked for",
		cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_NONE && fake.calls == 0);
	file.wrapped = 0;
	h.open_resource_file = NULL;
	CHECK("a host with no Resource Manager is none", cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_NONE);

	{
		char app[TMP_PATH], sidecar[TMP_PATH];
		uint8_t bytes[16] = { 1, 2, 3, 4 };

		tmp_write("sideapp", NULL, 0, app);
		tmp_write("sideapp.rsrc", bytes, sizeof bytes, sidecar);
		new_host(&h, CFM_RESFORK_NONE);
		fake.sidecar_answer = CFM_RESFORK_OPENED;
		CHECK("a bare file with no attribute and a .rsrc sidecar opens the sidecar as a data-fork resource file",
			cfm_resfork_open(app, NULL, &h, err, sizeof err) == CFM_RESFORK_OPENED && fake.calls == 2
			&& strcmp(fake.path, sidecar) == 0 && fake.data_fork == 1 && fake.seen_length == sizeof bytes);
		CHECK("and the open resource file stands for the application file, not for the sidecar (a program finds its own file's name "
			"and folder with PBGetFCBInfo on its resource file and opens it)",
			stands_for_file(app));
		{
			char link[TMP_PATH], linked[TMP_PATH + 16], real[PATH_MAX];

			snprintf(link, sizeof link, "%s/link", tmp_dir);
			snprintf(linked, sizeof linked, "%s/sideapp", link);
			new_host(&h, CFM_RESFORK_NONE);
			fake.sidecar_answer = CFM_RESFORK_OPENED;
			CHECK("an application reached through a symbolic link to its folder is named by its resolved path",
				symlink(".", link) == 0 && realpath(app, real) != NULL && strcmp(real, linked) != 0
				&& cfm_resfork_open(linked, NULL, &h, err, sizeof err) == CFM_RESFORK_OPENED
				&& strncmp(fake.path, linked, strlen(linked)) == 0 && stands_for_file(app));
			unlink(link);
		}
		new_host(&h, CFM_RESFORK_NONE);
		fake.sidecar_answer = CFM_RESFORK_NONE;
		CHECK("a .rsrc sidecar that is not a resource file is a failure",
			cfm_resfork_open(app, NULL, &h, err, sizeof err) == CFM_RESFORK_FAILED
			&& strcmp(err, "the .rsrc sidecar file is not a resource file") == 0);
		file.wrapped = 1;
		new_host(&h, CFM_RESFORK_NONE);
		CHECK("a MacBinary file with no fork ignores a .rsrc sidecar",
			cfm_resfork_open(app, &file, &h, err, sizeof err) == CFM_RESFORK_NONE && fake.calls == 0);
		unlink(app);
		unlink(sidecar);
	}
	{
		char longpath[4100];

		memset(longpath, 'a', 4092);
		longpath[0] = '/';
		longpath[4092] = 0;
		new_host(&h, CFM_RESFORK_NONE);
		CHECK("a path too long for a .rsrc sidecar fails explicitly",
			cfm_resfork_open(longpath, NULL, &h, err, sizeof err) == CFM_RESFORK_FAILED
			&& strcmp(err, "the application path is too long for a .rsrc sidecar") == 0);
	}
}

/* An AppleDouble header file (RFC 1740) of len bytes in b: a Finder info entry (9) and, if fork_len is not 0, a resource fork
   entry (2) of fork_len bytes after it, whose offset is moved by shift (to make one that lies outside the file) */
static size_t appledouble(uint8_t *b, uint32_t magic, const uint8_t *fork, uint32_t fork_len, uint32_t shift)
{
	uint16_t count = fork_len ? 2 : 1;
	size_t at = 26 + 12 * count, i;
	uint32_t desc[2][3] = { { 9, (uint32_t)at, 32 }, { 2, (uint32_t)at + 32 + shift, fork_len } };

	memset(b, 0, at + 32 + fork_len);
	for (i = 0; i < 4; i++)
		b[i] = (uint8_t)(magic >> (24 - 8 * i));
	b[5] = 2;  /* version 2 */
	b[24] = 0;
	b[25] = (uint8_t)count;
	for (i = 0; i < count; i++) {
		unsigned k;

		for (k = 0; k < 3; k++) {
			uint8_t *d = b + 26 + 12 * i + 4 * k;

			d[0] = (uint8_t)(desc[i][k] >> 24); d[1] = (uint8_t)(desc[i][k] >> 16);
			d[2] = (uint8_t)(desc[i][k] >> 8); d[3] = (uint8_t)desc[i][k];
		}
	}
	memcpy(b + at + 32, fork, fork_len);
	return at + 32 + fork_len;
}

static void test_appledouble(void)
{
	static const uint8_t fork[20] = { 0, 0, 1, 0, 0, 0, 1, 4, 'R', 'E', 'S', 'F' };
	uint8_t b[256];
	char app[TMP_PATH], sidecar[TMP_PATH], err[120] = "";
	struct cfm_host h;
	size_t len;

	setenv("TMPDIR", tmp_dir, 1);
	tmp_write("dblapp", NULL, 0, app);
	len = appledouble(b, 0x00051607u, fork, sizeof fork, 0);
	tmp_write("dblapp.rsrc", b, len, sidecar);
	new_host(&h, CFM_RESFORK_NONE);
	fake.sidecar_answer = CFM_RESFORK_OPENED;
	CHECK("an AppleDouble .rsrc sidecar gives its resource fork entry, as a data-fork resource file in a temporary file",
		cfm_resfork_open(app, NULL, &h, err, sizeof err) == CFM_RESFORK_OPENED && fake.calls == 2
		&& strcmp(fake.path, sidecar) != 0 && fake.data_fork == 1 && fake.seen_length == sizeof fork
		&& memcmp(fake.seen, fork, sizeof fork) == 0);
	CHECK("the open resource file stands for the application file, not for the temporary file",
		stands_for_file(app));
	CHECK("and the temporary file stays, as the path of the open resource file", files_in(tmp_dir) == 3);
	cfm_resfork_remove_temporaries();
	CHECK("until it is removed (at exit)", files_in(tmp_dir) == 2);
	new_host(&h, CFM_RESFORK_NONE);
	fake.sidecar_answer = CFM_RESFORK_NONE;
	CHECK("an AppleDouble resource fork that is not a resource file is a failure",
		cfm_resfork_open(app, NULL, &h, err, sizeof err) == CFM_RESFORK_FAILED
		&& strcmp(err, "the resource fork in the AppleDouble .rsrc sidecar file is not a resource file") == 0);

	len = appledouble(b, 0x00051600u, fork, sizeof fork, 0);
	tmp_write("dblapp.rsrc", b, len, sidecar);
	new_host(&h, CFM_RESFORK_NONE);
	fake.sidecar_answer = CFM_RESFORK_OPENED;
	CHECK("so does an AppleSingle one", cfm_resfork_open(app, NULL, &h, err, sizeof err) == CFM_RESFORK_OPENED
		&& fake.calls == 2 && fake.seen_length == sizeof fork && memcmp(fake.seen, fork, sizeof fork) == 0);

	len = appledouble(b, 0x00051607u, fork, 0, 0);
	tmp_write("dblapp.rsrc", b, len, sidecar);
	new_host(&h, CFM_RESFORK_NONE);
	fake.sidecar_answer = CFM_RESFORK_OPENED;
	CHECK("an AppleDouble sidecar with no resource fork entry is no fork, and nothing is opened",
		cfm_resfork_open(app, NULL, &h, err, sizeof err) == CFM_RESFORK_NONE && fake.calls == 1 && fake.stand_calls == 0);

	len = appledouble(b, 0x00051607u, fork, sizeof fork, 8);
	tmp_write("dblapp.rsrc", b, len, sidecar);
	new_host(&h, CFM_RESFORK_NONE);
	CHECK("a resource fork entry that runs past the end of the file is a failure",
		cfm_resfork_open(app, NULL, &h, err, sizeof err) == CFM_RESFORK_FAILED && fake.calls == 1
		&& strcmp(err, "the AppleDouble .rsrc sidecar file ends inside an entry") == 0);

	b[25] = 200;  /* more descriptors than the file holds */
	tmp_write("dblapp.rsrc", b, len, sidecar);
	new_host(&h, CFM_RESFORK_NONE);
	CHECK("so is an entry count larger than the descriptors in the file",
		cfm_resfork_open(app, NULL, &h, err, sizeof err) == CFM_RESFORK_FAILED && fake.calls == 1);
	cfm_resfork_remove_temporaries();
	unlink(app);
	unlink(sidecar);
	unsetenv("TMPDIR");
}

static void test_carried(void)
{
	struct cfm_host h;
	struct cfm_file file = { 0 };
	uint8_t fork[200];
	char err[100] = "", prefix[TMP_PATH];
	unsigned i;

	for (i = 0; i < sizeof fork; i++)
		fork[i] = (uint8_t)(i + 1);
	file.fork = fork;
	file.fork_length = sizeof fork;
	snprintf(prefix, sizeof prefix, "%s/LaunchCFMApp-", tmp_dir);
	setenv("TMPDIR", tmp_dir, 1);

	new_host(&h, CFM_RESFORK_OPENED);
	CHECK("a carried fork is opened, as a data fork, from a file in $TMPDIR and not the application's",
		cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_OPENED && fake.calls == 1
		&& fake.data_fork == 1 && strncmp(fake.path, prefix, strlen(prefix)) == 0);
	CHECK("the file held exactly the fork's bytes when the host looked", fake.seen_length == sizeof fork
		&& memcmp(fake.seen, fork, fake.seen_length) == 0);
	CHECK("the open resource file stands for the application file (a path that cannot be resolved is passed as it is)",
		fake.stand_calls == 1 && fake.stand_refnum == FAKE_CURRENT_RESFILE && strcmp(fake.stand_path, "/the/app") == 0);
	CHECK("and stays while the file is open", access(fake.path, F_OK) == 0 && files_in(tmp_dir) == 1);
	cfm_resfork_remove_temporaries();
	CHECK("and is gone when the temporaries are removed (at exit)", access(fake.path, F_OK) != 0 && files_in(tmp_dir) == 0);

	new_host(&h, CFM_RESFORK_FAILED);
	CHECK("a host that fails is a failure, with its sentence, and the file is gone too",
		cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_FAILED && strcmp(err, "the fake refuses") == 0
		&& files_in(tmp_dir) == 0 && fake.stand_calls == 0);
	new_host(&h, CFM_RESFORK_NONE);
	CHECK("a carried fork that is not a resource file is a failure, because the file said it had one",
		cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_FAILED
		&& strcmp(err, "the resource fork in the file is not a resource file") == 0 && files_in(tmp_dir) == 0);

	new_host(&h, CFM_RESFORK_OPENED);
	h.open_resource_file = NULL;
	CHECK("a host with no Resource Manager is none, and writes nothing",
		cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_NONE && files_in(tmp_dir) == 0);

	new_host(&h, CFM_RESFORK_OPENED);
	setenv("TMPDIR", "/no/such/directory", 1);
	CHECK("a temporary directory that does not exist is a failure, and the host is not asked",
		cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_FAILED && fake.calls == 0
		&& strstr(err, "cannot make a temporary file for the resource fork: ") == err);
	setenv("TMPDIR", "", 1);
	CHECK("an empty $TMPDIR is /tmp",
		cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_OPENED && strncmp(fake.path, "/tmp/LaunchCFMApp-", 18) == 0
		&& access(fake.path, F_OK) == 0);
	cfm_resfork_remove_temporaries();
	{
		char longdir[1100];

		memset(longdir, 'd', sizeof longdir - 1);
		longdir[sizeof longdir - 1] = 0;
		setenv("TMPDIR", longdir, 1);
		new_host(&h, CFM_RESFORK_OPENED);
		CHECK("a directory name too long for the path is a failure", cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_FAILED
			&& strcmp(err, "the temporary directory name is too long") == 0);
	}
	unsetenv("TMPDIR");
	new_host(&h, CFM_RESFORK_OPENED);
	CHECK("with no $TMPDIR it is /tmp too",
		cfm_resfork_open("/the/app", &file, &h, err, sizeof err) == CFM_RESFORK_OPENED && strncmp(fake.path, "/tmp/LaunchCFMApp-", 18) == 0);
	cfm_resfork_remove_temporaries();
}

static struct { unsigned calls; char path[TMP_PATH]; enum cfm_resfork_status answer; } sys;

static enum cfm_resfork_status fake_system(void *ctx, const char *path, char *err, size_t cap)
{
	(void)ctx;
	sys.calls++;
	snprintf(sys.path, sizeof sys.path, "%s", path);
	if (sys.answer == CFM_RESFORK_FAILED)
		snprintf(err, cap, "the fake refuses the System file");
	return sys.answer;
}

static void test_system(void)
{
	struct cfm_host h;
	char err[100] = "";

	memset(&h, 0, sizeof h);
	CHECK("a host with no Resource Manager has no System resources, and no complaint",
		cfm_system_resources_open("/sys/file", &h, err, sizeof err) == CFM_RESFORK_NONE && err[0] == 0);
	h.open_system_resources = fake_system;
	memset(&sys, 0, sizeof sys);
	sys.answer = CFM_RESFORK_OPENED;
	CHECK("the host is asked to open the path it was given, once, and the file is opened",
		cfm_system_resources_open("/sys/file", &h, err, sizeof err) == CFM_RESFORK_OPENED && sys.calls == 1
		&& strcmp(sys.path, "/sys/file") == 0);
	CHECK("the fixed path is the Resources directory of the Carbon framework",
		strcmp(CFM_SYSTEM_RESOURCES_PATH, "/System/Library/Frameworks/Carbon.framework/Versions/A/Resources/ClassicSystem.rsrc") == 0);
	sys.answer = CFM_RESFORK_NONE;
	CHECK("a file that is not there is none, with a sentence that names it",
		cfm_system_resources_open("/sys/file", &h, err, sizeof err) == CFM_RESFORK_NONE && strstr(err, "/sys/file is not there") != NULL);
	sys.answer = CFM_RESFORK_FAILED;
	CHECK("a refusal is a failure with the host's sentence",
		cfm_system_resources_open("/sys/file", &h, err, sizeof err) == CFM_RESFORK_FAILED
		&& strcmp(err, "the fake refuses the System file") == 0);
}

/* cfm_resfork_read: the bytes of the fork from the same places cfm_resfork_open looks in (the extended attribute is Darwin's, which this host
   does not have: com.apple.ResourceFork is not a Linux attribute name) */
static void test_read(void)
{
	static const uint8_t fork[20] = { 0, 0, 1, 0, 0, 0, 1, 4, 'R', 'E', 'S', 'F' };
	struct cfm_file file = { 0 };
	uint8_t b[256], *got;
	char app[TMP_PATH], sidecar[TMP_PATH];
	size_t len, got_length = 0;

	file.fork = fork;
	file.fork_length = sizeof fork;
	got = cfm_resfork_read("/the/app", &file, &got_length);
	CHECK("a carried fork is copied", got != NULL && got != fork && got_length == sizeof fork && memcmp(got, fork, sizeof fork) == 0);
	free(got);
	file.fork = NULL;
	file.wrapped = 1;
	CHECK("a MacBinary file with no fork has none, and a sidecar is not looked at", cfm_resfork_read("/the/app", &file, &got_length) == NULL);
	CHECK("a path with no fork and no sidecar has none", cfm_resfork_read("/no/such/app", NULL, &got_length) == NULL);

	tmp_write("readapp", NULL, 0, app);
	tmp_write("readapp.rsrc", fork, sizeof fork, sidecar);
	got = cfm_resfork_read(app, NULL, &got_length);
	CHECK("a .rsrc sidecar that is not an AppleDouble file is the fork as it is",
		got != NULL && got_length == sizeof fork && memcmp(got, fork, sizeof fork) == 0);
	free(got);
	len = appledouble(b, 0x00051607u, fork, sizeof fork, 0);
	tmp_write("readapp.rsrc", b, len, sidecar);
	got = cfm_resfork_read(app, NULL, &got_length);
	CHECK("an AppleDouble sidecar gives its resource fork entry",
		got != NULL && got_length == sizeof fork && memcmp(got, fork, sizeof fork) == 0);
	free(got);
	len = appledouble(b, 0x00051600u, fork, sizeof fork, 0);
	tmp_write("readapp.rsrc", b, len, sidecar);
	got = cfm_resfork_read(app, NULL, &got_length);
	CHECK("so does an AppleSingle one", got != NULL && got_length == sizeof fork && memcmp(got, fork, sizeof fork) == 0);
	free(got);
	len = appledouble(b, 0x00051607u, fork, 0, 0);
	tmp_write("readapp.rsrc", b, len, sidecar);
	CHECK("an AppleDouble sidecar with no resource fork entry has none", cfm_resfork_read(app, NULL, &got_length) == NULL);
	len = appledouble(b, 0x00051607u, fork, sizeof fork, 8);
	tmp_write("readapp.rsrc", b, len, sidecar);
	CHECK("a resource fork entry that runs past the end of the file has none", cfm_resfork_read(app, NULL, &got_length) == NULL);
	unlink(app);
	unlink(sidecar);
}

int main(void)
{
	tmp_init("cfm_resfork");
	test_bare();
	test_appledouble();
	test_carried();
	test_system();
	test_read();
	tmp_cleanup();
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
