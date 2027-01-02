/*
 * Copyright (C) 2027 Lubos Dolezel
 *
 * Opening an application by the URL of a program in its Contents/MacOS directory starts that program as the
 * application of the bundle, as on macOS 10.14.4. The test makes a bundle of copies of itself; each copy writes
 * what it sees of itself to a file and exits.
 */

#import <Cocoa/Cocoa.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define IDENTIFIER "org.darlinghq.tests.bundle-executable"

static char directory[] = "/tmp/bundle-executable-XXXXXX";

static int check(const char* program, const char* opened)
{
	char path[1024], report[1024], expected[1024];
	snprintf(path, sizeof(path), "%s/Child.app%s%s", directory, program ? "/Contents/MacOS/" : "", program ? program : "");
	snprintf(report, sizeof(report), "%s/report", directory);
	unlink(report);

	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) path, strlen(path), program == NULL);
	LSLaunchURLSpec spec = { .appURL = url, .launchFlags = kLSLaunchDefaults | kLSLaunchNewInstance };
	OSStatus status = LSOpenFromURLSpec(&spec, NULL);
	CFRelease(url);
	if (status != noErr) {
		printf("FAIL %s: status %d\n", path, (int) status);
		return 1;
	}

	char got[1024] = "";
	for (int i = 0; i < 300 && !got[0]; i++) {
		usleep(100 * 1000);
		FILE* file = fopen(report, "r");
		if (file) {
			if (!fgets(got, sizeof(got), file))
				got[0] = '\0';
			fclose(file);
		}
	}
	snprintf(expected, sizeof(expected), "%s %s Child.app\n", opened, IDENTIFIER);
	if (strcmp(got, expected) != 0) {
		printf("FAIL %s: the program reports \"%s\"\n", path, got);
		return 1;
	}
	return 0;
}

int main(int argc, char* argv[])
{
	@autoreleasepool {
		char self[1024];
		uint32_t size = sizeof(self);
		if (_NSGetExecutablePath(self, &size) != 0)
			return 1;

		const char* inside = strstr(self, "/Child.app/Contents/MacOS/");
		if (inside) {
			char report[1024], temporary[1024];
			snprintf(report, sizeof(report), "%.*s/report", (int) (inside - self), self);
			snprintf(temporary, sizeof(temporary), "%s.new", report);
			FILE* file = fopen(temporary, "w");
			if (!file)
				return 1;
			NSBundle* bundle = [NSBundle mainBundle];
			fprintf(file, "%s %s %s\n", strrchr(self, '/') + 1, [[bundle bundleIdentifier] UTF8String],
				[[[bundle bundlePath] lastPathComponent] UTF8String]);
			fclose(file);
			rename(temporary, report);
			return 0;
		}

		mkdir("/tmp", 0777);
		if (!mkdtemp(directory))
			return 1;

		NSString* contents = [NSString stringWithFormat:@"%s/Child.app/Contents", directory];
		NSString* programs = [contents stringByAppendingPathComponent:@"MacOS"];
		NSFileManager* files = [NSFileManager defaultManager];
		if (![files createDirectoryAtPath:programs withIntermediateDirectories:YES attributes:nil error:NULL])
			return 1;
		NSDictionary* info = @{@"CFBundleExecutable": @"Child", @"CFBundleIdentifier": @IDENTIFIER,
			@"CFBundlePackageType": @"APPL", @"LSUIElement": @YES};
		if (![info writeToFile:[contents stringByAppendingPathComponent:@"Info.plist"] atomically:YES])
			return 1;
		for (NSString* name in @[@"Child", @"helper"]) {
			if (![files copyItemAtPath:[NSString stringWithUTF8String:self]
					toPath:[programs stringByAppendingPathComponent:name] error:NULL])
				return 1;
		}

		int failures = check(NULL, "Child");
		failures += check("Child", "Child");
		failures += check("helper", "helper");

		[files removeItemAtPath:[NSString stringWithUTF8String:directory] error:NULL];
		printf("%s: opening an executable of a bundle\n", failures ? "FAIL" : "PASS");
		return failures != 0;
	}
}
