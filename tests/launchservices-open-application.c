// Guest test: LSOpenApplication() starts the application with the requested arguments and environment, outside the
// caller's session and leading a process group of its own. The public documentation of LSApplicationParameters says
// argv holds the arguments passed to main() and environment holds variables to set in the launched process. The
// session, the process group and the handling of unusual entries are not documented; they were observed on macOS
// 10.14.4 and 26.7.3 (see the QUIRK notes in LaunchServices.cpp).
//
// The test is its own application: it copies its executable into a bundle and launches the bundle. The launched
// copy (recognised by LS_TEST_REPORT in its environment) writes what it sees into the report file and exits.
// Compile in the guest: clang tests/launchservices-open-application.c -framework CoreServices -o /tmp/ls-open-application
#include <CoreServices/CoreServices.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static int failures;

#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); failures++; } } while (0)

static void report_mode(const char *path, int argc, char **argv)
{
	FILE *f = fopen(path, "w");
	if (!f)
		_exit(2);
	fprintf(f, "pid=%d\nsid=%d\npgid=%d\n", (int) getpid(), (int) getsid(0), (int) getpgrp());
	for (int i = 0; i < argc; i++)
		fprintf(f, "argv=%s\n", argv[i]);
	for (char **e = environ; *e; e++)
		fprintf(f, "env=%s\n", *e);
	fclose(f);
	_exit(0);
}

static int copy_file(const char *from, const char *to)
{
	int in = open(from, O_RDONLY), out = open(to, O_WRONLY | O_CREAT | O_TRUNC, 0755);
	char buf[65536];
	ssize_t n;

	if (in < 0 || out < 0)
		return -1;
	while ((n = read(in, buf, sizeof(buf))) > 0)
		if (write(out, buf, n) != n)
			return -1;
	close(in);
	close(out);
	return n == 0 ? 0 : -1;
}

static void make_bundle(const char *dir, char *app, size_t appsize)
{
	char path[PATH_MAX], self[PATH_MAX];
	uint32_t size = sizeof(self);
	FILE *plist;

	snprintf(app, appsize, "%s/Test.app", dir);
	snprintf(path, sizeof(path), "%s/Contents", app);
	mkdir(app, 0755);
	mkdir(path, 0755);
	snprintf(path, sizeof(path), "%s/Contents/MacOS", app);
	mkdir(path, 0755);
	_NSGetExecutablePath(self, &size);
	snprintf(path, sizeof(path), "%s/Contents/MacOS/Test", app);
	if (copy_file(self, path) != 0) {
		printf("FAIL: could not copy the test executable into the bundle\n");
		exit(1);
	}
	snprintf(path, sizeof(path), "%s/Contents/Info.plist", app);
	plist = fopen(path, "w");
	fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
		"<plist version=\"1.0\"><dict>"
		"<key>CFBundleExecutable</key><string>Test</string>"
		"<key>CFBundleIdentifier</key><string>org.example.lsopenapplication.test</string>"
		"<key>CFBundlePackageType</key><string>APPL</string>"
		"</dict></plist>\n", plist);
	fclose(plist);
}

// The report of one launch: the lines of the report file, or NULL when the launched application never wrote it
static char *launch(const FSRef *ref, CFArrayRef args, CFDictionaryRef env, const char *report, pid_t *pid)
{
	LSApplicationParameters params = {
		.version = 0, .flags = kLSLaunchNewInstance, .application = ref, .argv = args, .environment = env };
	ProcessSerialNumber psn = { 0, 0 };
	OSStatus status = LSOpenApplication(&params, &psn);
	static char text[262144];
	int fd = -1, tries, waited;

	if (status != noErr) {
		printf("FAIL: LSOpenApplication returned %d\n", (int) status);
		failures++;
		return NULL;
	}
	*pid = (pid_t) psn.lowLongOfPSN;
	for (tries = 0; tries < 100; tries++) {
		struct stat st;
		if (stat(report, &st) == 0 && st.st_size > 0 && waitpid(*pid, &waited, WNOHANG) == *pid) {
			fd = open(report, O_RDONLY);
			break;
		}
		usleep(100 * 1000);
	}
	if (fd < 0) {
		printf("FAIL: the launched application did not report\n");
		failures++;
		kill(*pid, SIGKILL);
		waitpid(*pid, NULL, 0);
		return NULL;
	}
	ssize_t n = read(fd, text, sizeof(text) - 1);
	close(fd);
	text[n > 0 ? n : 0] = 0;
	return text;
}

static int has_line(const char *text, const char *line)
{
	char pattern[1024];

	snprintf(pattern, sizeof(pattern), "\n%s\n", line);
	// the report starts with a line, so look at it with a leading newline
	char *padded = malloc(strlen(text) + 2);
	padded[0] = '\n';
	strcpy(padded + 1, text);
	int found = strstr(padded, pattern) != NULL;
	free(padded);
	return found;
}

static int number(const char *text, const char *name)
{
	size_t len = strlen(name);

	for (const char *p = text; (p = strstr(p, name)); p++)
		if (p == text || p[-1] == '\n')
			return atoi(p + len);
	return -1;
}

