/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#define GL_GLEXT_PROTOTYPES 1
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <OpenGL/OpenGL.h>
#import <OpenGL/gl.h>
#import <OpenGL/glext.h>

#include <crt_externs.h>
#include <mach-o/loader.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

extern uint32_t dyld_get_active_platform(void);
extern uint32_t dyld_get_sdk_version(const struct mach_header *header);

@interface CALayer (BackdropTest)
@property (nonatomic) CGColorRef darlingFallbackColor;
@property (nonatomic) BOOL darlingFillsSuperlayerBounds;
@end

enum { Width = 280, Height = 180 };
static uint8_t pixels[Width * Height * 4];

static void expect(BOOL passed, const char *description)
{
	if (!passed) {
		fprintf(stderr, "FAIL: %s\n", description);
		exit(1);
	}
}

static void render(CARenderer *renderer, CFTimeInterval time)
{
	[CATransaction flush];
	glViewport(0, 0, Width, Height);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, Width, 0, Height, -1, 1);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	[renderer beginFrameAtTime:time timeStamp:NULL];
	[renderer render];
	[renderer endFrame];
	glReadPixels(0, 0, Width, Height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
}

static const uint8_t *pixel(int x, int y)
{
	return pixels + 4 * (y * Width + x);
}

static CALayer *backdrop(UIView *view)
{
	Class cls = NSClassFromString(@"CABackdropLayer");
	for (CALayer *layer in view.layer.sublayers)
		if ([layer isKindOfClass:cls])
			return layer;
	return nil;
}

