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

@implementation UIDragPreviewParameters
@end

@implementation UIDragPreviewTarget
@end

/* The view shown for a dragged link: its title, or the URL itself. */
static UIView *linkPreviewView(NSURL *url, NSString *title)
{
	UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
	label.text = title.length ? title : url.absoluteString;
	[label sizeToFit];
	return label;
}

@implementation UIDragPreview {
	UIView *_view;
	UIDragPreviewParameters *_parameters;
}

- (instancetype)initWithView:(UIView *)view parameters:(UIDragPreviewParameters *)parameters
{
	if ((self = [super init])) {
		_view = view;
		_parameters = parameters;
	}
	return self;
}

- (instancetype)initWithView:(UIView *)view
{
	return [self initWithView:view parameters:[[UIDragPreviewParameters alloc] init]];
}

+ (instancetype)previewForURL:(NSURL *)url
{
	return [self previewForURL:url title:nil];
}

+ (instancetype)previewForURL:(NSURL *)url title:(NSString *)title
{
	return [[self alloc] initWithView:linkPreviewView(url, title)];
}

- (UIView *)view { return _view; }
- (UIDragPreviewParameters *)parameters { return _parameters; }
- (id)copyWithZone:(NSZone *)zone { return self; }

@end

@implementation UITargetedDragPreview

- (UITargetedDragPreview *)retargetedPreviewWithTarget:(UIDragPreviewTarget *)newTarget
{
	return [[[self class] alloc] initWithView:self.view parameters:self.parameters target:newTarget];
}

+ (instancetype)previewForURL:(NSURL *)url target:(UIDragPreviewTarget *)target
{
	return [self previewForURL:url title:nil target:target];
}

+ (instancetype)previewForURL:(NSURL *)url title:(NSString *)title target:(UIDragPreviewTarget *)target
{
	return [[self alloc] initWithView:linkPreviewView(url, title)
	                       parameters:[[UIDragPreviewParameters alloc] init]
	                           target:target];
}

@end
