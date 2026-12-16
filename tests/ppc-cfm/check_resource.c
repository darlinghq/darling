/* SPDX-License-Identifier: GPL-3.0-only */
/* cfm_rm_open (cfm_resource.c) over fakes of the Resource Manager's routines, which record the arguments of each call: the
   order of the calls and what they were given for the resource fork and for a data fork, and how each error is reported. */
#include "cfm_resource.h"
#include "cfm_test.h"

enum { MAX_LOG = 16 };

static char log_names[MAX_LOG][32];
static unsigned log_count;
static const char *last_path;
static int fsopen_perm, open_resource_perm, used_refnum;
static unsigned name_length_seen;
static uint16_t first_unit_seen;

/* what the fakes return */
static int32_t make_ref_result;
static int16_t open_res_file_result, res_error_result, forkname_result, open_resource_result, refnum_given;
static const char *missing;

static void note(const char *name)
{
	if (log_count < MAX_LOG)
		snprintf(log_names[log_count++], sizeof log_names[0], "%s", name);
}

struct fsref { uint8_t hidden[80]; };
struct forkname { uint16_t length; uint16_t unicode[255]; };

static int32_t fake_path_make_ref(const uint8_t *path, struct fsref *ref, uint8_t *is_dir)
{
	note("FSPathMakeRef");
	last_path = (const char *)path;
	memset(ref, 0x5A, sizeof *ref);
	CHECK("the directory flag is not asked for", is_dir == NULL);
	return make_ref_result;
}

static int16_t fake_open_res_file(const struct fsref *ref, int8_t perm)
{
	note("FSOpenResFile");
	fsopen_perm = perm;
	CHECK("FSOpenResFile gets the reference FSPathMakeRef made", ref->hidden[0] == 0x5A && ref->hidden[79] == 0x5A);
	return open_res_file_result;
}

static int16_t fake_get_data_fork_name(struct forkname *name)
{
	note("FSGetDataForkName");
	name->length = 4;
	name->unicode[0] = 0x6444;  /* a name of four units, which the test checks arrive whole */
	return forkname_result;
}

static int16_t fake_open_resource_file(const struct fsref *ref, uint32_t length, const uint16_t *name, int8_t perm, int16_t *refnum)
{
	note("FSOpenResourceFile");
	open_resource_perm = perm;
	name_length_seen = length;
	first_unit_seen = name[0];
	CHECK("FSOpenResourceFile gets the same reference", ref->hidden[0] == 0x5A);
	*refnum = refnum_given;
	return open_resource_result;
}

static void fake_use_res_file(int16_t refnum)
{
	note("UseResFile");
	used_refnum = refnum;
}

static int16_t fake_res_error(void)
{
	note("ResError");
	return res_error_result;
}

static cfm_rm_fn find(void *ctx, const char *name)
{
	(void)ctx;
	if (missing != NULL && strcmp(name, missing) == 0)
		return NULL;
	if (strcmp(name, "FSPathMakeRef") == 0) return (cfm_rm_fn)fake_path_make_ref;
	if (strcmp(name, "FSOpenResFile") == 0) return (cfm_rm_fn)fake_open_res_file;
	if (strcmp(name, "FSGetDataForkName") == 0) return (cfm_rm_fn)fake_get_data_fork_name;
	if (strcmp(name, "FSOpenResourceFile") == 0) return (cfm_rm_fn)fake_open_resource_file;
	if (strcmp(name, "UseResFile") == 0) return (cfm_rm_fn)fake_use_res_file;
	if (strcmp(name, "ResError") == 0) return (cfm_rm_fn)fake_res_error;
	return NULL;
}

static void reset(void)
{
	log_count = 0;
	last_path = NULL;
	fsopen_perm = open_resource_perm = used_refnum = 0;
	name_length_seen = 0;
	first_unit_seen = 0;
	make_ref_result = 0;
	open_res_file_result = 7;
	res_error_result = 0;
	forkname_result = 0;
	open_resource_result = 0;
	refnum_given = 12;
	missing = NULL;
}

static int logged(const char *a, const char *b, const char *c, const char *d)
{
	const char *want[4] = { a, b, c, d };
	unsigned i, n = 0;

	for (i = 0; i < 4; i++)
		n += want[i] != NULL;
	if (log_count != n)
		return 0;
	for (i = 0; i < n; i++)
		if (strcmp(log_names[i], want[i]) != 0)
			return 0;
	return 1;
}

static enum cfm_resfork_status rm_open(const char *path, int data_fork, char *err)
{
	return cfm_rm_open(find, NULL, path, data_fork, err, 100);
}

