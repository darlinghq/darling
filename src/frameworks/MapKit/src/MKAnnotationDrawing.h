/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

// Drawing shared by the annotation views. Places are given from the top left corner of the view.
#import <MapKit/MKAnnotationView.h>
#if !MAPKIT_UIKIT
#import <AppKit/AppKit.h>
#endif

static inline CGContextRef DarlingMKContext(void)
{
#if MAPKIT_UIKIT
    return UIGraphicsGetCurrentContext();
#else
    return [[NSGraphicsContext currentContext] CGContext];
#endif
}

static inline CGRect DarlingMKRect(MKAnnotationView *view, CGFloat x, CGFloat top, CGFloat width, CGFloat height)
{
#if !MAPKIT_UIKIT
    if (![view isFlipped])
        top = view.bounds.size.height - top - height;
#endif
    return CGRectMake(x, top, width, height);
}

static inline CGPoint DarlingMKPoint(MKAnnotationView *view, CGFloat x, CGFloat top)
{
    return DarlingMKRect(view, x, top, 0, 0).origin;
}

static inline void DarlingMKDrawImage(MKPlatformImage *image, CGRect rect)
{
#if MAPKIT_UIKIT
    [image drawInRect:rect];
#else
    [image drawInRect:NSRectFromCGRect(rect) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1.0
        respectFlipped:YES hints:nil];
#endif
}

static inline NSDictionary *DarlingMKTextAttributes(CGFloat size, MKPlatformColor *color)
{
#if MAPKIT_UIKIT
    UIFont *font = [UIFont boldSystemFontOfSize:size];
#else
    NSFont *font = [NSFont boldSystemFontOfSize:size];
#endif
    return @{ NSFontAttributeName : font, NSForegroundColorAttributeName : color };
}
