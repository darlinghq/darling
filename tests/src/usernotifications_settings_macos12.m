// CFLAGS: -framework Foundation -framework UserNotifications
// Copyright (C) 2026 Darling developers
//
// UNNotificationSettings: the macOS 12 read-only settings timeSensitiveSetting,
// scheduledDeliverySetting and directMessagesSetting respond, default to
// UNNotificationSettingNotSupported, as -init does on macOS, and survive -copy and NSSecureCoding. The settings object
// comes from UNUserNotificationCenter's public completion-handler path. Prints
// PASS or FAIL lines, then ALL PASSED or FAILED n.
#import <Foundation/Foundation.h>
#import <UserNotifications/UNNotificationSettings.h>
#import <UserNotifications/UNUserNotificationCenter.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

#define CHECK(cond, name) do { \
	if (cond) printf("PASS: %s\n", name); \
	else { printf("FAIL: %s\n", name); failures++; } \
} while (0)

static void checkValues(UNNotificationSettings *s, const char *label, const NSInteger *want)
{
	char name[128];
	SEL sels[3] = { @selector(timeSensitiveSetting), @selector(scheduledDeliverySetting),
		@selector(directMessagesSetting) };
	const char *names[3] = { "timeSensitiveSetting", "scheduledDeliverySetting", "directMessagesSetting" };
	for (int i = 0; i < 3; i++) {
		snprintf(name, sizeof name, "%s responds to %s", label, names[i]);
		BOOL responds = [s respondsToSelector: sels[i]];
		CHECK(responds, name);
		if (!responds)
			continue;
		snprintf(name, sizeof name, "%s %s has its own value", label, names[i]);
		CHECK([[s valueForKey: [NSString stringWithUTF8String: names[i]]] integerValue]
			== want[i], name);
	}
}

static void checkSettings(UNNotificationSettings *s, const char *label)
{
	// test_quirk_init_defaults: -init leaves them at NotSupported on macOS
	const NSInteger notSupported[3] = { UNNotificationSettingNotSupported,
		UNNotificationSettingNotSupported, UNNotificationSettingNotSupported };
	checkValues(s, label, notSupported);
}

int main(void)
{
	@autoreleasepool {
		UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];
		// The private getter returns the same settings directly.
		UNNotificationSettings *direct = [center respondsToSelector: @selector(notificationSettings)] ?
			[center valueForKey: @"notificationSettings"] : nil;
		CHECK(direct != nil, "-notificationSettings");
		checkSettings(direct, "direct settings");
		[center getNotificationSettingsWithCompletionHandler: ^(UNNotificationSettings *settings) {
			CHECK(settings != nil, "settings completion handler runs");
			CHECK(direct.authorizationStatus == settings.authorizationStatus && direct.alertStyle == settings.alertStyle,
				"-notificationSettings has the same values");
			checkSettings(settings, "center settings");
			// Distinct values other than init's Disabled and a missing key's 0 (3 and 4
			// are outside the enum on purpose), so a dropped copy line or a wrong
			// coding key changes a property's value.
			NSInteger want[3] = { UNNotificationSettingEnabled, 3, 4 };
			UNNotificationSettings *custom = [[UNNotificationSettings alloc] init];
			[custom setValue: @(want[0]) forKey: @"timeSensitiveSetting"];
			[custom setValue: @(want[1]) forKey: @"scheduledDeliverySetting"];
			[custom setValue: @(want[2]) forKey: @"directMessagesSetting"];
			checkValues(custom, "custom", want);
			checkValues([custom copy], "custom copy", want);

			NSData *data = [NSKeyedArchiver archivedDataWithRootObject: custom
				requiringSecureCoding: YES error: NULL];
			UNNotificationSettings *decoded = data
				? [NSKeyedUnarchiver unarchivedObjectOfClass: [UNNotificationSettings class]
					fromData: data error: NULL]
				: nil;
			CHECK(decoded != nil, "settings survive secure coding");
			if (decoded)
				checkValues(decoded, "decoded", want);
			printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
			exit(failures ? 1 : 0);
		}];
	}
	dispatch_main();
}
