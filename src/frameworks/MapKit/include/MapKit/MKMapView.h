/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#include <Foundation/Foundation.h>
// macOS only: the superclass is AppKit's.
#import <AppKit/NSView.h>

FOUNDATION_EXPORT NSString * const MKMapViewDefaultAnnotationViewReuseIdentifier;
FOUNDATION_EXPORT NSString * const MKMapViewDefaultClusterAnnotationViewReuseIdentifier;

// A plain view that draws nothing. Messages it does not implement are still
// forwarded to the stub: they return 0, or garbage for floating-point and
// struct results.
@interface MKMapView : NSView

@end
