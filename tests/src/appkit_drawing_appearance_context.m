// CFLAGS: -framework AppKit
// Drawing appearance is nested, restored after exceptions, and inherited by NSView drawing.
#import <AppKit/AppKit.h>
#include <stdio.h>

@interface AppearanceProbeView : NSView {
	NSAppearance *_observedAppearance;
}
@property (readonly) NSAppearance *observedAppearance;
@end

@implementation AppearanceProbeView
- (void)dealloc
{
	[_observedAppearance release];
	[super dealloc];
}
- (NSAppearance *)observedAppearance
{
	return _observedAppearance;
}
- (void)drawRect:(NSRect)rect
{
	[_observedAppearance release];
	_observedAppearance = [[NSAppearance currentDrawingAppearance] retain];
}
@end

int main(void)
{
	@autoreleasepool {
		NSAppearance *aqua = [NSAppearance appearanceNamed:NSAppearanceNameAqua];
		NSAppearance *dark = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
		[NSAppearance setCurrentAppearance:aqua];
		__block BOOL nested = YES;
		@try {
			[dark performAsCurrentDrawingAppearance:^{
				nested = nested && [NSAppearance currentDrawingAppearance] == dark;
				@try {
					[aqua performAsCurrentDrawingAppearance:^{
						nested = nested && [NSAppearance currentDrawingAppearance] == aqua;
						[NSException raise:@"AppearanceProbe" format:@"restore nested scope"];
					}];
				} @catch (NSException *exception) {
					(void)exception;
				}
				nested = nested && [NSAppearance currentDrawingAppearance] == dark;
				[NSException raise:@"AppearanceProbe" format:@"restore outer scope"];
			}];
		} @catch (NSException *exception) {
			(void)exception;
		}
		BOOL restored = [NSAppearance currentDrawingAppearance] == aqua;

		AppearanceProbeView *view = [[AppearanceProbeView alloc]
			initWithFrame:NSMakeRect(0, 0, 20, 20)];
		view.appearance = dark;
		[NSApplication sharedApplication];
		NSWindow *window = [[NSWindow alloc]
			initWithContentRect:NSMakeRect(0, 0, 20, 20)
			styleMask:0 backing:NSBackingStoreBuffered defer:NO];
		[window setReleasedWhenClosed:NO];
		[window setContentView:view];
		BOOL canDraw = [view canDraw];
		[view displayRectIgnoringOpacity:NSMakeRect(0, 0, 20, 20)];
		BOOL viewAppearance = view.observedAppearance == dark;
		[window close];
		[window release];
		[view release];

		NSColor *dynamic = [NSColor colorWithName:@"test.drawing.appearance.color"
			dynamicProvider:^NSColor *(NSAppearance *appearance) {
				return [appearance.name isEqualToString:NSAppearanceNameDarkAqua]
					? [NSColor systemRedColor] : [NSColor systemBlueColor];
			}];
		__block CGFloat darkRed = 0, darkBlue = 0, lightRed = 0, lightBlue = 0;
		[dark performAsCurrentDrawingAppearance:^{
			[dynamic getRed:&darkRed green:NULL blue:&darkBlue alpha:NULL];
		}];
		[aqua performAsCurrentDrawingAppearance:^{
			[dynamic getRed:&lightRed green:NULL blue:&lightBlue alpha:NULL];
		}];
		BOOL dynamicResolvedByAppearance = darkRed > 0.9 && darkBlue < 0.2 &&
			lightBlue > 0.9 && lightRed < 0.2;

		BOOL ok = nested && restored && canDraw && viewAppearance &&
			dynamicResolvedByAppearance;
		printf("%s\n", ok ? "PASS" : "FAIL");
		return ok ? 0 : 1;
	}
}
