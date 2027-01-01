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


#import <UIKit/UIKit.h>
#import <objc/runtime.h>

@interface UIPageControlProgress ()
@property (nonatomic, weak) UIPageControl *_pageControl;
- (void)_attachTo:(UIPageControl *)pageControl;
@end

@implementation UIPageControlProgress {
	float _currentProgress;
}

- (float)currentProgress { return _currentProgress; }
- (void)setCurrentProgress:(float)progress { _currentProgress = MAX(0, MIN(1, progress)); }
- (BOOL)isProgressVisible { return self._pageControl != nil && !self._pageControl.hidden; }

- (void)_attachTo:(UIPageControl *)pageControl
{
	self._pageControl = pageControl;
	id<UIPageControlProgressDelegate> delegate = self.delegate;
	if ([delegate respondsToSelector:@selector(pageControlProgressVisibilityDidChange:)])
		[delegate pageControlProgressVisibilityDidChange:self];
}

@end

static const NSTimeInterval tick = 1.0 / 30;

@implementation UIPageControlTimerProgress {
	NSTimer *_timer;
	NSMutableDictionary<NSNumber *, NSNumber *> *_durations;
}

@dynamic delegate;

- (instancetype)initWithPreferredDuration:(NSTimeInterval)preferredDuration
{
	if ((self = [super init])) {
		_preferredDuration = preferredDuration;
		_durations = [NSMutableDictionary dictionary];
	}
	return self;
}

- (instancetype)init { return [self initWithPreferredDuration:0]; }
- (void)dealloc { [_timer invalidate]; }

- (void)setDuration:(NSTimeInterval)duration forPage:(NSInteger)page { _durations[@(page)] = @(duration); }

- (NSTimeInterval)durationForPage:(NSInteger)page
{
	NSNumber *duration = _durations[@(page)];
	return duration != nil ? duration.doubleValue : _preferredDuration;
}

- (BOOL)isRunning { return _timer != nil; }

- (void)resumeTimer
{
	if (_timer != nil)
		return;
	__weak UIPageControlTimerProgress *weakSelf = self;
	_timer = [NSTimer scheduledTimerWithTimeInterval:tick repeats:YES block:^(NSTimer *timer) {
		[weakSelf _tick];
	}];
}

- (void)pauseTimer
{
	[_timer invalidate];
	_timer = nil;
}

- (void)_tick
{
	UIPageControl *control = self._pageControl;
	NSTimeInterval duration = control != nil ? [self durationForPage:control.currentPage] : 0;
	if (duration <= 0)
		return;
	float next = self.currentProgress + (float)(tick / duration);
	self.currentProgress = next;
	if ([self.delegate respondsToSelector:@selector(pageControlTimerProgressDidChange:)])
		[self.delegate pageControlTimerProgressDidChange:self];
	if (next < 1)
		return;

	NSInteger page = control.currentPage + 1;
	if (page >= control.numberOfPages) {
		if (!self.resetsToInitialPageAfterEnd) {
			[self pauseTimer];
			return;
		}
		page = 0;
	}
	if ([self.delegate respondsToSelector:@selector(pageControlTimerProgress:shouldAdvanceToPage:)]
	    && ![self.delegate pageControlTimerProgress:self shouldAdvanceToPage:page])
		return;
	control.currentPage = page;
	self.currentProgress = 0;
	[control sendActionsForControlEvents:UIControlEventValueChanged];
}

@end

static char progressKey, styleKey, directionKey, continuousKey, preferredKey, preferredCurrentKey, imagesKey, currentImagesKey;

/* The appearance values are stored; the dots are still drawn by UIPageControl's
 * own code. */
@implementation UIPageControl (UIKitAppearanceAndProgress)

#define OBJECT_PROPERTY(type, getter, setter, key) \
	- (type)getter { return objc_getAssociatedObject(self, &key); } \
	- (void)setter:(type)value { objc_setAssociatedObject(self, &key, value, OBJC_ASSOCIATION_RETAIN_NONATOMIC); }

OBJECT_PROPERTY(UIImage *, preferredIndicatorImage, setPreferredIndicatorImage, preferredKey)
OBJECT_PROPERTY(UIImage *, preferredCurrentPageIndicatorImage, setPreferredCurrentPageIndicatorImage, preferredCurrentKey)

- (UIPageControlProgress *)progress { return objc_getAssociatedObject(self, &progressKey); }

- (void)setProgress:(UIPageControlProgress *)progress
{
	objc_setAssociatedObject(self, &progressKey, progress, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[progress _attachTo:self];
}

- (UIPageControlBackgroundStyle)backgroundStyle { return [objc_getAssociatedObject(self, &styleKey) integerValue]; }
- (void)setBackgroundStyle:(UIPageControlBackgroundStyle)style
{
	objc_setAssociatedObject(self, &styleKey, @(style), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (UIPageControlDirection)direction { return [objc_getAssociatedObject(self, &directionKey) integerValue]; }
- (void)setDirection:(UIPageControlDirection)direction
{
	objc_setAssociatedObject(self, &directionKey, @(direction), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (UIPageControlInteractionState)interactionState { return UIPageControlInteractionStateNone; }

- (BOOL)allowsContinuousInteraction
{
	NSNumber *value = objc_getAssociatedObject(self, &continuousKey);
	return value == nil || value.boolValue;
}

- (void)setAllowsContinuousInteraction:(BOOL)allows
{
	objc_setAssociatedObject(self, &continuousKey, @(allows), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static NSMutableDictionary *images(UIPageControl *control, const void *key)
{
	NSMutableDictionary *map = objc_getAssociatedObject(control, key);
	if (map == nil) {
		map = [NSMutableDictionary dictionary];
		objc_setAssociatedObject(control, key, map, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return map;
}

static void setImage(NSMutableDictionary *map, UIImage *image, NSInteger page)
{
	if (image != nil)
		map[@(page)] = image;
	else
		[map removeObjectForKey:@(page)];
}

- (UIImage *)indicatorImageForPage:(NSInteger)page { return images(self, &imagesKey)[@(page)]; }
- (void)setIndicatorImage:(UIImage *)image forPage:(NSInteger)page { setImage(images(self, &imagesKey), image, page); }
- (UIImage *)currentPageIndicatorImageForPage:(NSInteger)page { return images(self, &currentImagesKey)[@(page)]; }
- (void)setCurrentPageIndicatorImage:(UIImage *)image forPage:(NSInteger)page { setImage(images(self, &currentImagesKey), image, page); }

@end
