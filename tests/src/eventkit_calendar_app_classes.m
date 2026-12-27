// CFLAGS: -framework Foundation -framework EventKit
//
// Private EventKit names that Calendar links: classes with the right superclass, and two functions that report a finished
// database migration. Also passes on macOS 26.7.3.
// Prints PASS, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	int failures = 0;
	@autoreleasepool {
		for (NSString *name in @[ @"EKAccountRefresher", @"EKAutocompleter", @"EKCalendarNotificationReference", @"EKCalendarVisibilityManager",
			@"EKEventSuggestionGenerator", @"EKFamilyCircleManager", @"EKICSImporter", @"EKOfficeHour", @"EKSpotlightSearch",
			@"EKSyncStatusChangeListener", @"_EKNotificationMonitor" ]) {
			Class cls = NSClassFromString(name);
			if (cls == Nil || [cls superclass] != [NSObject class]) {
				printf("FAIL %s: superclass %s\n", [name UTF8String], [NSStringFromClass([cls superclass]) UTF8String] ?: "none, class missing");
				failures++;
			}
			if ([cls conformsToProtocol: @protocol(NSCopying)] != [name isEqualToString: @"EKOfficeHour"]) {
				printf("FAIL %s: copying\n", [name UTF8String]);
				failures++;
			}
		}
		for (NSString *name in @[ @"EKDatabasePerformMigrationIfNeeded", @"EKDatabaseTruthFileMigrationMigrationIsComplete" ]) {
			BOOL (*function)(void) = (BOOL (*)(void))dlsym(RTLD_DEFAULT, [name UTF8String]);
			if (!function || !function()) {
				printf("FAIL %s: %s\n", [name UTF8String], function ? "answers NO" : "missing");
				failures++;
			}
		}
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
