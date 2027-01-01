// CFLAGS: -framework Foundation -framework UserNotifications
// Copyright (C) 2026 Darling developers
//
// An action made with an icon keeps it, also through copying and secure
// coding. Without UNNotificationActionIcon this program does not link.
#import <Foundation/Foundation.h>
#import <UserNotifications/UserNotifications.h>
#include <stdio.h>

static int failures = 0;
#define CHECK(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

static NSData *archive(id object)
{
	return [NSKeyedArchiver archivedDataWithRootObject: object requiringSecureCoding: YES error: NULL];
}

static id roundTrip(id object)
{
	return [NSKeyedUnarchiver unarchivedObjectOfClass: [object class] fromData: archive(object) error: NULL];
}

// An icon has no public getters, so its name and kind are compared through its archive.
static BOOL sameIcon(UNNotificationActionIcon *a, UNNotificationActionIcon *b)
{
	return a != nil && b != nil && [archive(a) isEqualToData: archive(b)];
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	UNNotificationActionIcon *icon = [UNNotificationActionIcon iconWithSystemImageName: @"star"];
	CHECK(icon != nil);
	UNNotificationActionIcon *template = [UNNotificationActionIcon iconWithTemplateImageName: @"star"];
	CHECK(template != nil);
	CHECK(!sameIcon(icon, template));
	CHECK(!sameIcon(icon, [UNNotificationActionIcon iconWithSystemImageName: @"reply"]));
	CHECK([UNNotificationActionIcon supportsSecureCoding]);
	CHECK(sameIcon(roundTrip(icon), icon));
	CHECK(sameIcon(roundTrip(template), template));

	UNNotificationAction *action = [UNNotificationAction actionWithIdentifier: @"a" title: @"A"
		options: UNNotificationActionOptionForeground icon: icon];
	CHECK(action.icon == icon);
	CHECK([action.identifier isEqualToString: @"a"]);
	CHECK(action.options == UNNotificationActionOptionForeground);
	CHECK([[[action copy] autorelease] icon] == icon);
	UNNotificationAction *decoded = roundTrip(action);
	CHECK(sameIcon(decoded.icon, icon));
	UNNotificationCategory *category = [UNNotificationCategory categoryWithIdentifier: @"c"
		actions: [NSArray arrayWithObject: action] intentIdentifiers: [NSArray array] options: 0];
	NSArray *decodedActions = [(UNNotificationCategory *)roundTrip(category) actions];
	CHECK([decodedActions count] == 1 && sameIcon([(UNNotificationAction *)[decodedActions lastObject] icon], icon));
	CHECK([UNNotificationAction actionWithIdentifier: @"b" title: @"B" options: 0].icon == nil);

	UNTextInputNotificationAction *text = [UNTextInputNotificationAction actionWithIdentifier: @"t" title: @"T"
		options: 0 icon: icon textInputButtonTitle: @"Send" textInputPlaceholder: @"Message"];
	CHECK([text isKindOfClass: [UNTextInputNotificationAction class]]);
	CHECK(text.icon == icon);
	CHECK([text.textInputButtonTitle isEqualToString: @"Send"]);
	CHECK([text.textInputPlaceholder isEqualToString: @"Message"]);
	UNTextInputNotificationAction *copiedText = [[text copy] autorelease];
	CHECK(copiedText.icon == icon && [copiedText.textInputButtonTitle isEqualToString: @"Send"]);
	UNTextInputNotificationAction *decodedText = roundTrip(text);
	CHECK(sameIcon(decodedText.icon, icon));
	CHECK([decodedText.textInputButtonTitle isEqualToString: @"Send"]);

	[pool drain];
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
