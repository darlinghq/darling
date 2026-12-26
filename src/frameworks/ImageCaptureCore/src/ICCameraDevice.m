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

#import <ImageCaptureCore/ICCameraDevice.h>
#import <darling-stub-forwarding.h>

// The documentation gives no string values; macOS 26.7.3 reports the symbol name for each of these (black-box
// observation). Test: tests/src/imagecapturecore_constants.m
ICDeviceCapability const ICCameraDeviceCanDeleteOneFile = @"ICCameraDeviceCanDeleteOneFile";
ICDeviceCapability const ICCameraDeviceCanDeleteAllFiles = @"ICCameraDeviceCanDeleteAllFiles";
ICDeviceCapability const ICCameraDeviceCanTakePicture = @"ICCameraDeviceCanTakePicture";
ICDeviceCapability const ICCameraDeviceCanSyncClock = @"ICCameraDeviceCanSyncClock";
ICDownloadOption const ICSavedAncillaryFiles = @"ICSavedAncillaryFiles";
ICDownloadOption const ICDeleteAfterSuccessfulDownload = @"ICDeleteAfterSuccessfulDownload";

@implementation ICCameraDevice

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
