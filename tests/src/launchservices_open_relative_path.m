// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: paths and URLs that are relative to the current folder are opened as the files they name. A launched
// application and its Apple events get nothing to resolve a relative URL against, so LaunchServices has to resolve it
// (CFURL Reference, CFURLCopyAbsoluteURL; Launch Services Reference, LSOpenCFURLRef and LSOpenFromURLSpec).
//
// The test is its own application: it copies its executable into a bundle. The copy writes every Apple event it
// receives into the file "report" next to the bundle. The bundle identifier and the document type are those of this
// run alone: other runs, such as the other architecture's, share the Launch Services database, and would be given the
// documents or be taken for the running application.
// Compile on the host with darling-guest-testing/scripts/guest-cc.sh -o t launchservices-open-relative-path.m
//   -framework Foundation -framework AppKit -framework CoreServices
#import <AppKit/AppKit.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>

extern char **environ;

static int failures;
static char report[PATH_MAX];

#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); failures++; } } while (0)

static void note(const char *format, ...)
{
	FILE *f = fopen(report, "a");
	va_list args;

	if (f == NULL)
		return;
	va_start(args, format);
	vfprintf(f, format, args);
	va_end(args);
	fclose(f);
}

static OSErr handle_event(const AppleEvent *event, AppleEvent *reply, SRefCon refcon)
{
	AEDescList list;
	long count = 0;

	if (refcon == (SRefCon) 'rapp') {
		note("reopen\n");
		return noErr;
	}
	if (AEGetParamDesc(event, keyDirectObject, typeAEList, &list) != noErr)
		return noErr;
	AECountItems(&list, &count);
	for (long i = 1; i <= count; i++) {
		AEKeyword keyword;
		DescType type;
		char url[4 * PATH_MAX];
		Size size = 0;

		if (AEGetNthPtr(&list, i, typeFileURL, &keyword, &type, url, sizeof(url), &size) == noErr)
			note("url=%.*s\n", (int) size, url);
	}
	AEDisposeDesc(&list);
	return noErr;
}

static int application(const char *executable)
{
	char dir[PATH_MAX];
	const char *end = strstr(executable, "/Test App.app/");

	snprintf(dir, sizeof(dir), "%.*s", (int) (end - executable), executable);
	snprintf(report, sizeof(report), "%s/report", dir);
	AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, handle_event, (SRefCon) 'odoc', false);
	AEInstallEventHandler(kCoreEventClass, kAEReopenApplication, handle_event, (SRefCon) 'rapp', false);
	note("pid=%d\n", (int) getpid());
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 120, false);
	return 0;
}

static NSString *report_text(void)
{
	return [NSString stringWithContentsOfFile: @(report) encoding: NSUTF8StringEncoding error: NULL] ?: @"";
}

static BOOL wait_for(NSString *line)
{
	for (int i = 0; i < 150; i++) {
		if ([[report_text() componentsSeparatedByString: @"\n"] containsObject: line])
			return YES;
		usleep(100 * 1000);
	}
	printf("report:\n%s", report_text().UTF8String);
	return NO;
}

static pid_t application_pid(void)
{
	for (NSString *line in [report_text() componentsSeparatedByString: @"\n"])
		if ([line hasPrefix: @"pid="])
			return [[line substringFromIndex: 4] intValue];
	return 0;
}

static void stop_application(void)
{
	pid_t pid = application_pid();

	if (pid > 0) {
		kill(pid, SIGKILL);
		for (int i = 0; i < 100 && kill(pid, 0) == 0; i++) {
			waitpid(pid, NULL, WNOHANG);
			usleep(100 * 1000);
		}
	}
	unlink(report);
}

