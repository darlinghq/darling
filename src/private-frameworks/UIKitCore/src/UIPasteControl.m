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

@implementation UIPasteControlConfiguration

- (id)copyWithZone:(NSZone *)zone
{
	UIPasteControlConfiguration *copy = [[[self class] allocWithZone:zone] init];
	copy.displayMode = _displayMode;
	copy.cornerStyle = _cornerStyle;
	copy.cornerRadius = _cornerRadius;
	copy.imagePlacement = _imagePlacement;
	copy.baseForegroundColor = _baseForegroundColor;
	copy.baseBackgroundColor = _baseBackgroundColor;
	return copy;
}

@end

/* A button labelled "Paste" that sends the general pasteboard's item providers
 * to its target. */
@implementation UIPasteControl {
	UIPasteControlConfiguration *_configuration;
	UILabel *_label;
}

- (instancetype)initWithConfiguration:(UIPasteControlConfiguration *)configuration
{
	if ((self = [super initWithFrame:CGRectZero])) {
		_configuration = [configuration copy];
		_label = [[UILabel alloc] initWithFrame:CGRectZero];
		_label.text = @"Paste";
		_label.textColor = _configuration.baseForegroundColor ?: _label.textColor;
		self.backgroundColor = _configuration.baseBackgroundColor;
		[self addSubview:_label];
		[self sizeToFit];
		[self addTarget:self action:@selector(_paste) forControlEvents:UIControlEventTouchUpInside];
	}
	return self;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [self initWithConfiguration:[[UIPasteControlConfiguration alloc] init]]))
		self.frame = frame;
	return self;
}

- (UIPasteControlConfiguration *)configuration { return [_configuration copy]; }

- (CGSize)sizeThatFits:(CGSize)size
{
	CGSize text = [_label sizeThatFits:size];
	return CGSizeMake(text.width + 16, text.height + 8);
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGSize text = [_label sizeThatFits:self.bounds.size];
	_label.frame = CGRectMake((self.bounds.size.width - text.width) / 2, (self.bounds.size.height - text.height) / 2,
	                          text.width, text.height);
}

- (void)_paste
{
	id target = self.target;
	if ([target respondsToSelector:@selector(pasteItemProviders:)]
	    && [[UIPasteboard generalPasteboard] respondsToSelector:@selector(itemProviders)])
		[target performSelector:@selector(pasteItemProviders:)
		             withObject:[[UIPasteboard generalPasteboard] valueForKey:@"itemProviders"]];
}

@end
