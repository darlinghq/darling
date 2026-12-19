/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <AVFoundation/AVMetadataItem.h>
#import <AVFoundation/AVMetadataItemInternal.h>
#import <darling-stub-forwarding.h>

@implementation AVMetadataItem

- (instancetype)init
{
    if ((self = [super init]))
        _internal = [[AVMetadataItemInternal alloc] init];
    return self;
}

// Bytes outside printable ASCII, '%' and '/' are percent-encoded, like the public identifier
// @"udta/%A9nam". The key's exact type on macOS is unverified; an NSString is used.
- (instancetype)_initWithUserDataType:(uint32_t)type payload:(NSData *)payload
{
    if ((self = [self init])) {
        NSMutableString *code = [NSMutableString string];
        for (int shift = 24; shift >= 0; shift -= 8) {
            unsigned c = (type >> shift) & 0xff;
            if (c < 0x20 || c > 0x7e || c == '%' || c == '/')
                [code appendFormat:@"%%%02X", c];
            else
                [code appendFormat:@"%c", (char)c];
        }
        _internal->key = [code copy];
        _internal->keySpace = [AVMetadataKeySpaceISOUserData copy];
        _internal->identifier = [[NSString alloc] initWithFormat:@"%@/%@", _internal->keySpace, code];
        _internal->dataValue = [payload copy];
    }
    return self;
}

- (void)dealloc
{
    [_internal release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone { return [self retain]; }
- (NSString *)identifier { return _internal->identifier; }
- (AVMetadataKeySpace)keySpace { return _internal->keySpace; }
- (id)key { return _internal->key; }
- (NSData *)dataValue { return _internal->dataValue; }
- (id)value { return _internal->dataValue; }
- (NSString *)dataType { return nil; }

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
