/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <OpenGLES/EAGL.h>
#import <OpenGLES/EAGLDrawable.h>
#import <OpenGLES/ES2/gl.h>
#include <stdlib.h>
#include <string.h>

typedef NS_ENUM(GLint, GLKViewDrawableColorFormat) {
	GLKViewDrawableColorFormatRGBA8888 = 0,
	GLKViewDrawableColorFormatRGB565,
	GLKViewDrawableColorFormatSRGBA8888,
};

typedef NS_ENUM(GLint, GLKViewDrawableDepthFormat) {
	GLKViewDrawableDepthFormatNone = 0,
	GLKViewDrawableDepthFormat16,
	GLKViewDrawableDepthFormat24,
};

typedef NS_ENUM(GLint, GLKViewDrawableStencilFormat) {
	GLKViewDrawableStencilFormatNone = 0,
	GLKViewDrawableStencilFormat8,
};

typedef NS_ENUM(GLint, GLKViewDrawableMultisample) {
	GLKViewDrawableMultisampleNone = 0,
	GLKViewDrawableMultisample4X,
};

@class GLKView, GLKViewController;

@protocol GLKViewDelegate <NSObject>
@required
- (void)glkView:(GLKView *)view drawInRect:(CGRect)rect;
@end

@protocol GLKViewControllerDelegate <NSObject>
@required
- (void)glkViewControllerUpdate:(GLKViewController *)controller;
@optional
- (void)glkViewController:(GLKViewController *)controller willPause:(BOOL)pause;
@end

@interface GLKView : UIView
@property (nonatomic, weak, nullable) id<GLKViewDelegate> delegate;
@property (nonatomic, strong, nullable) EAGLContext *context;
@property (nonatomic, readonly) NSInteger drawableWidth;
@property (nonatomic, readonly) NSInteger drawableHeight;
@property (nonatomic) GLKViewDrawableColorFormat drawableColorFormat;
@property (nonatomic) GLKViewDrawableDepthFormat drawableDepthFormat;
@property (nonatomic) GLKViewDrawableStencilFormat drawableStencilFormat;
@property (nonatomic) GLKViewDrawableMultisample drawableMultisample;
@property (nonatomic) BOOL enableSetNeedsDisplay;
@property (nonatomic, readonly, nullable) UIImage *snapshot;
- (instancetype)initWithFrame:(CGRect)frame context:(EAGLContext *)context;
- (void)bindDrawable;
- (void)deleteDrawable;
- (void)display;
@end

@implementation GLKView {
	GLuint _framebuffer;
	GLuint _colorRenderbuffer;
	GLuint _depthRenderbuffer;
	GLint _drawableWidth;
	GLint _drawableHeight;
}

+ (Class)layerClass
{
	return NSClassFromString(@"CAEAGLLayer") ?: [CALayer class];
}

- (void)_glkCommonInit
{
	_enableSetNeedsDisplay = YES;
	_drawableColorFormat = GLKViewDrawableColorFormatRGBA8888;
	_drawableDepthFormat = GLKViewDrawableDepthFormatNone;
	_drawableStencilFormat = GLKViewDrawableStencilFormatNone;
	_drawableMultisample = GLKViewDrawableMultisampleNone;
	self.opaque = YES;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		[self _glkCommonInit];
	}
	return self;
}

- (instancetype)initWithFrame:(CGRect)frame context:(EAGLContext *)context
{
	if ((self = [self initWithFrame:frame])) {
		_context = context;
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		[self _glkCommonInit];
	}
	return self;
}

- (void)dealloc
{
	[self deleteDrawable];
}

- (NSInteger)drawableWidth
{
	if (_drawableWidth > 0)
		return _drawableWidth;
	CGFloat scale = self.contentScaleFactor > 0 ? self.contentScaleFactor : 1.0;
	return (NSInteger)(self.bounds.size.width * scale);
}

