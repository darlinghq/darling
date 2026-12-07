// Copyright (C) 2026 Lubos Dolezel
//
// The agents of a user's session run as that user, with the user's HOME,
// USER, LOGNAME and SHELL, as the user's own launchd runs them on macOS, while
// daemons of the system domain run as root. Darling has one launchd, running as
// root, that hosts both, so it has to tell them apart:
//
// - a job a user submits or loads with launchctl, without a session type (the
//   user's launchd domain on macOS),
// - a job loaded with -S Aqua or LimitLoadToSessionType Aqua or Background,
// - a job SMJobSubmit puts in kSMDomainUserLaunchd
//
// run as the user; a job SMJobSubmit puts in kSMDomainSystemLaunchd runs as
// root, and a job naming its UserName keeps it.
//
// The test runs as the container's user (darling shell), not as root.
#include <CoreFoundation/CoreFoundation.h>
#include <ServiceManagement/ServiceManagement.h>
#include <errno.h>
#include <pwd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static char g_dir[] = "/tmp/agentuser.XXXXXX";

static void on_alarm(int sig)
{
	(void) sig;
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(1);
}

// The script every job runs: it writes its uid and environment to the file named by its argument.
static const char* const script = "#!/bin/sh\n{ echo \"uid=$(id -u)\"; echo \"HOME=$HOME\"; echo \"USER=$USER\"; echo \"LOGNAME=$LOGNAME\"; } > \"$1.tmp\"\nmv \"$1.tmp\" \"$1\"\n";

struct result
{
	char uid[32], home[1024], user[256], logname[256];
};

static void copy_value(char* line, const char* name, char* dest, size_t size)
{
	size_t len = strlen(name);
	if (strncmp(line, name, len) == 0 && line[len] == '=')
		snprintf(dest, size, "%s", line + len + 1);
}

// Waits for the job's output and parses it; false if it never came
static int read_result(const char* path, struct result* r)
{
	struct stat st;
	char line[1200];

	memset(r, 0, sizeof(*r));
	for (int i = 0; i < 150 && stat(path, &st) != 0; i++)
		usleep(100000);

	FILE* f = fopen(path, "r");
	if (!f)
		return 0;
	while (fgets(line, sizeof(line), f))
	{
		line[strcspn(line, "\n")] = 0;
		copy_value(line, "uid", r->uid, sizeof(r->uid));
		copy_value(line, "HOME", r->home, sizeof(r->home));
		copy_value(line, "USER", r->user, sizeof(r->user));
		copy_value(line, "LOGNAME", r->logname, sizeof(r->logname));
	}
	fclose(f);
	return 1;
}

static void check_runs_as(const char* what, const char* path, const struct passwd* pw)
{
	struct result r;
	char uid[32];

	snprintf(uid, sizeof(uid), "%u", (unsigned) pw->pw_uid);
	if (!read_result(path, &r))
	{
		printf("FAIL: %s: the job did not run\n", what);
		g_failures++;
		return;
	}
	// a daemon gets no login environment from launchd, only the uid is checked for root
	if (strcmp(r.uid, uid) != 0 || (pw->pw_uid != 0 && (strcmp(r.home, pw->pw_dir) != 0 ||
			strcmp(r.user, pw->pw_name) != 0 || strcmp(r.logname, pw->pw_name) != 0)))
	{
		printf("FAIL: %s: uid=%s HOME=%s USER=%s LOGNAME=%s, expected uid=%s HOME=%s USER=%s\n",
				what, r.uid, r.home, r.user, r.logname, uid, pw->pw_dir, pw->pw_name);
		g_failures++;
	}
	else
		printf("ok: %s runs as %s\n", what, pw->pw_name);
}

static void write_plist(const char* path, const char* label, const char* session, const char* scriptPath, const char* out)
{
	FILE* f = fopen(path, "w");
	CHECK(f != NULL);
	if (!f)
		return;
	fprintf(f, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
			"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
			"<plist version=\"1.0\"><dict>\n"
			"<key>Label</key><string>%s</string>\n", label);
	if (session)
		fprintf(f, "<key>LimitLoadToSessionType</key><string>%s</string>\n", session);
	fprintf(f, "<key>ProgramArguments</key><array><string>/bin/sh</string><string>%s</string><string>%s</string></array>\n"
			"<key>RunAtLoad</key><true/>\n"
			"</dict></plist>\n", scriptPath, out);
	fclose(f);
}

static void remove_job(const char* label)
{
	char cmd[256];
	snprintf(cmd, sizeof(cmd), "launchctl remove %s >/dev/null 2>&1", label);
	system(cmd);
}

