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

#import <MapKit/MKMapItem.h>
#import <darling-stub-forwarding.h>

// Imported by Mac apps. The values were read by calling dlsym on each constant of
// macOS.
// Test: tests/src/mapkit_constants.m
NSString *const MKLaunchOptionsCameraKey = @"MKLaunchOptionsCameraKey";
NSString *const MKLaunchOptionsDirectionsModeKey = @"MKLaunchOptionsDirectionsMode";
NSString *const MKLaunchOptionsMapCenterKey = @"MKLaunchOptionsMapCenter";
NSString *const MKLaunchOptionsMapSpanKey = @"MKLaunchOptionsMapSpan";
NSString *const MKMapItemTypeIdentifier = @"com.apple.mapkit.map-item";
NSString *const MKLaunchOptionsDirectionsModeDefault = @"MKLaunchOptionsDirectionsModeDefault";
NSString *const MKLaunchOptionsDirectionsModeDriving = @"MKLaunchOptionsDirectionsModeDriving";
NSString *const MKLaunchOptionsDirectionsModeWalking = @"MKLaunchOptionsDirectionsModeWalking";
NSString *const MKLaunchOptionsDirectionsModeTransit = @"MKLaunchOptionsDirectionsModeTransit";

@implementation MKMapItem

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
