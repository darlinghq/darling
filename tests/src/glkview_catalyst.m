// Copyright (C) 2026 Lubos Dolezel

// GLKView under Mac Catalyst, from its documentation: -display and -setNeedsDisplay ask the
// delegate to draw into the view's own framebuffer, and -snapshot returns what was drawn.
#import <UIKit/UIApplication.h>
#import <UIKit/UIApplicationDelegate.h>
#import <UIKit/UIImage.h>
#import <UIKit/UIViewController.h>
#import <UIKit/UIWindow.h>
#import <OpenGLES/EAGL.h>
#import <OpenGLES/ES2/gl.h>
#include <stdio.h>
#include <stdlib.h>

// The part of <GLKit/GLKView.h> used here.
@class GLKView;
@protocol GLKViewDelegate <NSObject>
- (void)glkView:(GLKView *)view drawInRect:(CGRect)rect;
@end
@interface GLKView : UIView
@property (nonatomic, weak) id<GLKViewDelegate> delegate;
@property (nonatomic, strong) EAGLContext *context;
@property (nonatomic, readonly) NSInteger drawableWidth;
@property (nonatomic, readonly) NSInteger drawableHeight;
@property (nonatomic, readonly) UIImage *snapshot;
- (instancetype)initWithFrame:(CGRect)frame context:(EAGLContext *)context;
- (void)bindDrawable;
- (void)display;
@end

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL: line %d: %s\n", __LINE__, #x); failures++; } } while (0)

@interface Delegate : UIResponder <UIApplicationDelegate, GLKViewDelegate>
@property (nonatomic, strong) UIWindow *window;
@property (nonatomic, strong) GLKView *view;
@property (nonatomic) int draws;
@end

@implementation Delegate

- (void)glkView:(GLKView *)view drawInRect:(CGRect)rect
{
	unsigned char pixel[4] = { 0 };

	self.draws++;
	CHECK(view == self.view && rect.size.width == 64 && rect.size.height == 32);
	CHECK([EAGLContext currentContext] == view.context);
	CHECK(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
	glClearColor(0, 1, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	glReadPixels(view.drawableWidth / 2, view.drawableHeight / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
	CHECK(pixel[0] < 10 && pixel[1] > 245 && pixel[2] < 10 && pixel[3] > 245);
}

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	EAGLContext *context = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES2];
	if (!context) {
		puts("SKIP: no OpenGL ES 2 context");
		exit(77);
	}
	self.view = [[GLKView alloc] initWithFrame:CGRectMake(0, 0, 64, 32) context:context];
	self.view.delegate = self;
	UIViewController *controller = [UIViewController new];
	[controller.view addSubview:self.view];
	self.window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 64, 32)];
	self.window.rootViewController = controller;
	[self.window makeKeyAndVisible];
	[self performSelector:@selector(run) withObject:nil afterDelay:0.5];
	return YES;
}

- (void)run
{
	int draws = self.draws;
	[self.view display];
	CHECK(self.draws == draws + 1);
	CHECK(self.view.drawableWidth >= 64 && self.view.drawableHeight >= 32);

	UIImage *image = self.view.snapshot;
	CHECK(image != nil && image.size.width == 64 && image.size.height == 32);
	if (image) {
		unsigned char pixel[4] = { 0 };
		CGColorSpaceRef colors = CGColorSpaceCreateDeviceRGB();
		CGContextRef bitmap = CGBitmapContextCreate(pixel, 1, 1, 8, 4, colors,
			kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
		CGContextDrawImage(bitmap, CGRectMake(-10, -10, CGImageGetWidth(image.CGImage),
			CGImageGetHeight(image.CGImage)), image.CGImage);
		CHECK(pixel[0] < 40 && pixel[1] > 215 && pixel[2] < 40);
		CGContextRelease(bitmap);
		CGColorSpaceRelease(colors);
	}

	draws = self.draws;
	[self.view setNeedsDisplay];
	[self performSelector:@selector(finish:) withObject:@(draws) afterDelay:0.5];
}

- (void)finish:(NSNumber *)before
{
	CHECK(self.draws > before.intValue);
	if (!failures)
		puts("PASS");
	exit(failures != 0);
}

@end

int main(int argc, char **argv)
{
	return UIApplicationMain(argc, argv, nil, @"Delegate");
}