int main(int argc, char **argv)
{
	const char *report_path = getenv("LS_TEST_REPORT");

	if (report_path)
		report_mode(report_path, argc, argv);

	char dir[] = "/tmp/ls-open-application-XXXXXX", app[PATH_MAX], report[PATH_MAX], line[PATH_MAX + 32];
	FSRef ref;
	pid_t pid;
	char *text;

	if (!mkdtemp(dir)) {
		printf("FAIL: mkdtemp\n");
		return 1;
	}
	make_bundle(dir, app, sizeof(app));
	snprintf(report, sizeof(report), "%s/report", dir);
	if (FSPathMakeRef((const UInt8 *) app, &ref, NULL) != noErr) {
		printf("FAIL: FSPathMakeRef\n");
		return 1;
	}

	// Variables of the caller that the launched application keeps, and one the request replaces. That the rest of the
	// caller's environment stays is a choice of this implementation (a prefix has no launchd environment to start
	// from); the documentation only says the dictionary holds variables to set.
	setenv("LS_TEST_CALLER_ONLY", "kept", 1);
	setenv("LS_TEST_OVERRIDE", "old", 1);

	// a request with arguments and a few variables
	CFStringRef argv_values[] = { CFSTR("Test"), CFSTR("--flag"), CFSTR("two words") };
	CFArrayRef args = CFArrayCreate(NULL, (const void **) argv_values, 3, &kCFTypeArrayCallBacks);
	CFStringRef keys[] = { CFSTR("LS_TEST_REPORT"), CFSTR("LS_TEST_OVERRIDE"), CFSTR("LS_TEST_REQUESTED") };
	CFStringRef values[3];
	values[0] = CFStringCreateWithCString(NULL, report, kCFStringEncodingUTF8);
	values[1] = CFSTR("new");
	values[2] = CFSTR("requested");
	CFDictionaryRef env = CFDictionaryCreate(NULL, (const void **) keys, (const void **) values, 3,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

	text = launch(&ref, args, env, report, &pid);
	if (text) {
		CHECK(has_line(text, "argv=--flag"), "a requested argument is passed to main()");
		CHECK(has_line(text, "argv=two words"), "a requested argument with a space is passed as one argument");
		CHECK(has_line(text, "env=LS_TEST_REQUESTED=requested"), "a requested variable is set");
		CHECK(has_line(text, "env=LS_TEST_OVERRIDE=new"), "a requested variable replaces the caller's value");
		CHECK(!has_line(text, "env=LS_TEST_OVERRIDE=old"), "the caller's value of a replaced variable is gone");
		CHECK(has_line(text, "env=LS_TEST_CALLER_ONLY=kept"), "a variable the request does not name keeps the caller's value");
		snprintf(line, sizeof(line), "env=PATH=%s", getenv("PATH") ? getenv("PATH") : "");
		CHECK(getenv("PATH") && has_line(text, line), "PATH of the caller is kept");
		CHECK(number(text, "pid=") == (int) pid, "the reported process is the launched one");
		CHECK(number(text, "sid=") != (int) getsid(0), "the application is not in the caller's session");
		CHECK(number(text, "pgid=") == (int) pid, "the application leads a process group of its own");
	}
	unlink(report);

	// An entry whose value is not a string is skipped, an empty name is a paramErr, and a name with '=' is
	// passed on as it is (macOS 10.14.4; see the QUIRK note at mergeEnvironment in LaunchServices.cpp).
	{
		int one = 1;
		CFNumberRef number_value = CFNumberCreate(NULL, kCFNumberIntType, &one);
		CFStringRef bad_keys[] = { CFSTR("LS_TEST_REPORT"), CFSTR("LS_TEST_NUMBER"), CFSTR("LS_TEST_A=B") };
		const void *bad_values[] = { values[0], number_value, CFSTR("x") };
		CFDictionaryRef bad = CFDictionaryCreate(NULL, (const void **) bad_keys, bad_values, 3,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		text = launch(&ref, NULL, bad, report, &pid);
		if (text) {
			CHECK(!strstr(text, "env=LS_TEST_NUMBER="), "a variable whose value is not a string is skipped");
			CHECK(has_line(text, "env=LS_TEST_A=B=x"), "a name with '=' is passed on as it is");
		}
		unlink(report);

		CFStringRef empty_keys[] = { CFSTR("LS_TEST_REPORT"), CFSTR("") };
		const void *empty_values[] = { values[0], CFSTR("x") };
		CFDictionaryRef empty = CFDictionaryCreate(NULL, (const void **) empty_keys, empty_values, 2,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		LSApplicationParameters params = {
			.version = 0, .flags = kLSLaunchNewInstance, .application = &ref, .argv = NULL, .environment = empty };
		ProcessSerialNumber psn = { 0, 0 };
		OSStatus status = LSOpenApplication(&params, &psn);
		CHECK(status == paramErr, "an empty variable name is a paramErr");
		if (status == noErr) {
			waitpid((pid_t) psn.lowLongOfPSN, NULL, 0);
			unlink(report);
		}
		CFRelease(empty);
		CFRelease(bad);
		CFRelease(number_value);
	}

	// no environment dictionary: the application gets the caller's environment
	setenv("LS_TEST_REPORT", report, 1);
	text = launch(&ref, NULL, NULL, report, &pid);
	if (text) {
		CHECK(has_line(text, "env=LS_TEST_OVERRIDE=old"), "without an environment dictionary the caller's environment is passed");
		CHECK(has_line(text, "env=LS_TEST_CALLER_ONLY=kept"), "without an environment dictionary the caller's variables are kept");
		CHECK(number(text, "sid=") != (int) getsid(0), "the application is not in the caller's session without an environment dictionary");
		CHECK(number(text, "pgid=") == (int) pid, "the application leads a process group of its own without an environment dictionary");
	}
	unlink(report);

	if (failures == 0)
		printf("PASS: LSOpenApplication arguments, environment and session\n");
	return failures != 0;
}
