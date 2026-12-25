// Copyright (C) 2026 Lubos Dolezel
//
// A user other than root manages the user's own jobs with launch_msg() and
// with SMJobSubmit()/SMJobRemove() of the user domain: a job the user submits
// is loaded, can be read back, stopped and removed. A job the user submits
// runs as the user even if it names UserName root (the key is ignored, as on
// macOS, observed on macOS 26.7.3); one limited to the System session is
// refused. A job of root, such as a system daemon, is not there for the user
// (ESRCH), and requests about launchd itself are refused.
//
// On macOS these requests reach the user's own launchd, which holds only the
// user's jobs; Darling's launchd hosts the user's sessions itself, so the same
// limits apply there. Run it in a shell of the container's user (not root).
//   launchd-user-launch-msg [<label of a root daemon>]
#include <CoreFoundation/CoreFoundation.h>
#include <ServiceManagement/ServiceManagement.h>
#include <launch.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(cond, ...) do { \
	if (!(cond)) { printf("FAIL: " __VA_ARGS__); printf("\n"); failures++; } \
} while (0)

// Sends a request and returns the errno launchd answered with (0 for a
// non-errno reply, which is handed back through *reply when asked for), or -1
// when launchd could not be reached.
static int request(const char *key, launch_data_t argument, launch_data_t *reply)
{
	launch_data_t message;
	if (argument) {
		message = launch_data_alloc(LAUNCH_DATA_DICTIONARY);
		launch_data_dict_insert(message, argument, key);
	} else {
		message = launch_data_new_string(key);
	}
	launch_data_t response = launch_msg(message);
	launch_data_free(message);
	if (!response)
		return -1;
	int result = 0;
	if (launch_data_get_type(response) == LAUNCH_DATA_ERRNO) {
		result = launch_data_get_errno(response);
		launch_data_free(response);
	} else if (reply) {
		*reply = response;
	} else {
		launch_data_free(response);
	}
	return result;
}

// A job that runs "sh -c <script>"
static launch_data_t job(const char *label, const char *user, const char *session, const char *script)
{
	launch_data_t job = launch_data_alloc(LAUNCH_DATA_DICTIONARY);
	launch_data_dict_insert(job, launch_data_new_string(label), LAUNCH_JOBKEY_LABEL);
	launch_data_t arguments = launch_data_alloc(LAUNCH_DATA_ARRAY);
	launch_data_array_set_index(arguments, launch_data_new_string("/bin/sh"), 0);
	launch_data_array_set_index(arguments, launch_data_new_string("-c"), 1);
	launch_data_array_set_index(arguments, launch_data_new_string(script), 2);
	launch_data_dict_insert(job, arguments, LAUNCH_JOBKEY_PROGRAMARGUMENTS);
	launch_data_dict_insert(job, launch_data_new_bool(true), LAUNCH_JOBKEY_RUNATLOAD);
	if (user)
		launch_data_dict_insert(job, launch_data_new_string(user), LAUNCH_JOBKEY_USERNAME);
	if (session)
		launch_data_dict_insert(job, launch_data_new_string(session), LAUNCH_JOBKEY_LIMITLOADTOSESSIONTYPE);
	return job;
}

static int job_pid(const char *label)
{
	launch_data_t reply = NULL;
	if (request(LAUNCH_KEY_GETJOB, launch_data_new_string(label), &reply) != 0 || !reply)
		return -1;
	launch_data_t pid = launch_data_get_type(reply) == LAUNCH_DATA_DICTIONARY ? launch_data_dict_lookup(reply, LAUNCH_JOBKEY_PID) : NULL;
	int result = pid && launch_data_get_type(pid) == LAUNCH_DATA_INTEGER ? (int)launch_data_get_integer(pid) : 0;
	launch_data_free(reply);
	return result;
}

