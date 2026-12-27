/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#import <ImageKit/IKImageView2.h>
#import <darling-stub-forwarding.h>
#import "IKDarlingImageCanvas.h"
#include <math.h>

@implementation IKImageView2

- (void)ik_setUp
{
    _scrollView = [[IKImageView2ScrollView alloc] initWithFrame: [self bounds]];
    [_scrollView setDrawsBackground: NO];
    // GUESS: no scrollers until asked for; those that show hide when there is nothing to scroll.
    [_scrollView setAutohidesScrollers: YES];
    _canvas = [[IKDarlingImageCanvas alloc] initWithScrollView: _scrollView];
    [_scrollView setDocumentView: _canvas];
    // Below any subviews an archive brought, so that they stay in front of the image.
    [self addSubview: _scrollView positioned: NSWindowBelow relativeTo: nil];
    [_canvas relayout];
}

#include "IKImageViewMethods.inc"

@end