static void effects(void)
{
	CGLPixelFormatAttribute attributes[] = {0};
	CGLPixelFormatObj format = NULL;
	CGLContextObj context = NULL;
	GLint screenCount = 0;
	expect(CGLChoosePixelFormat(attributes, &format, &screenCount) == kCGLNoError && format != NULL,
	       "OpenGL pixel format");
	expect(CGLCreateContext(format, NULL, &context) == kCGLNoError &&
	       CGLSetCurrentContext(context) == kCGLNoError, "OpenGL context");
	CGLReleasePixelFormat(format);
	GLuint framebuffer, buffer;
	glGenFramebuffers(1, &framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glGenRenderbuffers(1, &buffer);
	glBindRenderbuffer(GL_RENDERBUFFER, buffer);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, Width, Height);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, buffer);
	expect(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "drawable");

	UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, Width, Height)];
	root.backgroundColor = UIColor.blackColor;
	UIView *right = [[UIView alloc] initWithFrame:CGRectMake(140, 0, 140, Height)];
	right.backgroundColor = UIColor.whiteColor;
	[root addSubview:right];

	UIVisualEffectView *view = [[UIVisualEffectView alloc] initWithEffect:nil];
	view.frame = CGRectMake(50, 30, 180, 120);
	view.overrideUserInterfaceStyle = UIUserInterfaceStyleLight;
	CALayer *backing = view.layer;
	backing.cornerRadius = 24;
	view.clipsToBounds = YES;
	UIView *content = view.contentView;
	UIView *green = [[UIView alloc] initWithFrame:CGRectMake(60, 60, 60, 16)];
	green.backgroundColor = UIColor.greenColor;
	[content addSubview:green];
	[root addSubview:view];

	CARenderer *renderer = [CARenderer rendererWithCGLContext:context options:nil];
	renderer.layer = root.layer;
	renderer.bounds = root.bounds;
	render(renderer, CACurrentMediaTime());
	expect(backdrop(view) == nil && view.backgroundColor == nil && pixel(139, 55)[0] == 0,
	       "nil effect leaves the scene sharp");

	view.effect = [UIBlurEffect effectWithStyle:UIBlurEffectStyleSystemUltraThinMaterial];
	CALayer *material = backdrop(view);
	expect(material != nil && material.darlingFillsSuperlayerBounds && material.backgroundFilters.count == 2 &&
	       [[material.backgroundFilters.lastObject valueForKey:@"inputAmount"] doubleValue] > 1,
	       "effect uses a QuartzCore backdrop");
	expect(view.layer == backing && view.subviews.count == 1 && view.subviews.firstObject == content &&
	       CGColorEqualToColor(view.backgroundColor.CGColor, backing.backgroundColor),
	       "public view and layer state");
	render(renderer, CACurrentMediaTime());
	expect(pixel(50, 30)[0] == 0 && pixel(75, 35)[0] > 45, "blur and tint follow rounded clipping");
	expect(pixel(139, 55)[0] > 110 && pixel(139, 55)[0] < 180, "blur crosses the scene edge");
	expect(pixel(115, 95)[0] < 5 && pixel(115, 95)[1] > 245, "content above stays sharp");
	unsigned light = pixel(139, 55)[0];

	view.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
	render(renderer, CACurrentMediaTime());
	expect(pixel(139, 55)[0] + 25 < light, "appearance updates the tint");
	CGFloat ultraThin = CGColorGetAlpha(material.backgroundColor);
	for (NSInteger style = UIBlurEffectStyleSystemThinMaterial; style <= UIBlurEffectStyleSystemThickMaterial; style++) {
		view.effect = [UIBlurEffect effectWithStyle:style];
		CGFloat alpha = CGColorGetAlpha(material.backgroundColor);
		/* The two thinnest look the same on macOS 27.3. */
		expect(alpha >= ultraThin, "system materials get more opaque");
		ultraThin = alpha;
	}

	UIGlassEffect *glass = [UIGlassEffect effectWithStyle:UIGlassEffectStyleRegular];
	UIColor *tint = [UIColor colorWithRed:.25 green:.5 blue:.75 alpha:.8];
	glass.tintColor = tint;
	view.effect = glass;
	expect(CGColorEqualToColor(material.backgroundColor, tint.CGColor) &&
	       CGColorEqualToColor(material.darlingFallbackColor, tint.CGColor) &&
	       CGColorEqualToColor(view.backgroundColor.CGColor, tint.CGColor),
	       "glass tint and fallback keep the requested components and alpha");

	CGRect original = view.bounds;
	view.frame = CGRectMake(50, 30, 210, 120);
	[view layoutIfNeeded];
	expect(CGRectEqualToRect(material.frame, view.bounds), "layout resizes the material");
	CABasicAnimation *resize = [CABasicAnimation animationWithKeyPath:@"bounds"];
	CFTimeInterval start = CACurrentMediaTime();
	resize.beginTime = start;
	resize.duration = 4;
	resize.timingFunction = [CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionLinear];
	resize.fromValue = [NSValue valueWithCGRect:original];
	resize.toValue = [NSValue valueWithCGRect:view.bounds];
	[backing addAnimation:resize forKey:@"bounds"];
	render(renderer, start + 2);
	expect(pixel(248, 85)[0] < 245 && pixel(256, 85)[0] == 255, "blur follows the interpolated bounds");
	[backing removeAnimationForKey:@"bounds"];

	view.effect = nil;
	render(renderer, CACurrentMediaTime());
	expect(backdrop(view) == nil && view.backgroundColor == nil && pixel(139, 55)[0] == 0,
	       "clearing an effect removes the material");
	renderer.layer = nil;
	glDeleteRenderbuffers(1, &buffer);
	glDeleteFramebuffers(1, &framebuffer);
	CGLSetCurrentContext(NULL);
	CGLReleaseContext(context);
}