static Boolean sm_submit(CFStringRef domain, const char* label, const char* scriptPath, const char* out)
{
	CFStringRef l = CFStringCreateWithCString(NULL, label, kCFStringEncodingUTF8);
	CFStringRef args[3] = {
		CFSTR("/bin/sh"),
		CFStringCreateWithCString(NULL, scriptPath, kCFStringEncodingUTF8),
		CFStringCreateWithCString(NULL, out, kCFStringEncodingUTF8),
	};
	CFArrayRef argv = CFArrayCreate(NULL, (const void**) args, 3, &kCFTypeArrayCallBacks);
	const void* keys[] = { CFSTR("Label"), CFSTR("ProgramArguments"), CFSTR("RunAtLoad") };
	const void* values[] = { l, argv, kCFBooleanTrue };
	CFDictionaryRef job = CFDictionaryCreate(NULL, keys, values, 3, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFErrorRef error = NULL;

	Boolean ok = SMJobSubmit(domain, job, NULL, &error);
	if (!ok)
	{
		printf("SMJobSubmit %s: error %ld\n", label, error ? (long) CFErrorGetCode(error) : 0L);
		if (error)
			CFRelease(error);
	}
	CFRelease(job);
	CFRelease(argv);
	CFRelease(args[1]);
	CFRelease(args[2]);
	CFRelease(l);
	return ok;
}

int main(void)
{
	char scriptPath[64], out[64], plist[64], label[64], cmd[512];
	int pid = (int) getpid();

	signal(SIGALRM, on_alarm);
	alarm(120);

	if (getuid() == 0)
	{
		printf("SKIP: run as the container's user, not as root\n");
		return 0;
	}
	struct passwd* me = getpwuid(getuid());
	CHECK(me != NULL);
	struct passwd* root = getpwuid(0);
	CHECK(root != NULL);
	if (!me || !root)
		return 1;
	struct passwd user = *me, superuser = *root;
	user.pw_name = strdup(me->pw_name);
	user.pw_dir = strdup(me->pw_dir);
	superuser.pw_name = strdup(root->pw_name);
	superuser.pw_dir = strdup(root->pw_dir);

	if (mkdtemp(g_dir) == NULL)
	{
		printf("FAIL: mkdtemp: %s\n", strerror(errno));
		return 1;
	}
	// the jobs that run as root write here too
	chmod(g_dir, 0777);
	snprintf(scriptPath, sizeof(scriptPath), "%s/job.sh", g_dir);
	FILE* f = fopen(scriptPath, "w");
	CHECK(f != NULL);
	if (!f)
		return 1;
	fputs(script, f);
	fclose(f);

	// launchctl submit, no session type
	snprintf(label, sizeof(label), "org.darlinghq.test.agentuser.submit.%d", pid);
	snprintf(out, sizeof(out), "%s/submit.out", g_dir);
	snprintf(cmd, sizeof(cmd), "launchctl submit -l %s -- /bin/sh %s %s", label, scriptPath, out);
	CHECK(system(cmd) == 0);
	check_runs_as("launchctl submit", out, &user);
	remove_job(label);

	// launchctl load of a plist without a session type
	snprintf(label, sizeof(label), "org.darlinghq.test.agentuser.load.%d", pid);
	snprintf(out, sizeof(out), "%s/load.out", g_dir);
	snprintf(plist, sizeof(plist), "%s/load.plist", g_dir);
	write_plist(plist, label, NULL, scriptPath, out);
	snprintf(cmd, sizeof(cmd), "launchctl load %s", plist);
	CHECK(system(cmd) == 0);
	check_runs_as("launchctl load", out, &user);
	remove_job(label);

	// launchctl load -S Aqua of an Aqua agent
	snprintf(label, sizeof(label), "org.darlinghq.test.agentuser.aqua.%d", pid);
	snprintf(out, sizeof(out), "%s/aqua.out", g_dir);
	snprintf(plist, sizeof(plist), "%s/aqua.plist", g_dir);
	write_plist(plist, label, "Aqua", scriptPath, out);
	snprintf(cmd, sizeof(cmd), "launchctl load -S Aqua %s", plist);
	CHECK(system(cmd) == 0);
	check_runs_as("launchctl load -S Aqua", out, &user);
	remove_job(label);

	// a Background agent
	snprintf(label, sizeof(label), "org.darlinghq.test.agentuser.bg.%d", pid);
	snprintf(out, sizeof(out), "%s/bg.out", g_dir);
	snprintf(plist, sizeof(plist), "%s/bg.plist", g_dir);
	write_plist(plist, label, "Background", scriptPath, out);
	snprintf(cmd, sizeof(cmd), "launchctl load -S Background %s", plist);
	CHECK(system(cmd) == 0);
	check_runs_as("launchctl load -S Background", out, &user);
	remove_job(label);

	// SMJobSubmit in the user's domain
	snprintf(label, sizeof(label), "org.darlinghq.test.agentuser.smuser.%d", pid);
	snprintf(out, sizeof(out), "%s/smuser.out", g_dir);
	CHECK(sm_submit(kSMDomainUserLaunchd, label, scriptPath, out));
	check_runs_as("SMJobSubmit(kSMDomainUserLaunchd)", out, &user);
	remove_job(label);

	// SMJobSubmit in the system domain: a daemon, which runs as root
	snprintf(label, sizeof(label), "org.darlinghq.test.agentuser.smsystem.%d", pid);
	snprintf(out, sizeof(out), "%s/smsystem.out", g_dir);
	CHECK(sm_submit(kSMDomainSystemLaunchd, label, scriptPath, out));
	check_runs_as("SMJobSubmit(kSMDomainSystemLaunchd)", out, &superuser);
	remove_job(label);

	snprintf(cmd, sizeof(cmd), "/bin/rm -rf %s", g_dir);
	system(cmd);

	if (g_failures)
	{
		printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	printf("PASSED\n");
	return 0;
}