static bool listed(const char *label)
{
	launch_data_t reply = NULL;
	if (request(LAUNCH_KEY_GETJOBS, NULL, &reply) != 0 || !reply)
		return false;
	bool found = launch_data_get_type(reply) == LAUNCH_DATA_DICTIONARY && launch_data_dict_lookup(reply, label) != NULL;
	launch_data_free(reply);
	return found;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	const char *daemon = argc > 1 ? argv[1] : "com.apple.notifyd";
	if (getuid() == 0) {
		printf("SKIP: written for a user other than root\n");
		return 0;
	}

	char label[128], other[128];
	snprintf(label, sizeof(label), "org.darlinghq.tests.user-launch-msg.%d", getpid());
	snprintf(other, sizeof(other), "org.darlinghq.tests.user-launch-msg.other.%d", getpid());

	// the user's own job
	CHECK(request(LAUNCH_KEY_SUBMITJOB, job(label, NULL, NULL, "sleep 600"), NULL) == 0, "submitting the user's job failed");
	int pid = 0;
	for (int i = 0; i < 50 && (pid = job_pid(label)) <= 0; i++)
		usleep(100000);
	CHECK(pid > 0, "the user's job isn't running (GETJOB pid %d)", pid);
	CHECK(listed(label), "GETJOBS doesn't list the user's job");
	CHECK(request(LAUNCH_KEY_STOPJOB, launch_data_new_string(label), NULL) == 0, "stopping the user's job failed");
	CHECK(request(LAUNCH_KEY_REMOVEJOB, launch_data_new_string(label), NULL) == 0, "removing the user's job failed");
	int gone = 0;
	for (int i = 0; i < 50 && (gone = request(LAUNCH_KEY_GETJOB, launch_data_new_string(label), NULL)) == 0; i++)
		usleep(100000);
	CHECK(gone == ESRCH, "the removed job is still there (GETJOB %d)", gone);

	// a job that names root runs as the user
	char directory[] = "/tmp/user-launch-msg.XXXXXX", output[64], script[160];
	if (mkdtemp(directory)) {
		snprintf(output, sizeof(output), "%s/uid", directory);
		snprintf(script, sizeof(script), "id -u > %s.new && mv %s.new %s; sleep 600", output, output, output);
		int err = request(LAUNCH_KEY_SUBMITJOB, job(other, "root", NULL, script), NULL);
		CHECK(err == 0, "submitting a job with UserName root failed (%d)", err);
		long uid = -1;
		for (int i = 0; i < 100 && uid < 0; i++) {
			FILE *f = fopen(output, "r");
			if (f) {
				if (fscanf(f, "%ld", &uid) != 1)
					uid = -1;
				fclose(f);
			} else {
				usleep(100000);
			}
		}
		CHECK(uid == (long)getuid(), "the job with UserName root ran as uid %ld, not %ld", uid, (long)getuid());
		CHECK(request(LAUNCH_KEY_REMOVEJOB, launch_data_new_string(other), NULL) == 0, "removing the job with UserName root failed");
		unlink(output);
		rmdir(directory);
	} else {
		CHECK(0, "mkdtemp failed");
	}

	// a job of the System session
	for (int i = 0; i < 50 && request(LAUNCH_KEY_GETJOB, launch_data_new_string(other), NULL) == 0; i++)
		usleep(100000);
	int err = request(LAUNCH_KEY_SUBMITJOB, job(other, NULL, "System", "sleep 600"), NULL);
	CHECK(err != 0, "a job of the System session was loaded");
	CHECK(request(LAUNCH_KEY_GETJOB, launch_data_new_string(other), NULL) == ESRCH, "a refused job was loaded");

	// a daemon of root
	CHECK(!listed(daemon), "GETJOBS lists the root daemon %s", daemon);
	err = request(LAUNCH_KEY_GETJOB, launch_data_new_string(daemon), NULL);
	CHECK(err == ESRCH, "GETJOB of the root daemon %s gave %d, not ESRCH", daemon, err);
	err = request(LAUNCH_KEY_STOPJOB, launch_data_new_string(daemon), NULL);
	CHECK(err == ESRCH, "stopping the root daemon %s gave %d, not ESRCH", daemon, err);
	err = request(LAUNCH_KEY_REMOVEJOB, launch_data_new_string(daemon), NULL);
	CHECK(err == ESRCH, "removing the root daemon %s gave %d, not ESRCH", daemon, err);
	// a request about launchd itself (harmless if it were served)
	err = request("UnsetUserEnvironment" /* launch_priv.h */, launch_data_new_string("DARLING_TESTS_NO_SUCH_VARIABLE"), NULL);
	CHECK(err != 0, "UNSETUSERENVIRONMENT was served");

	// ServiceManagement's user domain
	CFStringRef smLabel = CFStringCreateWithFormat(NULL, NULL, CFSTR("org.darlinghq.tests.user-smjob.%d"), getpid());
	CFStringRef arguments[] = { CFSTR("/bin/sleep"), CFSTR("600") };
	CFArrayRef argumentArray = CFArrayCreate(NULL, (const void **)arguments, 2, &kCFTypeArrayCallBacks);
	const void *keys[] = { CFSTR(LAUNCH_JOBKEY_LABEL), CFSTR(LAUNCH_JOBKEY_PROGRAMARGUMENTS) };
	const void *values[] = { smLabel, argumentArray };
	CFDictionaryRef smJob = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFErrorRef error = NULL;
	CHECK(SMJobSubmit(kSMDomainUserLaunchd, smJob, NULL, &error), "SMJobSubmit of the user domain failed");
	if (error) {
		CFRelease(error);
		error = NULL;
	}
	CFDictionaryRef copied = SMJobCopyDictionary(kSMDomainUserLaunchd, smLabel);
	CHECK(copied != NULL, "SMJobCopyDictionary doesn't find the submitted job");
	if (copied)
		CFRelease(copied);
	CHECK(SMJobRemove(kSMDomainUserLaunchd, smLabel, NULL, true, &error), "SMJobRemove of the user domain failed");
	if (error) {
		CFRelease(error);
		error = NULL;
	}
	copied = SMJobCopyDictionary(kSMDomainUserLaunchd, smLabel);
	CHECK(copied == NULL, "the removed job is still there");
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
