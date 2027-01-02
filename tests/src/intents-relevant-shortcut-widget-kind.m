// CFLAGS: -framework Foundation -framework Intents
// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: INRelevantShortcut's widgetKind is nil by default, can be set, and survives copying and secure
// coding, as documented for the property (macOS 12).
#import <Foundation/Foundation.h>
#import <Intents/Intents.h>
#include <stdio.h>

static int failures;
static void expect(BOOL condition, const char *label)
{
    printf("%s %s\n", condition ? "PASS" : "FAIL", label);
    failures += !condition;
}

int main(void)
{
    @autoreleasepool {
        INSendMessageIntent *intent = [[INSendMessageIntent alloc] initWithRecipients:nil outgoingMessageType:INOutgoingMessageTypeOutgoingMessageText
            content:nil speakableGroupName:nil conversationIdentifier:@"c1" serviceName:nil sender:nil attachments:nil];
        INShortcut *shortcut = [[INShortcut alloc] initWithIntent:intent];
        INRelevantShortcut *relevant = [[INRelevantShortcut alloc] initWithShortcut:shortcut];
        expect([relevant widgetKind] == nil, "widgetKind is nil by default");
        [relevant setWidgetKind:@"Recent"];
        expect([[relevant widgetKind] isEqualToString:@"Recent"], "widgetKind is kept");
        expect([[[relevant copy] widgetKind] isEqualToString:@"Recent"], "a copy keeps widgetKind");
        NSData *data = [NSKeyedArchiver archivedDataWithRootObject:relevant requiringSecureCoding:YES error:NULL];
        INRelevantShortcut *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[INRelevantShortcut class] fromData:data error:NULL];
        expect([[decoded widgetKind] isEqualToString:@"Recent"], "secure coding keeps widgetKind");
    }
    return failures ? 1 : 0;
}
