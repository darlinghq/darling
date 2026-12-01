// CFLAGS: -framework UserNotifications -framework Foundation
// Copyright (C) 2026 Lubos Dolezel
//
// +[NSString localizedUserNotificationStringForKey:arguments:] (UserNotifications) returns the string for a notification's title
// or body, localized when the notification is presented. Until then the result is an NSString whose characters are the key
// (black-box reads on macOS 26.7.3 and 10.14.4: class UNLocalizedString, a subclass of NSString, whose text is the unlocalized
// key and which keeps the arguments; it copies and archives (NSSecureCoding) with both). The delivery-time resolution is checked
// through -resolvedStringUsingBundle:, which only Darling has.
#import <UserNotifications/UserNotifications.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <unistd.h>

static int failures;

#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

// Darling only (see the end of main).
@interface NSObject (DarlingResolvedString)
- (NSString *)resolvedStringUsingBundle:(NSBundle *)bundle;
@end

static void expect(NSString *got, NSString *expected, const char *what)
{
	if (![got isEqualToString:expected])
	{
		printf("FAIL: %s: got '%s', expected '%s'\n", what, got.UTF8String, expected.UTF8String);
		failures++;
	}
}

static NSString *resolve(NSBundle *bundle, NSString *key, NSArray *arguments)
{
	NSString *s = [NSString localizedUserNotificationStringForKey:key arguments:arguments];
	return [(id)s resolvedStringUsingBundle:bundle];
}

int main(void)
{
	@autoreleasepool {
		NSString *s = [NSString localizedUserNotificationStringForKey:@"Saved %@ to %@" arguments:@[@"a.mp4", @"Movies"]];

		// What the call returns now: an NSString with the key's characters; localization is deferred.
		CHECK(s != nil);
		CHECK([s isKindOfClass:[NSString class]]);
		CHECK([NSStringFromClass([s class]) isEqualToString:@"UNLocalizedString"]);
		CHECK([s isEqualToString:@"Saved %@ to %@"]);
		CHECK([s length] == 14);
		CHECK([[s uppercaseString] isEqualToString:@"SAVED %@ TO %@"]);
		CHECK([[NSString stringWithFormat:@"[%@]", s] isEqualToString:@"[Saved %@ to %@]"]);
		CHECK([[NSString localizedUserNotificationStringForKey:@"Count %@" arguments:@[@3]] isEqualToString:@"Count %@"]);
		CHECK([[NSString localizedUserNotificationStringForKey:@"plain" arguments:nil] isEqualToString:@"plain"]);
		CHECK([[NSString localizedUserNotificationStringForKey:@"plain" arguments:@[]] isEqualToString:@"plain"]);
		CHECK([[NSMutableString localizedUserNotificationStringForKey:@"k" arguments:nil] isKindOfClass:[NSString class]]);

		// QUIRK (see UNLocalizedString.m): a nil or empty key gives nil.
		CHECK([NSString localizedUserNotificationStringForKey:@"" arguments:nil] == nil);
		CHECK([NSString localizedUserNotificationStringForKey:@"" arguments:@[@"x"]] == nil);

		// Equality: the same key and arguments are equal, different arguments are not.
		CHECK([s isEqual:[NSString localizedUserNotificationStringForKey:@"Saved %@ to %@" arguments:@[@"a.mp4", @"Movies"]]]);
		CHECK(![s isEqual:[NSString localizedUserNotificationStringForKey:@"Saved %@ to %@" arguments:@[@"b.mp4", @"Movies"]]]);

		// Copies keep the class; a mutable copy is a mutable string of the key.
		CHECK([[s copy] isEqual:s]);
		CHECK([NSStringFromClass([[s copy] class]) isEqualToString:@"UNLocalizedString"]);
		NSMutableString *mutable = [s mutableCopy];
		CHECK([mutable isKindOfClass:[NSMutableString class]]);
		CHECK([mutable isEqualToString:@"Saved %@ to %@"]);

		// Secure coding keeps the key and the arguments.
		NSError *error = nil;
		NSData *data = [NSKeyedArchiver archivedDataWithRootObject:s requiringSecureCoding:YES error:&error];
		CHECK(data != nil);
		NSString *decoded = data ? [NSKeyedUnarchiver unarchivedObjectOfClass:[NSString class] fromData:data error:&error] : nil;
		CHECK(decoded != nil);
		CHECK([NSStringFromClass([decoded class]) isEqualToString:@"UNLocalizedString"]);
		CHECK([decoded isEqual:s]);

		// A content keeps it as its title and body.
		UNMutableNotificationContent *content = [[UNMutableNotificationContent alloc] init];
		content.title = s;
		content.body = [NSString localizedUserNotificationStringForKey:@"Body %@" arguments:@[@"x"]];
		CHECK([NSStringFromClass([content.title class]) isEqualToString:@"UNLocalizedString"]);
		CHECK([NSStringFromClass([content.body class]) isEqualToString:@"UNLocalizedString"]);
		CHECK([content.title isEqual:s]);

		// Delivery-time resolution (Darling's -resolvedStringUsingBundle:; not available on macOS).
		if ([s respondsToSelector:@selector(resolvedStringUsingBundle:)])
		{
			NSString *dir = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"un-localized-%d", getpid()]];
			NSString *lproj = [dir stringByAppendingPathComponent:@"en.lproj"];
			[[NSFileManager defaultManager] createDirectoryAtPath:lproj withIntermediateDirectories:YES attributes:nil error:NULL];
			[@"\"Translated\" = \"Translated %@\";\n" writeToFile:[lproj stringByAppendingPathComponent:@"Localizable.strings"]
			                                          atomically:YES encoding:NSUTF8StringEncoding error:NULL];
			NSBundle *bundle = [NSBundle bundleWithPath:dir];

			expect(resolve(bundle, @"Export finished", nil), @"Export finished", "no entry, no arguments");
			expect(resolve(bundle, @"Export finished", @[]), @"Export finished", "no entry, empty arguments");
			expect(resolve(bundle, @"Translated", @[@"now"]), @"Translated now", "entry in Localizable.strings");
			expect(resolve(bundle, @"Saved %@ to %@", @[@"a.mp4", @"Movies"]), @"Saved a.mp4 to Movies", "sequential");
			expect(resolve(bundle, @"%2$@ then %1$@", @[@"one", @"two"]), @"two then one", "positional");
			expect(resolve(bundle, @"100%% of %@", @[@"it"]), @"100% of it", "percent sign");
			expect(resolve(bundle, @"Count %@", @[@3]), @"Count 3", "number argument");
			expect(resolve(bundle, @"Missing %@", @[]), @"Missing %@", "specifier without argument");
			expect(resolve(bundle, @"Ends with %", @[@"x"]), @"Ends with %", "trailing percent");
			[[NSFileManager defaultManager] removeItemAtPath:dir error:NULL];
		}
	}
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
