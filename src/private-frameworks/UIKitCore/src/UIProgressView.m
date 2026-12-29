/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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
/* A bar filled in proportion to progress, which an observed NSProgress can
 * supply. */
#import "UIKitPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import "UIKitNibCoding.h"

static void *progressContext = &progressContext;

@implementation UIProgressView {
	UIProgressViewStyle _style;
	float _progress;
	NSProgress *_observed;
	UIColor *_progressColor, *_trackColor;
	UIImage *_progressImage, *_trackImage;
}

- (void)_progressInit
{
	[self setOpaque:NO];
	[self setContentMode:UIViewContentModeRedraw];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if (frame.size.height == 0)
		frame.size.height = 4;
	if ((self = [super initWithFrame:frame]))
		[self _progressInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _progressInit];
	if (self != nil)
		UINibDecodeProgressView(self, coder);
	return self;
}

- (instancetype)initWithProgressViewStyle:(UIProgressViewStyle)style
{
	if ((self = [self initWithFrame:CGRectZero])) {
		_style = style;
		[self sizeToFit];
	}
	return self;
}

- (void)dealloc
{
	[_observed removeObserver:self forKeyPath:@"fractionCompleted" context:progressContext];
}

- (UIProgressViewStyle)progressViewStyle { return _style; }
- (void)setProgressViewStyle:(UIProgressViewStyle)style { _style = style; [self invalidateIntrinsicContentSize]; [self setNeedsDisplay]; }
- (float)progress { return _progress; }
- (void)setProgress:(float)progress { [self setProgress:progress animated:NO]; }
- (void)setProgress:(float)progress animated:(BOOL)animated
{
	_progress = fminf(fmaxf(progress, 0), 1);
	[self setNeedsDisplay];
}

- (NSProgress *)observedProgress { return _observed; }
- (void)setObservedProgress:(NSProgress *)progress
{
	[_observed removeObserver:self forKeyPath:@"fractionCompleted" context:progressContext];
	_observed = progress;
	[_observed addObserver:self forKeyPath:@"fractionCompleted" options:NSKeyValueObservingOptionInitial context:progressContext];
}

- (void)observeValueForKeyPath:(NSString *)keyPath ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
	if (context != progressContext) {
		[super observeValueForKeyPath:keyPath ofObject:object change:change context:context];
		return;
	}
	float fraction = [(NSProgress *)object fractionCompleted];
	if ([NSThread isMainThread])
		[self setProgress:fraction animated:NO];
	else
		dispatch_async(dispatch_get_main_queue(), ^{ [self setProgress:fraction animated:NO]; });
}

- (UIColor *)progressTintColor { return _progressColor; }
- (void)setProgressTintColor:(UIColor *)color { _progressColor = color; [self setNeedsDisplay]; }
- (UIColor *)trackTintColor { return _trackColor; }
- (void)setTrackTintColor:(UIColor *)color { _trackColor = color; [self setNeedsDisplay]; }
- (UIImage *)progressImage { return _progressImage; }
- (void)setProgressImage:(UIImage *)image { _progressImage = image; [self setNeedsDisplay]; }
- (UIImage *)trackImage { return _trackImage; }
- (void)setTrackImage:(UIImage *)image { _trackImage = image; [self setNeedsDisplay]; }

- (CGSize)intrinsicContentSize { return CGSizeMake(UIViewNoIntrinsicMetric, _style == UIProgressViewStyleBar ? 2 : 4); }
- (CGSize)sizeThatFits:(CGSize)size { return CGSizeMake([self bounds].size.width, [self intrinsicContentSize].height); }

- (void)tintColorDidChange { [super tintColorDidChange]; [self setNeedsDisplay]; }

- (void)drawRect:(CGRect)rect
{
	CGRect bounds = [self bounds];
	CGFloat radius = _style == UIProgressViewStyleBar ? 0 : bounds.size.height / 2;
	UIBezierPath *track = [UIBezierPath bezierPathWithRoundedRect:bounds cornerRadius:radius];
	if (_trackImage != nil) {
		[_trackImage drawInRect:bounds];
	} else {
		[(_trackColor ?: (_style == UIProgressViewStyleBar ? [UIColor clearColor] : [UIColor systemFillColor])) setFill];
		[track fill];
	}
	CGRect filled = bounds;
	filled.size.width *= _progress;
	if (filled.size.width <= 0)
		return;
	if (_progressImage != nil) {
		[_progressImage drawInRect:filled];
		return;
	}
	[(_progressColor ?: [self tintColor]) setFill];
	[[UIBezierPath bezierPathWithRoundedRect:filled cornerRadius:radius] fill];
}

@end
