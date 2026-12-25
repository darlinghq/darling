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
/* The large content viewer's item properties and interaction.  A Mac has no
 * touch-and-hold HUD, so the interaction shows nothing. */
#import "UIAccessibilityPrivate.h"

@implementation UIView (UILargeContentViewer)

#define LARGE_BOOL(getter, setter) \
	- (BOOL)getter { return [[self _uiAXStoredValueForKey:@#getter] boolValue]; } \
	- (void)setter:(BOOL)value { [self _uiAXStoreValue:@(value) forKey:@#getter]; }

LARGE_BOOL(showsLargeContentViewer, setShowsLargeContentViewer)
LARGE_BOOL(scalesLargeContentImage, setScalesLargeContentImage)

- (NSString *)largeContentTitle { return [self _uiAXStoredValueForKey:@"largeTitle"]; }
- (void)setLargeContentTitle:(NSString *)title { [self _uiAXStoreValue:[title copy] forKey:@"largeTitle"]; }
- (UIImage *)largeContentImage { return [self _uiAXStoredValueForKey:@"largeImage"]; }
- (void)setLargeContentImage:(UIImage *)image { [self _uiAXStoreValue:image forKey:@"largeImage"]; }

- (UIEdgeInsets)largeContentImageInsets
{
	UIEdgeInsets insets = UIEdgeInsetsZero;
	[[self _uiAXStoredValueForKey:@"largeInsets"] getBytes:&insets length:sizeof(insets)];
	return insets;
}

- (void)setLargeContentImageInsets:(UIEdgeInsets)insets
{
	[self _uiAXStoreValue:[NSData dataWithBytes:&insets length:sizeof(insets)] forKey:@"largeInsets"];
}

@end

@implementation UILargeContentViewerInteraction {
	__weak id<UILargeContentViewerInteractionDelegate> _delegate;
	__weak UIView *_view;
	id _gestureRecognizer;
}

- (instancetype)init
{
	return [self initWithDelegate:nil];
}

- (instancetype)initWithDelegate:(id<UILargeContentViewerInteractionDelegate>)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}

/* The viewer is for the accessibility text sizes. */
+ (BOOL)isEnabled
{
	return UIContentSizeCategoryIsAccessibilityCategory([[UITraitCollection currentTraitCollection] preferredContentSizeCategory]);
}

- (id<UILargeContentViewerInteractionDelegate>)delegate { return _delegate; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }

- (UIGestureRecognizer *)gestureRecognizerForExclusionRelationship
{
	if (_gestureRecognizer == nil)
		_gestureRecognizer = [[NSClassFromString(@"UILongPressGestureRecognizer") alloc] init];
	return _gestureRecognizer;
}

@end
