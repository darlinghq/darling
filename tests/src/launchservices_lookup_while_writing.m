// Copyright (C) 2026 Lubos Dolezel
//
// LaunchServices lookups do not fail while launchservicesd is writing its registry, however long the write takes
// (a slow disk can make a commit take seconds). The test holds the writer's exclusive lock itself, through
// Darling's registry file, so it is a test of Darling only. Run with no arguments.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <sqlite3.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void)
{
	@autoreleasepool {
		sqlite3 *db = NULL;
		CHECK(sqlite3_open_v2("/private/var/db/launchservices.db", &db, SQLITE_OPEN_READWRITE, NULL) == SQLITE_OK);
		sqlite3_busy_timeout(db, 30000);
		CHECK(sqlite3_exec(db, "BEGIN EXCLUSIVE", NULL, NULL, NULL) == SQLITE_OK);

		CFErrorRef error = NULL;
		NSArray *urls = (NSArray *) LSCopyApplicationURLsForBundleIdentifier(CFSTR("com.apple.finder"), &error);
		CHECK(urls.count > 0);
		[urls release];

		CFURLRef url = NULL;
		CHECK(LSFindApplicationForInfo(kLSUnknownCreator, CFSTR("com.apple.finder"), NULL, NULL, &url) == noErr);
		if (url)
			CFRelease(url);
		CHECK(UTTypeConformsTo(CFSTR("public.plain-text"), CFSTR("public.data")));

		sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
		sqlite3_close(db);
	}
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
