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

#import <Foundation/Foundation.h>

// The preview layer is held weakly, as documented. The i386 slice has no ARC, so through the runtime.
extern id objc_storeWeak(id *location, id object);
extern id objc_loadWeak(id *location);

// Darling has no camera with an orientation, so the horizon is always level.
@interface AVCaptureDeviceRotationCoordinator : NSObject {
    id _device;
    id _previewLayer;
}
@end

@implementation AVCaptureDeviceRotationCoordinator

- (instancetype)initWithDevice:(id)device previewLayer:(id)previewLayer
{
    if ((self = [super init]) != nil) {
        _device = [device retain];
        objc_storeWeak(&_previewLayer, previewLayer);
    }
    return self;
}

- (void)dealloc
{
    objc_storeWeak(&_previewLayer, nil);
    [_device release];
    [super dealloc];
}

- (id)device
{
    return _device;
}

- (id)previewLayer
{
    return objc_loadWeak(&_previewLayer);
}

- (double)videoRotationAngleForHorizonLevelPreview
{
    return 0;
}

- (double)videoRotationAngleForHorizonLevelCapture
{
    return 0;
}

@end
