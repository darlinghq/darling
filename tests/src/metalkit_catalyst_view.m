/* Copyright (C) 2026 Lubos Dolezel
 *
 * MTKView in Mac Catalyst is a UIView with a CAMetalLayer.  The class, layer
 * and drawing expectations hold on macOS 26.7.3 (Mac Catalyst). */
#import <UIKit/UIKit.h>
#import <MetalKit/MetalKit.h>
#import <QuartzCore/CAMetalLayer.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static int draws;

@interface DrawingView : MTKView
@end
@implementation DrawingView
- (void)drawRect:(CGRect)rect { draws++; }
@end

int main(void)
{
	@autoreleasepool {
		CHECK([MTKView superclass] == [UIView class]);
		MTKView *view = [[MTKView alloc] initWithFrame:CGRectMake(0, 0, 100, 50)];
		CHECK([view.layer isKindOfClass:[CAMetalLayer class]]);
		CHECK(view.opaque && !view.paused && !view.enableSetNeedsDisplay && view.autoResizeDrawable);
		CHECK(view.preferredFramesPerSecond == 60);
		CHECK([view respondsToSelector:@selector(displayLayer:)]);
		CHECK([MTKView instanceMethodForSelector:@selector(drawRect:)] == [UIView instanceMethodForSelector:@selector(drawRect:)]);

		/* A paused view that draws on demand draws when its layer is displayed. */
		DrawingView *drawing = [[DrawingView alloc] initWithFrame:CGRectMake(0, 0, 10, 10)];
		drawing.paused = YES;
		drawing.enableSetNeedsDisplay = YES;
		[drawing setNeedsDisplay];
		[drawing.layer displayIfNeeded];
		CHECK(draws == 1);

		/* The drawable follows the size.  Without a window server session macOS
		 * reports no size at all. */
		if (view.preferredDrawableSize.width > 0) {
			CGFloat scale = view.contentScaleFactor;
			view.bounds = CGRectMake(0, 0, 60, 40);
			CHECK(view.drawableSize.width == 60 * scale && view.drawableSize.height == 40 * scale);
		}
	}
	puts("PASS");
	return 0;
}
