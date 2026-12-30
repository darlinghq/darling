// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: NSWorkspace launches a classic Mac OS application (a single file of Finder type 'APPL' with CODE
// resources) with -launchApplication:, -openFile:, -openURL: and
// -openFile:withApplication:, through LaunchServices. See
// launchservices-open-classic-application.c for the application and its fixture.
//
//   t <data fork file> <resource fork file> <scratch directory>
// Compile on the host with darling-guest-testing/scripts/guest-cc.sh (-a i386 and the default x86_64):
//   -framework Foundation -framework AppKit
#import <AppKit/AppKit.h>

#include "launchservices-classic-fixture.h"

int main(int argc, char **argv)
{
	@autoreleasepool {
		char dir[PATH_MAX], path[PATH_MAX];

		if (argc != 4)
		{
			printf("usage: %s DATAFORK RSRCFORK SCRATCHDIR\n", argv[0]);
			return 2;
		}
		snprintf(dir, sizeof(dir), "%s/lsclassicns.XXXXXX", argv[3]);
		if (mkdtemp(dir) == NULL)
		{
			printf("FAIL: mkdtemp\n");
			return 2;
		}
		CHECK(fixture_make(dir, "Classic Program", argv[1], argv[2], "APPL", 0) == 0, "make the application");
		snprintf(path, sizeof(path), "%s/Classic Program", dir);

		NSString *app = [NSString stringWithUTF8String: path];
		NSWorkspace *workspace = [NSWorkspace sharedWorkspace];

		fixture_clear_result(dir);
		CHECK([workspace launchApplication: app], "launchApplication: returns YES");
		CHECK(fixture_wait_result(dir, 60), "the application ran (launchApplication:)");

		fixture_clear_result(dir);
		CHECK([workspace openFile: app], "openFile: returns YES");
		CHECK(fixture_wait_result(dir, 60), "the application ran (openFile:)");

		fixture_clear_result(dir);
		CHECK([workspace openURL: [NSURL fileURLWithPath: app]], "openURL: returns YES");
		CHECK(fixture_wait_result(dir, 60), "the application ran (openURL:)");

		// A document opened with the application named by the path of its single file
		NSString *document = [NSString stringWithFormat: @"%s/a document.txt", dir];
		CHECK([@"text\n" writeToFile: document atomically: NO encoding: NSUTF8StringEncoding error: NULL], "make the document");
		fixture_clear_result(dir);
		CHECK([workspace openFile: document withApplication: app], "openFile:withApplication: returns YES");
		CHECK(fixture_wait_result(dir, 60), "the application ran (openFile:withApplication:)");

		if (fixture_failures == 0)
			printf("PASS: launchservices-open-classic-application (NSWorkspace)\n");
	}
	return fixture_failures == 0 ? 0 : 1;
}