static void barGlass(void)
{
	UINavigationBar *bar = [[UINavigationBar alloc] initWithFrame:CGRectMake(0, 0, 400, 44)];
	UINavigationItem *entry = [[UINavigationItem alloc] initWithTitle:@"Title"];
	UIBarButtonItem *button = [[UIBarButtonItem alloc] initWithTitle:@"Done" style:UIBarButtonItemStyleDone
	                                                       target:nil action:NULL];
	UIColor *tint = [UIColor colorWithRed:.25 green:.5 blue:.75 alpha:.8];
	button.tintColor = tint;
	entry.rightBarButtonItem = button;
	bar.items = @[entry];
	[bar setNeedsLayout];
	[bar layoutIfNeeded];

	CALayer *material = nil;
	for (UIView *subview in bar.subviews) {
		material = backdrop(subview);
		if (material != nil)
			break;
	}
	BOOL supportsGlass = dyld_get_sdk_version((const struct mach_header *)_NSGetMachExecuteHeader()) >= 0x1a0000 &&
	    ![[[NSBundle mainBundle] objectForInfoDictionaryKey:@"UIDesignRequiresCompatibility"] boolValue];
	if (supportsGlass)
		expect(material != nil && CGColorEqualToColor(material.backgroundColor, tint.CGColor),
		       "prominent bar glass uses the shared material and exact tint");
	else
		expect(material == nil, "bar glass follows the existing SDK gate");
}

static unsigned softwareColor(CALayer *layer, CGPoint point)
{
	uint8_t rgba[4] = {0, 0, 0, 0};
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(rgba, 1, 1, 8, 4, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	expect(context != NULL, "software drawing context");
	CGContextTranslateCTM(context, -point.x, -point.y);
	[layer renderInContext:context];
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return rgba[0];
}

static void popover(void)
{
	UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 640, 480)];
	window.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
	UIViewController *presenter = [UIViewController new];
	window.rootViewController = presenter;
	[window makeKeyAndVisible];
	UIView *source = [[UIView alloc] initWithFrame:CGRectMake(300, 45, 28, 30)];
	[presenter.view addSubview:source];

	UIViewController *content = [UIViewController new];
	content.preferredContentSize = CGSizeMake(240, 160);
	content.modalPresentationStyle = UIModalPresentationPopover;
	UIPopoverPresentationController *presentation = content.popoverPresentationController;
	presentation.sourceView = source;
	presentation.sourceRect = source.bounds;
	presentation.permittedArrowDirections = UIPopoverArrowDirectionUp;
	[presenter presentViewController:content animated:NO completion:nil];
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.2]];
	UIView *balloon = presentation.presentedView;
	CAShapeLayer *shape = (CAShapeLayer *)balloon.layer;
	expect([shape isKindOfClass:CAShapeLayer.class] && shape.fillColor != NULL &&
	       shape.shadowOpacity > 0 && [content.view isDescendantOfView:balloon], "balloon public state");

	/* QUIRK: the dark Mac Catalyst balloon mixes a gray tint with the
	 * blurred window. The other platform keeps its existing solid surface. */
	uint32_t platform = dyld_get_active_platform();
	if (platform != PLATFORM_IOS && platform != PLATFORM_IOSSIMULATOR) {
		CALayer *background = backdrop(balloon);
		expect(background != nil && [background.mask isKindOfClass:CAShapeLayer.class] &&
		       CGPathEqualToPath(((CAShapeLayer *)background.mask).path, shape.path), "arrow shares the mask path");
		expect(fabs(CGColorGetAlpha(background.backgroundColor) - .35) < .001 &&
		       fabs(CGColorGetAlpha(background.darlingFallbackColor) - 1) < .001 &&
		       [[[background.backgroundFilters firstObject] valueForKey:@"inputRadius"] doubleValue] == 14,
		       "measured popover radius and dark tint");
		CGPoint point = CGPointMake(0, 5);
		while (point.x < CGRectGetWidth(shape.bounds) &&
		       !CGPathContainsPoint(shape.path, NULL, point, false))
			point.x += 1;
		point.x += 3;
		unsigned gray = softwareColor(shape, point);
		expect(gray >= 48 && gray <= 54, "software rendering uses the opaque popover fallback");
	}
	presentation.backgroundColor = [UIColor colorWithRed:1 green:0 blue:0 alpha:.4];
	expect(backdrop(balloon) == nil && CGColorGetComponents(shape.fillColor)[0] > .9,
	       "custom color replaces the material");
	[presenter dismissViewControllerAnimated:NO completion:nil];
	window.hidden = YES;
}

int main(void)
{
	@autoreleasepool {
		effects();
		barGlass();
		popover();
	}
	puts("PASS");
	return 0;
}