static void test_resource_fork(void)
{
	char err[100] = "";

	reset();
	CHECK("the resource fork: a reference to the path, then FSOpenResFile read-only", rm_open("/the/app", 0, err) == CFM_RESFORK_OPENED
		&& logged("FSPathMakeRef", "FSOpenResFile", NULL, NULL) && strcmp(last_path, "/the/app") == 0 && fsopen_perm == 1);
	CHECK("and nothing else: FSOpenResFile makes the file current by itself", used_refnum == 0);
	reset();
	open_res_file_result = -1;
	res_error_result = -39;
	CHECK("eofErr, the Resource Manager's word for a fork that is not there, is none",
		rm_open("/the/app", 0, err) == CFM_RESFORK_NONE && logged("FSPathMakeRef", "FSOpenResFile", "ResError", NULL));
	reset();
	open_res_file_result = -1;
	res_error_result = -54;
	CHECK("another error is a failure that says which", rm_open("/the/app", 0, err) == CFM_RESFORK_FAILED && strstr(err, "error -54") != NULL);
	reset();
	open_res_file_result = -1;
	res_error_result = 0;
	CHECK("a file that was not opened with no error is a failure too", rm_open("/the/app", 0, err) == CFM_RESFORK_FAILED
		&& strstr(err, "reports no error") != NULL);
	reset();
	make_ref_result = -43;
	CHECK("a path that makes no reference is a failure, and nothing is opened", rm_open("/the/app", 0, err) == CFM_RESFORK_FAILED
		&& strstr(err, "error -43") != NULL && logged("FSPathMakeRef", NULL, NULL, NULL));
}

static void test_data_fork(void)
{
	char err[100] = "";

	reset();
	CHECK("a data fork: the name of the data fork, FSOpenResourceFile read-only with it, then UseResFile of what it gave",
		rm_open("/tmp/x", 1, err) == CFM_RESFORK_OPENED
		&& logged("FSPathMakeRef", "FSGetDataForkName", "FSOpenResourceFile", "UseResFile"));
	CHECK("with the name's length and units", name_length_seen == 4 && first_unit_seen == 0x6444 && open_resource_perm == 1);
	CHECK("and the file it opened is the one made current", used_refnum == 12);
	reset();
	open_resource_result = -39;
	CHECK("a data fork that is not a resource file is none, and nothing is made current", rm_open("/tmp/x", 1, err) == CFM_RESFORK_NONE
		&& used_refnum == 0);
	reset();
	open_resource_result = -108;
	CHECK("another error is a failure that says which", rm_open("/tmp/x", 1, err) == CFM_RESFORK_FAILED && strstr(err, "error -108") != NULL
		&& used_refnum == 0);
	reset();
	forkname_result = -50;
	CHECK("a data fork name that cannot be had is a failure, and nothing is opened", rm_open("/tmp/x", 1, err) == CFM_RESFORK_FAILED
		&& strstr(err, "error -50") != NULL && logged("FSPathMakeRef", "FSGetDataForkName", NULL, NULL));
}

static void test_system(void)
{
	char err[100] = "";

	reset();
	CHECK("a System file: a reference, the data fork name, FSOpenResourceFile read-only, and no UseResFile",
		cfm_rm_open_system(find, NULL, "/sys/file", err, sizeof err) == CFM_RESFORK_OPENED
		&& logged("FSPathMakeRef", "FSGetDataForkName", "FSOpenResourceFile", NULL) && strcmp(last_path, "/sys/file") == 0
		&& open_resource_perm == 1 && name_length_seen == 4 && used_refnum == 0);
	reset();
	make_ref_result = -43;
	CHECK("a file that is not there (fnfErr) is none and nothing is opened", cfm_rm_open_system(find, NULL, "/sys/file", err, sizeof err)
		== CFM_RESFORK_NONE && logged("FSPathMakeRef", NULL, NULL, NULL));
	reset();
	make_ref_result = -50;
	CHECK("another error making the reference is a failure that says which",
		cfm_rm_open_system(find, NULL, "/sys/file", err, sizeof err) == CFM_RESFORK_FAILED && strstr(err, "error -50") != NULL);
	reset();
	open_resource_result = -39;
	CHECK("a file that is not a resource file (eofErr) is none", cfm_rm_open_system(find, NULL, "/sys/file", err, sizeof err)
		== CFM_RESFORK_NONE);
	reset();
	open_resource_result = -108;
	CHECK("another error of FSOpenResourceFile is a failure that says which",
		cfm_rm_open_system(find, NULL, "/sys/file", err, sizeof err) == CFM_RESFORK_FAILED && strstr(err, "error -108") != NULL);
	reset();
	missing = "FSOpenResourceFile";
	CHECK("a routine the images do not have is a failure that names it", cfm_rm_open_system(find, NULL, "/sys/file", err, sizeof err)
		== CFM_RESFORK_FAILED && strcmp(err, "FSOpenResourceFile is not in CarbonCore") == 0 && log_count == 0);
}

static void test_missing(void)
{
	static const char *const names[] = { "FSPathMakeRef", "FSOpenResFile", "FSGetDataForkName", "FSOpenResourceFile", "UseResFile",
		"ResError" };
	char err[100], want[100];
	unsigned i;

	for (i = 0; i < sizeof names / sizeof names[0]; i++) {
		reset();
		missing = names[i];
		snprintf(want, sizeof want, "%s is not in CarbonCore", names[i]);
		CHECK("a routine the images do not have is a failure that names it, whichever fork, and nothing is called",
			rm_open("/the/app", 0, err) == CFM_RESFORK_FAILED && strcmp(err, want) == 0 && log_count == 0
			&& rm_open("/the/app", 1, err) == CFM_RESFORK_FAILED && strcmp(err, want) == 0 && log_count == 0);
	}
}

int main(void)
{
	test_resource_fork();
	test_data_fork();
	test_system();
	test_missing();
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
