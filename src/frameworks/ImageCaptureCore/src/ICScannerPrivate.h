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

#import <ImageCaptureCore/ImageCaptureCore.h>
#import "ICScannerBackend.h"

__attribute__((visibility("hidden")))
NSError *ICError(ICReturnCode code, NSString *description);

@interface ICDevice (Private)
- (void)setType:(ICDeviceType)type name:(NSString *)name UUID:(NSString *)uuid
    transport:(ICDeviceTransport)transport location:(NSString *)location;
@end

@interface ICScannerDevice (Private)
- (instancetype)initWithSANEName:(NSString *)name;
// The device is gone: ends the session, if there is one.
- (void)wasRemoved;
@end

@interface ICScannerFunctionalUnit (Private)
+ (instancetype)unitWithDescription:(ICScannerUnitDescription *)description;
- (void)getSettings:(ICScanSettings *)settings overview:(BOOL)overview;
- (void)setScanning:(BOOL)scanning overview:(BOOL)overview;
- (void)setProgress:(CGFloat)percent;
- (void)setOverviewImage:(CGImageRef)image;
@end

@interface ICScannerFeatureRange (Private)
- (instancetype)initWithName:(NSString *)name title:(NSString *)title range:(ICScannerRange *)range;
@end

@interface ICScannerBandData (Private)
- (instancetype)initWithImage:(const SANEImage *)image firstRow:(int)row rows:(int)rows;
@end
