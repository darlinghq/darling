// CFLAGS: -framework Foundation -framework UserNotifications
// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: UNNotificationCategory's factories with a hidden-previews body placeholder (macOS 10.14) and a
// category summary format (macOS 11) keep those strings, through secure coding too; the plain factory leaves them
// nil. -[UNNotificationContent contentByUpdatingWithProvider:error:] (macOS 12) returns a content with the same values.
#import <Foundation/Foundation.h>
#import <UserNotifications/UserNotifications.h>
#include <stdio.h>

@interface Provider : NSObject <UNNotificationContentProviding>
@end
@implementation Provider
@end

static int failures;
static void expect(BOOL condition, const char *label)
{
    printf("%s %s\n", condition ? "PASS" : "FAIL", label);
    failures += !condition;
}

int main(void)
{
    @autoreleasepool {
        UNNotificationCategory *plain = [UNNotificationCategory categoryWithIdentifier:@"plain" actions:@[] intentIdentifiers:@[] options:0];
        expect(plain.hiddenPreviewsBodyPlaceholder == nil && plain.categorySummaryFormat == nil, "the plain factory leaves both nil");
        UNNotificationCategory *hidden = [UNNotificationCategory categoryWithIdentifier:@"h" actions:@[] intentIdentifiers:@[]
                                                         hiddenPreviewsBodyPlaceholder:@"New message" options:UNNotificationCategoryOptionCustomDismissAction];
        expect([hidden.hiddenPreviewsBodyPlaceholder isEqualToString:@"New message"], "the placeholder is kept");
        expect(hidden.options == UNNotificationCategoryOptionCustomDismissAction && [hidden.identifier isEqualToString:@"h"], "identifier and options are kept");
        UNNotificationCategory *summary = [UNNotificationCategory categoryWithIdentifier:@"s" actions:@[] intentIdentifiers:@[]
                                                          hiddenPreviewsBodyPlaceholder:@"P" categorySummaryFormat:@"%u more" options:0];
        expect([summary.categorySummaryFormat isEqualToString:@"%u more"], "the summary format is kept");
        NSData *data = [NSKeyedArchiver archivedDataWithRootObject:summary requiringSecureCoding:YES error:NULL];
        UNNotificationCategory *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[UNNotificationCategory class] fromData:data error:NULL];
        expect([decoded.hiddenPreviewsBodyPlaceholder isEqualToString:@"P"] && [decoded.categorySummaryFormat isEqualToString:@"%u more"], "secure coding keeps both");

        UNMutableNotificationContent *content = [[UNMutableNotificationContent alloc] init];
        content.title = @"T";
        content.body = @"B";
        NSError *error = (NSError *)@"not cleared";
        UNNotificationContent *updated = [content contentByUpdatingWithProvider:[[Provider alloc] init] error:&error];
        expect(updated != nil && error == nil, "updating succeeds");
        expect([updated.title isEqualToString:@"T"] && [updated.body isEqualToString:@"B"], "the updated content has the same values");
    }
    return failures ? 1 : 0;
}