- (NSInteger)drawableHeight
{
	if (_drawableHeight > 0)
		return _drawableHeight;
	CGFloat scale = self.contentScaleFactor > 0 ? self.contentScaleFactor : 1.0;
	return (NSInteger)(self.bounds.size.height * scale);
}

- (void)setContext:(EAGLContext *)context
{
	if (_context != context) {
		[self deleteDrawable];
		_context = context;
	}
}

- (void)_createDrawableIfNeeded
{
	if (!_context || _framebuffer != 0)
		return;

	EAGLContext *prev = [EAGLContext currentContext];
	if (prev != _context)
		[EAGLContext setCurrentContext:_context];

	CALayer *layer = self.layer;
	if ([layer respondsToSelector:@selector(setDrawableProperties:)]) {
		NSString *fmt = kEAGLColorFormatRGBA8;
		if (_drawableColorFormat == GLKViewDrawableColorFormatRGB565)
			fmt = kEAGLColorFormatRGB565;
		else if (_drawableColorFormat == GLKViewDrawableColorFormatSRGBA8888)
			fmt = kEAGLColorFormatSRGBA8;
		[(id<EAGLDrawable>)layer setDrawableProperties:@{
			kEAGLDrawablePropertyRetainedBacking: @NO,
			kEAGLDrawablePropertyColorFormat: fmt,
		}];
	}

	glGenFramebuffers(1, &_framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, _framebuffer);

	glGenRenderbuffers(1, &_colorRenderbuffer);
	glBindRenderbuffer(GL_RENDERBUFFER, _colorRenderbuffer);
	if ([layer conformsToProtocol:@protocol(EAGLDrawable)]) {
		[_context renderbufferStorage:GL_RENDERBUFFER fromDrawable:(id<EAGLDrawable>)layer];
	}
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, _colorRenderbuffer);

	glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_WIDTH, &_drawableWidth);
	glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_HEIGHT, &_drawableHeight);

	if (_drawableWidth > 0 && _drawableHeight > 0 && _drawableDepthFormat != GLKViewDrawableDepthFormatNone) {
		glGenRenderbuffers(1, &_depthRenderbuffer);
		glBindRenderbuffer(GL_RENDERBUFFER, _depthRenderbuffer);
		GLenum depthFmt = (_drawableDepthFormat == GLKViewDrawableDepthFormat16) ? GL_DEPTH_COMPONENT16 : GL_DEPTH_COMPONENT16;
		glRenderbufferStorage(GL_RENDERBUFFER, depthFmt, _drawableWidth, _drawableHeight);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, _depthRenderbuffer);
	}

	if (prev != _context)
		[EAGLContext setCurrentContext:prev];
}

- (void)bindDrawable
{
	if (!_context)
		return;
	[EAGLContext setCurrentContext:_context];
	[self _createDrawableIfNeeded];
	if (_framebuffer) {
		glBindFramebuffer(GL_FRAMEBUFFER, _framebuffer);
		if (_drawableWidth > 0 && _drawableHeight > 0)
			glViewport(0, 0, _drawableWidth, _drawableHeight);
	}
}

- (void)deleteDrawable
{
	if (!_context || (_framebuffer == 0 && _colorRenderbuffer == 0 && _depthRenderbuffer == 0))
		return;
	EAGLContext *prev = [EAGLContext currentContext];
	if (prev != _context)
		[EAGLContext setCurrentContext:_context];
	if (_depthRenderbuffer) {
		glDeleteRenderbuffers(1, &_depthRenderbuffer);
		_depthRenderbuffer = 0;
	}
	if (_colorRenderbuffer) {
		glDeleteRenderbuffers(1, &_colorRenderbuffer);
		_colorRenderbuffer = 0;
	}
	if (_framebuffer) {
		glDeleteFramebuffers(1, &_framebuffer);
		_framebuffer = 0;
	}
	_drawableWidth = 0;
	_drawableHeight = 0;
	if (prev != _context)
		[EAGLContext setCurrentContext:prev];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	[self deleteDrawable];
	if (_enableSetNeedsDisplay) {
		[self setNeedsDisplay];
	}
}

