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

#import "ICScannerPrivate.h"
#import <darling-stub-forwarding.h>

@implementation ICScannerBandData

@synthesize fullImageWidth = _fullImageWidth;
@synthesize fullImageHeight = _fullImageHeight;
@synthesize bitsPerPixel = _bitsPerPixel;
@synthesize bitsPerComponent = _bitsPerComponent;
@synthesize numComponents = _numComponents;
@synthesize pixelDataType = _pixelDataType;
@synthesize bytesPerRow = _bytesPerRow;
@synthesize dataStartRow = _dataStartRow;
@synthesize dataNumRows = _dataNumRows;
@synthesize dataBuffer = _dataBuffer;

- (instancetype)initWithImage:(const SANEImage *)image firstRow:(int)row rows:(int)rows
{
    if ((self = [super init])) {
        _fullImageWidth = image->width;
        _fullImageHeight = image->height;
        _bitsPerPixel = image->bitsPerPixel;
        _bitsPerComponent = image->bitsPerPixel == 1 ? 1 : 8;
        _numComponents = image->bitsPerPixel == 24 ? 3 : 1;
        _pixelDataType = image->bitsPerPixel == 24 ? ICScannerPixelDataTypeRGB
            : image->bitsPerPixel == 1 ? ICScannerPixelDataTypeBW : ICScannerPixelDataTypeGray;
        _bytesPerRow = image->bytesPerRow;
        _dataStartRow = row;
        _dataNumRows = rows;
        _dataBuffer = [[NSData alloc] initWithBytes:image->pixels + (size_t)row * image->bytesPerRow
            length:(size_t)rows * image->bytesPerRow];
    }
    return self;
}

- (void)dealloc
{
    [_dataBuffer release];
    [super dealloc];
}

- (BOOL)isBigEndian
{
    return NO;
}

- (NSString *)colorSyncProfilePath
{
    return nil;
}

- (NSUInteger)dataSize
{
    return [_dataBuffer length];
}

// Members of the public class that are not implemented answer through the placeholder forwarding.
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
