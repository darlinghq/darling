// Copyright (C) 2026 Lubos Dolezel
//
// NSTextContent: text fields and text views keep a content type (macOS 11).
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;

#define EXPECT(cond) do { if (!(cond)) { printf("FAIL: %s: %s (line %d)\n", name, #cond, __LINE__); failures++; } } while (0)

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		NSArray *classes = [NSArray arrayWithObjects:[NSTextField class], [NSSecureTextField class],
		    [NSSearchField class], [NSComboBox class], [NSTextView class], nil];
		for (Class c in classes) {
			const char *name = [NSStringFromClass(c) UTF8String];
			id view = [[c alloc] initWithFrame:NSMakeRect(0, 0, 100, 20)];
			EXPECT([c conformsToProtocol:@protocol(NSTextContent)]);
			EXPECT([view respondsToSelector:@selector(setContentType:)]);
			if (![view respondsToSelector:@selector(setContentType:)])
				continue;
			id<NSTextContent> content = view;
			EXPECT(content.contentType == nil);
			NSMutableString *type = [NSMutableString stringWithString:NSTextContentTypeUsername];
			content.contentType = type;
			[type appendString:@"x"];
			EXPECT([content.contentType isEqualToString:NSTextContentTypeUsername]);
			content.contentType = nil;
			EXPECT(content.contentType == nil);
			content.contentType = NSTextContentTypePassword;
			[view release];
		}
	}

	if (failures)
		return 1;
	puts("OK");
	return 0;
}