// open(1) with the current folder of the caller
static int run_open(const char *a, const char *b, const char *c)
{
	char *argv[] = { "open", (char *) a, (char *) b, (char *) c, NULL };
	pid_t pid;
	int status = 0;

	if (posix_spawn(&pid, "/usr/bin/open", NULL, NULL, argv, environ) != 0)
		return -1;
	waitpid(pid, &status, 0);
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// The line the application writes for the file of that name in the current folder
static NSString *line_for(NSString *path, BOOL directory)
{
	return [@"url=" stringByAppendingString: [NSURL fileURLWithPath: path isDirectory: directory].absoluteString];
}

int main(int argc, char **argv)
{
	char self[PATH_MAX], resolved[PATH_MAX];
	uint32_t size = sizeof(self);

	_NSGetExecutablePath(self, &size);
	setvbuf(stdout, NULL, _IONBF, 0);
	if (strstr(self, "/Test App.app/"))
		return application(self);

	@autoreleasepool {
		char template[] = "/tmp/ls-relative-XXXXXX";

		if (mkdtemp(template) == NULL || realpath(template, resolved) == NULL) {
			printf("FAIL: mkdtemp\n");
			return 1;
		}
		NSString *dir = @(resolved);
		NSFileManager *files = [NSFileManager defaultManager];
		NSString *app = [dir stringByAppendingPathComponent: @"Test App.app"];
		NSString *macos = [app stringByAppendingPathComponent: @"Contents/MacOS"];

		[files createDirectoryAtPath: macos withIntermediateDirectories: YES attributes: nil error: NULL];
		[files copyItemAtPath: @(self) toPath: [macos stringByAppendingPathComponent: @"Test"] error: NULL];
		NSString *extension = [NSString stringWithFormat: @"lsreltest%d", (int) getpid()];
		NSString *identifier = [NSString stringWithFormat: @"org.example.lsrelative.test%d", (int) getpid()];
		[@{ @"CFBundleExecutable": @"Test", @"CFBundleIdentifier": identifier,
			@"CFBundlePackageType": @"APPL",
			@"CFBundleDocumentTypes": @[ @{ @"CFBundleTypeExtensions": @[ extension ], @"CFBundleTypeRole": @"Viewer" } ] }
			writeToFile: [app stringByAppendingPathComponent: @"Contents/Info.plist"] atomically: YES];
		NSMutableArray *names = [NSMutableArray array];
		for (NSString *base in @[ @"plain", @"two words žluťoučký", @"third", @"fourth" ])
			[names addObject: [base stringByAppendingPathExtension: extension]];
		for (NSString *name in names)
			[@"x" writeToFile: [dir stringByAppendingPathComponent: name] atomically: YES encoding: NSUTF8StringEncoding error: NULL];
		snprintf(report, sizeof(report), "%s/report", resolved);
		CHECK(LSRegisterURL((CFURLRef) [NSURL fileURLWithPath: app], true) == noErr, "register the application");
		CHECK(chdir(resolved) == 0, "change to the folder");
		NSString *first = line_for([dir stringByAppendingPathComponent: names[0]], NO);
		NSString *second = line_for([dir stringByAppendingPathComponent: names[1]], NO);

		// open -a with a relative application and a relative document, the application not running, then running
		CHECK(run_open("-a", "./Test App.app", [names[0] UTF8String]) == 0, "open -a App relative");
		CHECK(wait_for(first), "a new application gets the absolute URL");
		CHECK(run_open("-a", "Test App.app", [names[1] UTF8String]) == 0, "open -a App with spaces and non-ASCII");
		CHECK(wait_for(second), "a running application gets the absolute URL of a name with spaces and non-ASCII");
		CHECK(run_open("-a", "Test App.app", ".") == 0, "open -a App .");
		CHECK(wait_for(line_for(dir, YES)), "a running application gets the folder of 'open .'");
		CHECK(run_open("Test App.app", NULL, NULL) == 0, "open relative application, running");
		CHECK(wait_for(@"reopen"), "a running application named by a relative path is reopened");
		stop_application();

		CHECK(run_open("Test App.app", NULL, NULL) == 0, "open relative application, not running");
		for (int i = 0; i < 150 && application_pid() == 0; i++)
			usleep(100 * 1000);
		CHECK(application_pid() > 0, "an application named by a relative path is launched");
		stop_application();

		// the handler of a document's type
		CHECK(run_open([names[2] UTF8String], NULL, NULL) == 0, "open relative document");
		CHECK(wait_for(line_for([dir stringByAppendingPathComponent: names[2]], NO)), "the handler gets the absolute URL");
		stop_application();

		NSURL *base = [NSURL fileURLWithPath: dir isDirectory: YES];
		NSURL *relativeApp = [NSURL URLWithString: @"Test%20App.app/" relativeToURL: base];
		NSURL *relativeDocument = [NSURL URLWithString: names[3] relativeToURL: base];
		NSString *fourth = line_for([dir stringByAppendingPathComponent: names[3]], NO);
		CHECK(chdir("/") == 0, "leave the folder");

		CHECK(LSOpenCFURLRef((CFURLRef) relativeDocument, NULL) == noErr, "LSOpenCFURLRef relative");
		CHECK(wait_for(fourth), "LSOpenCFURLRef gives the handler an absolute URL");
		stop_application();

		LSLaunchURLSpec spec = { 0 };
		spec.appURL = (CFURLRef) relativeApp;
		spec.itemURLs = (CFArrayRef) @[ relativeDocument ];
		spec.launchFlags = kLSLaunchDefaults;
		CHECK(LSOpenFromURLSpec(&spec, NULL) == noErr, "LSOpenFromURLSpec relative");
		CHECK(wait_for(fourth), "LSOpenFromURLSpec gives the application an absolute URL");
		stop_application();

		CHECK([[NSWorkspace sharedWorkspace] openURL: relativeDocument], "-[NSWorkspace openURL:] relative");
		CHECK(wait_for(fourth), "-openURL: gives the handler an absolute URL");
		stop_application();

		// the folder is registered as an application's: not left behind
		stop_application();
		[files removeItemAtPath: dir error: NULL];
	}
	if (failures == 0)
		printf("PASS: relative paths and URLs\n");
	return failures != 0;
}