- (void)display
{
	if (!_context)
		return;
	[self bindDrawable];
	if ([_delegate respondsToSelector:@selector(glkView:drawInRect:)]) {
		[_delegate glkView:self drawInRect:self.bounds];
	} else {
		[self drawRect:self.bounds];
	}
	if (_colorRenderbuffer) {
		glBindRenderbuffer(GL_RENDERBUFFER, _colorRenderbuffer);
		[_context presentRenderbuffer:GL_RENDERBUFFER];
	}
}

// UIView only asks the layer to display for classes that override -drawRect:, but a GLKView with
// enableSetNeedsDisplay draws through its delegate when it is marked.
- (void)setNeedsDisplay
{
	[super setNeedsDisplay];
	if (_enableSetNeedsDisplay)
		[self.layer setNeedsDisplay];
}

- (void)setNeedsDisplayInRect:(CGRect)rect
{
	[self setNeedsDisplay];
}

- (void)displayLayer:(CALayer *)layer
{
	if (_enableSetNeedsDisplay)
		[self display];
}

static void releasePixels(void *info, const void *data, size_t size)
{
	free(info);
}

// The contents are drawn again into the drawable and read back without being presented: a presented
// drawable is not retained.
- (UIImage *)snapshot
{
	EAGLContext *previous = [EAGLContext currentContext];
	if (!_context)
		return nil;
	[self bindDrawable];
	if (_drawableWidth <= 0 || _drawableHeight <= 0) {
		[EAGLContext setCurrentContext:previous];
		return nil;
	}
	if ([_delegate respondsToSelector:@selector(glkView:drawInRect:)])
		[_delegate glkView:self drawInRect:self.bounds];
	else
		[self drawRect:self.bounds];

	size_t width = _drawableWidth, height = _drawableHeight, row = width * 4;
	unsigned char *pixels = malloc(row * height * 2);
	if (!pixels) {
		[EAGLContext setCurrentContext:previous];
		return nil;
	}
	unsigned char *bottomUp = pixels + row * height;
	glBindFramebuffer(GL_FRAMEBUFFER, _framebuffer);
	glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, bottomUp);
	for (size_t y = 0; y < height; y++)
		memcpy(pixels + y * row, bottomUp + (height - 1 - y) * row, row);
	[EAGLContext setCurrentContext:previous];

	CGDataProviderRef provider = CGDataProviderCreateWithData(pixels, pixels, row * height, releasePixels);
	CGColorSpaceRef colors = CGColorSpaceCreateDeviceRGB();
	CGBitmapInfo info = (self.opaque ? kCGImageAlphaNoneSkipLast : kCGImageAlphaPremultipliedLast)
		| kCGBitmapByteOrder32Big;
	CGImageRef image = CGImageCreate(width, height, 8, 32, row, colors, info, provider, NULL, false,
		kCGRenderingIntentDefault);
	UIImage *result = [UIImage imageWithCGImage:image
		scale:self.contentScaleFactor > 0 ? self.contentScaleFactor : 1.0 orientation:UIImageOrientationUp];
	CGImageRelease(image);
	CGColorSpaceRelease(colors);
	CGDataProviderRelease(provider);
	return result;
}

@end

@interface GLKViewController : UIViewController <GLKViewDelegate>
@property (nonatomic, weak, nullable) id<GLKViewControllerDelegate> delegate;
@property (nonatomic) NSInteger preferredFramesPerSecond;
@property (nonatomic, readonly) NSInteger framesPerSecond;
@property (nonatomic, getter=isPaused) BOOL paused;
@property (nonatomic, readonly) NSInteger framesDisplayed;
@property (nonatomic, readonly) NSTimeInterval timeSinceFirstResume;
@property (nonatomic, readonly) NSTimeInterval timeSinceLastResume;
@property (nonatomic, readonly) NSTimeInterval timeSinceLastUpdate;
@property (nonatomic, readonly) NSTimeInterval timeSinceLastDraw;
@property (nonatomic) BOOL pauseOnWillResignActive;
@property (nonatomic) BOOL resumeOnDidBecomeActive;
@end

