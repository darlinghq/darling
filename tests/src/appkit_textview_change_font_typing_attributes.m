// CFLAGS: -framework AppKit
// A font action at an insertion point updates attributes used for later typing.
#import <AppKit/AppKit.h>
#include <stdio.h>

@interface TestFontConverter : NSObject
@property (retain) NSFont *replacement;
- (NSFont *)convertFont:(NSFont *)font;
@end

@implementation TestFontConverter
- (NSFont *)convertFont:(NSFont *)font
{
	return self.replacement;
}
@end

int main(void)
{
	@autoreleasepool {
		NSTextView *view = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 200, 60)];
		[view setEditable:YES];
		[view setRichText:YES];
		[view setString:@"existing"];
		[view setSelectedRange:NSMakeRange([[view string] length], 0)];

		NSFont *changed = [NSFont boldSystemFontOfSize:18];
		TestFontConverter *converter = [[[TestFontConverter alloc] init] autorelease];
		converter.replacement = changed;
		[view changeFont:converter];

		BOOL typingFontChanged = [[[view typingAttributes]
			objectForKey:NSFontAttributeName] isEqual:changed];
		[view insertText:@"x"];
		NSUInteger insertedIndex = [[view string] length] - 1;
		NSFont *insertedFont = [[view textStorage]
			attribute:NSFontAttributeName atIndex:insertedIndex effectiveRange:NULL];
		BOOL insertedWithChangedFont = [insertedFont isEqual:changed];
		BOOL ok = typingFontChanged && insertedWithChangedFont;
		printf("%s\n", ok ? "PASS" : "FAIL");
		[view release];
		return ok ? 0 : 1;
	}
}
