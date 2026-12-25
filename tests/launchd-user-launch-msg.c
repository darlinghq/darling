// Copyright (C) 2026 Lubos Dolezel
//
// What a user other than root gets from launch_msg() and ServiceManagement:
// - a job of the user's Aqua session runs as the user and is in the user's
//   list of jobs (GetJobs), as with the user's own launchd on macOS;
// - a daemon (no session, or the System session) runs as root, as in the
//   system domain. On macOS that needs an administrator's authorization;
//   Darling enforces none, as ServiceManagement grants every request;
// - the user reads, stops and removes either job, and reads a system daemon,
//   which isn't in the user's list of jobs;
// - requests that change launchd itself, such as UnsetUserEnvironment, are
//   refused;
// - SMJobSubmit and SMJobRemove work for the user and the system domain.
// Run it in a shell of the container's user (not root).
//   launchd-user-launch-msg [<label of a system daemon>]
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

static char directory[] = "/tmp/user-launch-msg.XXXXXX";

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

// A job, started at once, that writes the uid it runs as to <directory>/<name>
static launch_data_t job(const char *label, const char *session, const char *name)
{
	char script[256];
	snprintf(script, sizeof(script), "id -u > %s/%s.new && mv %s/%s.new %s/%s; sleep 600",
		directory, name, directory, name, directory, name);
	launch_data_t job = launch_data_alloc(LAUNCH_DATA_DICTIONARY);
	launch_data_dict_insert(job, launch_data_new_string(label), LAUNCH_JOBKEY_LABEL);
	launch_data_t arguments = launch_data_alloc(LAUNCH_DATA_ARRAY);
	launch_data_array_set_index(arguments, launch_data_new_string("/bin/sh"), 0);
	launch_data_array_set_index(arguments, launch_data_new_string("-c"), 1);
	launch_data_array_set_index(arguments, launch_data_new_string(script), 2);
	launch_data_dict_insert(job, arguments, LAUNCH_JOBKEY_PROGRAMARGUMENTS);
	launch_data_dict_insert(job, launch_data_new_bool(true), LAUNCH_JOBKEY_RUNATLOAD);
	if (session)
		launch_data_dict_insert(job, launch_data_new_string(session), LAUNCH_JOBKEY_LIMITLOADTOSESSIONTYPE);
	return job;
}

// The uid the job named `name` wrote, -1 if it wrote none in time
static long ran_as(const char *name)
{
	char path[128];
	snprintf(path, sizeof(path), "%s/%s", directory, name);
	for (int i = 0; i < 100; i++) {
		FILE *f = fopen(path, "r");
		if (f) {
			long uid = -1;
			if (fscanf(f, "%ld", &uid) != 1)
				uid = -1;
			fclose(f);
			unlink(path);
			return uid;
		}
		usleep(100000);
	}
	return -1;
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

static bool known(const char *label)
{
	launch_data_t reply = NULL;
	int err = request(LAUNCH_KEY_GETJOB, launch_data_new_string(label), &reply);
	if (reply)
		launch_data_free(reply);
	return err == 0;
}

// Removes the job and waits until launchd no longer knows it
static bool remove_job(const char *label)
{
	if (request(LAUNCH_KEY_REMOVEJOB, launch_data_new_string(label), NULL) != 0)
		return false;
	for (int i = 0; i < 50 && known(label); i++)
		usleep(100000);
	return !known(label);
}

static void submit_and_check(const char *label, const char *session, const char *name, long uid, bool in_list)
{
	int err = request(LAUNCH_KEY_SUBMITJOB, job(label, session, name), NULL);
	CHECK(err == 0, "submitting %s failed (%d)", name, err);
	long ran = ran_as(name);
	CHECK(ran == uid, "%s ran as uid %ld, not %ld", name, ran, uid);
	CHECK(known(label), "GetJob doesn't find %s", name);
	CHECK(listed(label) == in_list, "GetJobs %s %s", in_list ? "doesn't list" : "lists", name);
	CHECK(request(LAUNCH_KEY_STOPJOB, launch_data_new_string(label), NULL) == 0, "stopping %s failed", name);
	CHECK(remove_job(label), "removing %s failed", name);
}

static CFDictionaryRef sm_job(CFStringRef label)
{
	CFStringRef arguments[] = { CFSTR("/bin/sleep"), CFSTR("600") };
	CFArrayRef argumentArray = CFArrayCreate(NULL, (const void **)arguments, 2, &kCFTypeArrayCallBacks);
	const void *keys[] = { CFSTR(LAUNCH_JOBKEY_LABEL), CFSTR(LAUNCH_JOBKEY_PROGRAMARGUMENTS) };
	const void *values[] = { label, argumentArray };
	CFDictionaryRef job = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(argumentArray);
	return job;
}

static void sm_check(CFStringRef domain, const char *what)
{
	CFStringRef label = CFStringCreateWithFormat(NULL, NULL, CFSTR("org.darlinghq.tests.user-smjob.%s.%d"), what, getpid());
	CFDictionaryRef job = sm_job(label);
	CFErrorRef error = NULL;
	CHECK(SMJobSubmit(domain, job, NULL, &error), "SMJobSubmit of the %s domain failed", what);
	if (error) {
		CFRelease(error);
		error = NULL;
	}
	CFDictionaryRef copied = SMJobCopyDictionary(domain, label);
	CHECK(copied != NULL, "SMJobCopyDictionary doesn't find the job of the %s domain", what);
	if (copied)
		CFRelease(copied);
	CHECK(SMJobRemove(domain, label, NULL, true, &error), "SMJobRemove of the %s domain failed", what);
	if (error)
		CFRelease(error);
	copied = SMJobCopyDictionary(domain, label);
	CHECK(copied == NULL, "the removed job of the %s domain is still there", what);
	if (copied)
		CFRelease(copied);
	CFRelease(job);
	CFRelease(label);
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	const char *daemon = argc > 1 ? argv[1] : "com.apple.notifyd";
	if (getuid() == 0) {
		printf("SKIP: written for a user other than root\n");
		return 0;
	}
	if (!mkdtemp(directory)) {
		printf("FAIL: mkdtemp\n");
		return 1;
	}

	char label[128];
	snprintf(label, sizeof(label), "org.darlinghq.tests.user-launch-msg.agent.%d", getpid());
	submit_and_check(label, "Aqua", "agent", (long)getuid(), true);
	snprintf(label, sizeof(label), "org.darlinghq.tests.user-launch-msg.daemon.%d", getpid());
	submit_and_check(label, NULL, "daemon", 0, false);
	snprintf(label, sizeof(label), "org.darlinghq.tests.user-launch-msg.system.%d", getpid());
	submit_and_check(label, "System", "system-daemon", 0, false);

	CHECK(!listed(daemon), "GetJobs lists the system daemon %s", daemon);
	CHECK(known(daemon), "GetJob doesn't find the system daemon %s", daemon);

	// a request about launchd itself (harmless if it were served)
	int err = request("UnsetUserEnvironment" /* launch_priv.h */, launch_data_new_string("DARLING_TESTS_NO_SUCH_VARIABLE"), NULL);
	CHECK(err == EPERM, "UnsetUserEnvironment gave %d, not EPERM", err);

	sm_check(kSMDomainUserLaunchd, "user");
	sm_check(kSMDomainSystemLaunchd, "system");

	rmdir(directory);
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
