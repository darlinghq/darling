// CFLAGS: -framework AppKit
// NSText's underline action follows first-character and insertion-point state.
#import <AppKit/AppKit.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		NSTextView *view = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 200, 60)];
		[view setString:@"text"];
		[view setSelectedRange:NSMakeRange(0, 4)];
		[view underline:nil];
		NSNumber *style = [[view textStorage] attribute:NSUnderlineStyleAttributeName
			atIndex:0 effectiveRange:NULL];
		BOOL added = style.integerValue == NSUnderlineStyleSingle;
		[view underline:nil];
		BOOL removed = [[view textStorage] attribute:NSUnderlineStyleAttributeName
			atIndex:0 effectiveRange:NULL] == nil;
		[[view textStorage] addAttribute:NSUnderlineStyleAttributeName
			value:[NSNumber numberWithInteger:0] range:NSMakeRange(0, 4)];
		[view underline:nil];
		NSNumber *zeroStyleResult = [[view textStorage]
			attribute:NSUnderlineStyleAttributeName atIndex:0 effectiveRange:NULL];
		BOOL zeroStyleTreatedAsOff = zeroStyleResult.integerValue == NSUnderlineStyleSingle;

		[[view textStorage] addAttribute:NSUnderlineStyleAttributeName
			value:[NSNumber numberWithInteger:NSUnderlineStyleSingle]
			range:NSMakeRange(0, 1)];
		[[view textStorage] addAttribute:NSUnderlineStyleAttributeName
			value:[NSNumber numberWithInteger:0] range:NSMakeRange(1, 3)];
		[view setSelectedRange:NSMakeRange(0, 4)];
		[view underline:nil];
		BOOL firstCharacterControlsMixedSelection =
			[[view textStorage] attribute:NSUnderlineStyleAttributeName
				atIndex:0 effectiveRange:NULL] == nil &&
			[[view textStorage] attribute:NSUnderlineStyleAttributeName
				atIndex:2 effectiveRange:NULL] == nil;

		[view setSelectedRange:NSMakeRange(2, 0)];
		NSMutableDictionary *typing = [[view typingAttributes] mutableCopy];
		[typing setObject:[NSNumber numberWithInteger:0]
			forKey:NSUnderlineStyleAttributeName];
		[view setTypingAttributes:typing];
		[typing release];
		[view underline:nil];
		BOOL typingAdded = [[[view typingAttributes] objectForKey:NSUnderlineStyleAttributeName]
			integerValue] == NSUnderlineStyleSingle;
		[view underline:nil];
		BOOL typingRemoved = [[view typingAttributes] objectForKey:NSUnderlineStyleAttributeName] == nil;
		BOOL ok = added && removed && zeroStyleTreatedAsOff &&
			firstCharacterControlsMixedSelection && typingAdded && typingRemoved;
		printf("%s\n", ok ? "PASS" : "FAIL");
		[view release];
		return ok ? 0 : 1;
	}
}
