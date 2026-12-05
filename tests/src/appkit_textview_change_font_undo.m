// CFLAGS: -framework AppKit
// A selected font change is an undoable formatting action when allowsUndo is enabled.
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

@interface UndoManagerDelegate : NSObject {
	NSUndoManager *_manager;
}
- (NSUndoManager *)undoManagerForTextView:(NSTextView *)textView;
@end

@implementation UndoManagerDelegate
- (void)dealloc
{
	[_manager release];
	[super dealloc];
}
- (NSUndoManager *)undoManagerForTextView:(NSTextView *)textView
{
	if (_manager == nil)
		_manager = [[NSUndoManager alloc] init];
	return _manager;
}
@end

int main(void)
{
	@autoreleasepool {
		NSTextView *view = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 200, 60)];
		UndoManagerDelegate *delegate = [[[UndoManagerDelegate alloc] init] autorelease];
		[view setDelegate:delegate];
		view.allowsUndo = YES;
		[view setString:@"sample text"];
		NSFont *original = [NSFont systemFontOfSize:12];
		NSFont *secondOriginal = [NSFont systemFontOfSize:14];
		NSFont *changed = [NSFont boldSystemFontOfSize:16];
		[view setFont:original range:NSMakeRange(0, 5)];
		[view setFont:secondOriginal range:NSMakeRange(5, 6)];
		[view setSelectedRange:NSMakeRange(0, 11)];
		TestFontConverter *converter = [[[TestFontConverter alloc] init] autorelease];
		converter.replacement = changed;
		[view changeFont:converter];
		NSFont *firstChanged = [[view textStorage] attribute:NSFontAttributeName atIndex:2 effectiveRange:NULL];
		NSFont *secondChanged = [[view textStorage] attribute:NSFontAttributeName atIndex:8 effectiveRange:NULL];
		BOOL changedSelection = [firstChanged isEqual:changed] && [secondChanged isEqual:changed];
		[[view undoManager] undo];
		NSFont *firstRestored = [[view textStorage] attribute:NSFontAttributeName atIndex:2 effectiveRange:NULL];
		NSFont *secondRestored = [[view textStorage] attribute:NSFontAttributeName atIndex:8 effectiveRange:NULL];
		BOOL undone = [firstRestored isEqual:original] && [secondRestored isEqual:secondOriginal];
		BOOL ok = changedSelection && undone;
		printf("%s\n", ok ? "PASS" : "FAIL");
		[view release];
		return ok ? 0 : 1;
	}
}
