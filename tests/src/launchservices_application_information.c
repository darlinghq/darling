// CFLAGS: -framework CoreFoundation -framework CoreServices
// _LSCopyApplicationInformation holds every value that _LSCopyApplicationInformationItem answers for a process,
// for a program outside a bundle and for a copy of it that runs from an application bundle.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		return 1; \
	} \
} while (0)

typedef CFTypeRef (*CreateASN)(CFAllocatorRef, pid_t);
typedef CFTypeRef (*CopyItem)(int session, CFTypeRef asn, CFStringRef key);
typedef CFDictionaryRef (*CopyInformation)(int session, CFTypeRef asn, int unknown);

static int check(int inBundle)
{
	CreateASN createASN = (CreateASN)dlsym(RTLD_DEFAULT, "_LSASNCreateWithPid");
	CopyItem copyItem = (CopyItem)dlsym(RTLD_DEFAULT, "_LSCopyApplicationInformationItem");
	CopyInformation copyInformation = (CopyInformation)dlsym(RTLD_DEFAULT, "_LSCopyApplicationInformation");
	const CFStringRef *bundlePathKey = dlsym(RTLD_DEFAULT, "_kLSBundlePathKey");
	CHECK(createASN && copyItem && copyInformation && bundlePathKey);

	const char *names[] = { "_kLSASNKey", "_kLSPIDKey", "_kLSExecutablePathKey", "_kLSBundlePathKey",
		"_kLSDisplayNameKey", "_kLSApplicationTypeKey", "kCFBundleIdentifierKey" };
	CFTypeRef asn = createASN(NULL, getpid());
	CHECK(asn);
	CFDictionaryRef information = copyInformation(-2, asn, 0);
	CHECK(information);
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		const CFStringRef *key = dlsym(RTLD_DEFAULT, names[i]);
		CHECK(key);
		CFTypeRef item = copyItem(-2, asn, *key);
		CFTypeRef value = CFDictionaryGetValue(information, *key);
		if (item ? !value || !CFEqual(item, value) : value != NULL) {
			fprintf(stderr, "FAIL: %s differs between the item and the dictionary\n", names[i]);
			return 1;
		}
		if (item)
			CFRelease(item);
	}

	CFStringRef bundlePath = CFDictionaryGetValue(information, *bundlePathKey);
	if (inBundle)
		CHECK(bundlePath && CFStringHasSuffix(bundlePath, CFSTR("/Information.app")));
	else
		CHECK(!bundlePath);
	CFRelease(information);
	CFRelease(asn);
	return 0;
}

static int copyFile(const char *from, const char *to)
{
	FILE *in = fopen(from, "rb");
	FILE *out = fopen(to, "wb");
	CHECK(in && out);
	char buffer[65536];
	size_t length;
	while ((length = fread(buffer, 1, sizeof(buffer), in)) > 0)
		CHECK(fwrite(buffer, 1, length, out) == length);
	CHECK(!ferror(in));
	fclose(in);
	CHECK(fclose(out) == 0);
	CHECK(chmod(to, 0755) == 0);
	return 0;
}

int main(int argc, char **argv)
{
	if (argc > 1)
		return check(1);
	CHECK(check(0) == 0);

	char self[PATH_MAX];
	uint32_t size = sizeof(self);
	CHECK(_NSGetExecutablePath(self, &size) == 0);

	char root[] = "/tmp/lsinfo.XXXXXX";
	CHECK(mkdtemp(root));
	char app[PATH_MAX], contents[PATH_MAX], macos[PATH_MAX], plist[PATH_MAX], executable[PATH_MAX];
	snprintf(app, sizeof(app), "%s/Information.app", root);
	snprintf(contents, sizeof(contents), "%s/Contents", app);
	snprintf(macos, sizeof(macos), "%s/MacOS", contents);
	snprintf(plist, sizeof(plist), "%s/Info.plist", contents);
	snprintf(executable, sizeof(executable), "%s/Information", macos);
	CHECK(mkdir(app, 0755) == 0 && mkdir(contents, 0755) == 0 && mkdir(macos, 0755) == 0);

	FILE *file = fopen(plist, "w");
	CHECK(file);
	fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<plist version=\"1.0\"><dict>"
		"<key>CFBundleExecutable</key><string>Information</string>"
		"<key>CFBundleIdentifier</key><string>org.darlinghq.test.information</string>"
		"<key>CFBundlePackageType</key><string>APPL</string>"
		"</dict></plist>\n", file);
	CHECK(fclose(file) == 0);
	CHECK(copyFile(self, executable) == 0);

	pid_t child = fork();
	CHECK(child >= 0);
	if (child == 0) {
		execl(executable, executable, "bundled", (char *)NULL);
		_exit(127);
	}
	int status;
	CHECK(waitpid(child, &status, 0) == child);

	unlink(executable);
	unlink(plist);
	rmdir(macos);
	rmdir(contents);
	rmdir(app);
	rmdir(root);

	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
	puts("PASS: launchservices-application-information");
	return 0;
}
