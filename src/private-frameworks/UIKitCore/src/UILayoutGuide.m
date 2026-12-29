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
#import "UIKitLayoutPrivate.h"
#import "UIKitNibCoding.h"

@implementation UILayoutGuide {
	__weak UIView *_owningView;
	NSString *_identifier;
	CGRect _layoutFrame;
}

- (instancetype)init
{
	if ((self = [super init]))
		_identifier = @"";
	return self;
}

/* The guide's identifier is kept; its owning view adds it again itself. */
- (instancetype)initWithCoder:(NSCoder *)coder
{
	/* Archives hold a view's safe area guide like any other guide; it decodes
	 * as the guide the view itself provides. */
	UILayoutGuide *system = UINibSystemLayoutGuideReplacement(coder);
	if (system != nil)
		return system;
	if ((self = [self init])) {
		NSString *identifier = [coder decodeObjectForKey:@"UILayoutGuideIdentifier"];
		if (identifier != nil)
			_identifier = [identifier copy];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_identifier forKey:@"UILayoutGuideIdentifier"];
}

- (UIView *)owningView { return _owningView; }
- (void)setOwningView:(UIView *)view { _owningView = view; }
- (NSString *)identifier { return _identifier; }
- (void)setIdentifier:(NSString *)identifier { _identifier = [identifier copy]; }

- (CGRect)layoutFrame
{
	UIView *view = _owningView;
	if (view != nil)
		_UIViewApplyConstraintLayout(view);
	return _layoutFrame;
}

- (void)_layoutSetFrame:(CGRect)frame
{
	_layoutFrame = frame;
}

- (NSString *)description
{
	return [NSString stringWithFormat:@"<%@ %p '%@' layoutFrame=%@ owningView=%@>", [self class], self,
	        _identifier, NSStringFromCGRect(_layoutFrame), [_owningView class]];
}

- (NSLayoutXAxisAnchor *)_xAnchor:(NSLayoutAttribute)attribute
{
	return [[NSLayoutXAxisAnchor alloc] initWithItem:self attribute:attribute];
}

- (NSLayoutYAxisAnchor *)_yAnchor:(NSLayoutAttribute)attribute
{
	return [[NSLayoutYAxisAnchor alloc] initWithItem:self attribute:attribute];
}

- (NSLayoutDimension *)_dimension:(NSLayoutAttribute)attribute
{
	return [[NSLayoutDimension alloc] initWithItem:self attribute:attribute];
}

- (NSLayoutXAxisAnchor *)leadingAnchor { return [self _xAnchor:NSLayoutAttributeLeading]; }
- (NSLayoutXAxisAnchor *)trailingAnchor { return [self _xAnchor:NSLayoutAttributeTrailing]; }
- (NSLayoutXAxisAnchor *)leftAnchor { return [self _xAnchor:NSLayoutAttributeLeft]; }
- (NSLayoutXAxisAnchor *)rightAnchor { return [self _xAnchor:NSLayoutAttributeRight]; }
- (NSLayoutXAxisAnchor *)centerXAnchor { return [self _xAnchor:NSLayoutAttributeCenterX]; }
- (NSLayoutYAxisAnchor *)topAnchor { return [self _yAnchor:NSLayoutAttributeTop]; }
- (NSLayoutYAxisAnchor *)bottomAnchor { return [self _yAnchor:NSLayoutAttributeBottom]; }
- (NSLayoutYAxisAnchor *)centerYAnchor { return [self _yAnchor:NSLayoutAttributeCenterY]; }
- (NSLayoutDimension *)widthAnchor { return [self _dimension:NSLayoutAttributeWidth]; }
- (NSLayoutDimension *)heightAnchor { return [self _dimension:NSLayoutAttributeHeight]; }

@end
