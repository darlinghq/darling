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

#import <AppKit/AppKit.h>

// Private classes that macOS programs link to. Their methods are not known, so none are implemented.
// QUIRK: the timeline control is an NSView (not an NSControl) and the other two derive from NSObject.
// Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/avkit_timeline_classes.m
@interface AVMediaTimelineControl : NSView
@end

@implementation AVMediaTimelineControl
@end

@interface AVTimeRangeMark : NSObject
@end

@implementation AVTimeRangeMark
@end

@interface AVTimeRangeMarkUIProxy : NSObject
@end

@implementation AVTimeRangeMarkUIProxy
@end
