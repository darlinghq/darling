// CFLAGS: -framework Foundation -framework AddressBook -framework AppKit -fno-objc-arc
//
// ABView viewsByIdentifierInViewHierarchy:. That the root counts, and which of two views with one identifier is kept,
// are guesses. Prints PASS, or the failures with a non-zero exit status.
#import <AppKit/AppKit.h>
#include <objc/runtime.h>
#include <stdio.h>

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

@interface NSObject (ABViewUnderTest)
+ (NSDictionary *)viewsByIdentifierInViewHierarchy:(NSView *)view;
@end

static NSView *viewIn(NSView *parent, NSString *identifier)
{
	NSView *view = [[[NSView alloc] initWithFrame: NSMakeRect(0, 0, 10, 10)] autorelease];
	view.identifier = identifier;
	[parent addSubview: view];
	return view;
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		NSView *root = viewIn(nil, @"root");
		NSView *plain = viewIn(root, nil);
		viewIn(root, @"");
		NSView *deep = viewIn(plain, @"deep");
		viewIn(root, @"twice");
		NSView *second = viewIn(root, @"twice");

		id abView = objc_getClass("ABView");
		NSDictionary *views = [abView viewsByIdentifierInViewHierarchy: root];
		CHECK(views.count == 3);
		CHECK(views[@"root"] == root && views[@"deep"] == deep && views[@"twice"] == second);

		NSDictionary *none = [abView viewsByIdentifierInViewHierarchy: nil];
		CHECK(none != nil && none.count == 0);

		// Any other message still gets the stub's nil.
		SEL unknown = NSSelectorFromString(@"abvUnknownMessage");
		CHECK([abView performSelector: unknown] == nil);
		CHECK([[[abView new] autorelease] performSelector: unknown] == nil);
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
