// CFLAGS: -framework AppKit -fblocks
// A dynamic provider may return a catalog color; component access resolves it.
#import <AppKit/AppKit.h>
#include <stdio.h>

static NSUInteger providerCalls;
static BOOL providerReceivedAppearance;

int main(void)
{
	@autoreleasepool {
		NSColor *dynamic = [NSColor colorWithName:@"test.dynamic.catalog.color"
			dynamicProvider:^NSColor *(NSAppearance *appearance) {
				providerCalls++;
				providerReceivedAppearance = appearance != nil;
				return [NSColor systemRedColor];
			}];

		CGFloat red = 0, green = 0, blue = 0, alpha = 0;
		[dynamic getRed:&red green:&green blue:&blue alpha:&alpha];
		BOOL componentsResolved = red > 0.9 && green < 0.2 && blue < 0.2 && alpha > 0.9;
		BOOL namedColorSpace = [[dynamic colorSpaceName] isEqualToString:NSNamedColorSpace];
		BOOL catalogResolved = [[dynamic catalogNameComponent] length] > 0;
		BOOL hasIdentity = [[dynamic colorNameComponent] isEqualToString:@"test.dynamic.catalog.color"];
		BOOL ok = dynamic != nil && componentsResolved && namedColorSpace && catalogResolved &&
			hasIdentity &&
			providerCalls > 0 && providerReceivedAppearance;
		printf("%s\n", ok ? "PASS" : "FAIL");
		return ok ? 0 : 1;
	}
}