@implementation GLKViewController {
	CADisplayLink *_displayLink;
	CFTimeInterval _firstResumeTime;
	CFTimeInterval _lastResumeTime;
	CFTimeInterval _lastUpdateTime;
	CFTimeInterval _lastDrawTime;
}

- (void)_glkVCCommonInit
{
	_preferredFramesPerSecond = 30;
	_pauseOnWillResignActive = YES;
	_resumeOnDidBecomeActive = YES;
}

- (instancetype)initWithNibName:(nullable NSString *)nibNameOrNil bundle:(nullable NSBundle *)nibBundleOrNil
{
	if ((self = [super initWithNibName:nibNameOrNil bundle:nibBundleOrNil])) {
		[self _glkVCCommonInit];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		[self _glkVCCommonInit];
	}
	return self;
}

- (void)loadView
{
	GLKView *v = [[GLKView alloc] initWithFrame:[[UIScreen mainScreen] bounds]];
	v.delegate = self;
	self.view = v;
}

- (void)viewDidLoad
{
	[super viewDidLoad];
	if ([self.view isKindOfClass:[GLKView class]]) {
		GLKView *glkView = (GLKView *)self.view;
		if (!glkView.delegate)
			glkView.delegate = self;
	}
}

- (void)viewDidAppear:(BOOL)animated
{
	[super viewDidAppear:animated];
	if (!_paused)
		[self _startDisplayLink];
}

- (void)viewWillDisappear:(BOOL)animated
{
	[super viewWillDisappear:animated];
	[self _stopDisplayLink];
}

- (void)dealloc
{
	[self _stopDisplayLink];
}

- (void)_startDisplayLink
{
	if (_displayLink)
		return;
	CFTimeInterval now = CACurrentMediaTime();
	if (_firstResumeTime == 0)
		_firstResumeTime = now;
	_lastResumeTime = now;
	_displayLink = [CADisplayLink displayLinkWithTarget:self selector:@selector(_step:)];
	[_displayLink addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
}

- (void)_stopDisplayLink
{
	[_displayLink invalidate];
	_displayLink = nil;
}

- (void)setPaused:(BOOL)paused
{
	if (_paused == paused)
		return;
	if ([_delegate respondsToSelector:@selector(glkViewController:willPause:)]) {
		[_delegate glkViewController:self willPause:paused];
	}
	_paused = paused;
	if (paused) {
		[self _stopDisplayLink];
	} else {
		[self _startDisplayLink];
	}
}

- (void)_step:(CADisplayLink *)link
{
	(void)link;
	if (_paused)
		return;
	CFTimeInterval now = CACurrentMediaTime();
	_timeSinceFirstResume = _firstResumeTime > 0 ? (now - _firstResumeTime) : 0;
	_timeSinceLastResume = _lastResumeTime > 0 ? (now - _lastResumeTime) : 0;
	_timeSinceLastUpdate = _lastUpdateTime > 0 ? (now - _lastUpdateTime) : 0;
	_lastUpdateTime = now;
	if ([_delegate respondsToSelector:@selector(glkViewControllerUpdate:)]) {
		[_delegate glkViewControllerUpdate:self];
	}
	if ([self.view isKindOfClass:[GLKView class]]) {
		[(GLKView *)self.view display];
	}
	_timeSinceLastDraw = _lastDrawTime > 0 ? (now - _lastDrawTime) : 0;
	_lastDrawTime = now;
	_framesDisplayed++;
	_framesPerSecond = _preferredFramesPerSecond > 0 ? _preferredFramesPerSecond : 60;
}

- (void)glkView:(GLKView *)view drawInRect:(CGRect)rect
{
	(void)view;
	(void)rect;
}

@end
