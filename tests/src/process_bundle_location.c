/*
 * Guest test: GetProcessBundleLocation() (Processes.h).
 * The location is the application bundle of the process, or its executable
 * file when it is not in a bundle, with symbolic links resolved. A serial
 * number that names no process gives procNotFound. Expected values observed
 * with the same calls on macOS 26.7.3 (x86_64).
 *
 * Build: clang process_bundle_location.c -framework Carbon
 */
#include <Carbon/Carbon.h>
#include <copyfile.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;

static void verify_location(const char *name, const char *expected)
{
	ProcessSerialNumber psn = { 0, kCurrentProcess };
	FSRef ref;
	char path[PATH_MAX] = "";
	OSStatus status = GetProcessBundleLocation(&psn, &ref);

	if (status == noErr)
		FSRefMakePath(&ref, (UInt8 *) path, sizeof(path));
	int ok = status == noErr && strcmp(path, expected) == 0;
	printf("%s: %s (%d, %s, expected %s)\n", ok ? "PASS" : "FAIL", name, (int) status, path, expected);
	failures += !ok;
}

static void run(const char *program, const char *name, const char *expected)
{
	int status = 0;
	fflush(stdout);
	pid_t pid = fork();

	if (pid == 0) {
		execl(program, program, name, expected, (char *) NULL);
		_exit(2);
	}
	if (pid < 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
		printf("FAIL: %s (child)\n", name);
		failures++;
	}
}

int main(int argc, char **argv)
{
	if (argc == 3) {
		verify_location(argv[1], argv[2]);
		return failures != 0;
	}

	char self[PATH_MAX], real[PATH_MAX];
	uint32_t size = sizeof(self);
	if (_NSGetExecutablePath(self, &size) != 0 || !realpath(self, real))
		return 2;
	verify_location("a program outside a bundle", real);

	ProcessSerialNumber bad = { 0, 0x7fffff00 };
	FSRef ref;
	OSStatus status = GetProcessBundleLocation(&bad, &ref);
	printf("%s: unknown process (%d)\n", status == procNotFound ? "PASS" : "FAIL", (int) status);
	failures += status != procNotFound;

	char dir[] = "/private/tmp/bundleloc.XXXXXX";
	if (!mkdtemp(dir))
		return 2;
	char app[PATH_MAX], contents[PATH_MAX], macos[PATH_MAX], program[PATH_MAX], plist[PATH_MAX];
	char link[PATH_MAX], linked[PATH_MAX];
	snprintf(app, sizeof(app), "%s/Test.app", dir);
	snprintf(contents, sizeof(contents), "%s/Contents", app);
	snprintf(macos, sizeof(macos), "%s/MacOS", contents);
	snprintf(program, sizeof(program), "%s/Test", macos);
	snprintf(plist, sizeof(plist), "%s/Info.plist", contents);
	snprintf(link, sizeof(link), "%s/Link.app", dir);
	snprintf(linked, sizeof(linked), "%s/Contents/MacOS/Test", link);
	if (mkdir(app, 0755) || mkdir(contents, 0755) || mkdir(macos, 0755)
	    || copyfile(real, program, NULL, COPYFILE_ALL) || symlink(app, link))
		return 2;
	FILE *f = fopen(plist, "w");
	if (!f)
		return 2;
	fputs("<?xml version=\"1.0\"?><plist version=\"1.0\"><dict><key>CFBundleExecutable</key><string>Test</string>"
	      "<key>CFBundleIdentifier</key><string>org.darlinghq.test.bundleloc</string>"
	      "<key>CFBundlePackageType</key><string>APPL</string></dict></plist>", f);
	fclose(f);

	run(program, "a program in a bundle", app);
	run(linked, "a bundle reached through a link", app);

	unlink(link);
	unlink(plist);
	unlink(program);
	rmdir(macos);
	rmdir(contents);
	rmdir(app);
	rmdir(dir);
	return failures != 0;
}
