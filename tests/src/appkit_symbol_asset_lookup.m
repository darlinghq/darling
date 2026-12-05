// CFLAGS: -framework AppKit
// Missing symbol names in a bundle resolve to nil without fabricating artwork.
#import <AppKit/AppKit.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		NSBundle *bundle = [NSBundle mainBundle];
		NSImage *custom = [NSImage imageWithSymbolName:@"codex.missing.custom.symbol"
			bundle:bundle variableValue:0.5];
		NSImage *system = [NSImage imageWithSystemSymbolName:@"codex.missing.system.symbol"
			accessibilityDescription:nil];
		BOOL ok = custom == nil && system == nil;
		printf("%s\n", ok ? "PASS" : "FAIL");
		return ok ? 0 : 1;
	}
}
