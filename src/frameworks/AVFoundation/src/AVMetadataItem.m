/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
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

#import "AVPlaybackPrivate.h"
#import <AVFoundation/AVMetadataItem.h>
#import <AVFoundation/AVMetadataItemInternal.h>
#import <AVFoundation/AVMutableMetadataItem.h>
#import <CoreFoundation/CFDateFormatter.h>
#import <darling-stub-forwarding.h>
#include <math.h>

static NSDate *AVParseISO8601Exact(NSString *str, CFISO8601DateFormatOptions options)
{
    NSUInteger len = [str length];
    if (len == 0 || len > 1024)
        return nil;
    CFDateFormatterRef formatter = CFDateFormatterCreateISO8601Formatter(kCFAllocatorDefault, options);
    if (!formatter)
        return nil;
    CFTimeZoneRef gmt = CFTimeZoneCreateWithTimeIntervalFromGMT(kCFAllocatorDefault, 0);
    if (gmt) {
        CFDateFormatterSetProperty(formatter, kCFDateFormatterTimeZone, gmt);
        CFRelease(gmt);
    }
    CFRange range = CFRangeMake(0, (CFIndex)len);
    CFDateRef date = CFDateFormatterCreateDateFromString(kCFAllocatorDefault, formatter, (CFStringRef)str, &range);
    CFRelease(formatter);
    if (!date)
        return nil;
    if (range.location != 0 || range.length != (CFIndex)len) {
        CFRelease(date);
        return nil;
    }
    return [(NSDate *)date autorelease];
}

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

- (AVMetadataItemInternal *)_internal { return _internal; }

- (id)_copyWithClass:(Class)cls zone:(NSZone *)zone
{
    AVMetadataItem *copy = [[cls allocWithZone:zone] init];
    if (!copy)
        return nil;
    AVMetadataItemInternal *dst = [copy _internal];
    dst->identifier = [_internal->identifier copy];
    dst->keySpace = [_internal->keySpace copy];
    dst->key = [_internal->key copyWithZone:nil];
    dst->dataValue = [_internal->dataValue copy];
    dst->value = [_internal->value copyWithZone:nil];
    dst->dataType = [_internal->dataType copy];
    return copy;
}

- (id)copyWithZone:(NSZone *)zone { return [self retain]; }

- (id)mutableCopyWithZone:(NSZone *)zone
{
    return [self _copyWithClass:[AVMutableMetadataItem class] zone:zone];
}

- (NSString *)identifier { return _internal->identifier; }
- (AVMetadataKeySpace)keySpace { return _internal->keySpace; }
- (id<NSObject, NSCopying>)key { return _internal->key; }
- (NSString *)dataType { return _internal->dataType; }

- (NSData *)dataValue
{
    if (_internal->dataValue)
        return _internal->dataValue;
    if ([_internal->value isKindOfClass:[NSData class]])
        return (NSData *)_internal->value;
    return nil;
}

- (id<NSObject, NSCopying>)value
{
    return _internal->value ?: _internal->dataValue;
}

- (NSString *)stringValue
{
    id val = [self value];
    if ([val isKindOfClass:[NSString class]])
        return (NSString *)val;
    if ([val isKindOfClass:[NSNumber class]])
        return [(NSNumber *)val stringValue];
    return nil;
}

- (NSNumber *)numberValue
{
    id val = [self value];
    if ([val isKindOfClass:[NSNumber class]])
        return (NSNumber *)val;
    if ([val isKindOfClass:[NSString class]]) {
        NSScanner *scanner = [NSScanner scannerWithString:(NSString *)val];
        [scanner setCharactersToBeSkipped:nil];
        double parsed = 0;
        if ([scanner scanDouble:&parsed] && [scanner isAtEnd] && isfinite(parsed))
            return @(parsed);
    }
    return nil;
}

- (NSDate *)dateValue
{
    id val = [self value];
    if ([val isKindOfClass:[NSDate class]])
        return (NSDate *)val;
    if ([val isKindOfClass:[NSString class]]) {
        NSString *str = (NSString *)val;
        NSDate *date = AVParseISO8601Exact(str, kCFISO8601DateFormatWithInternetDateTime);
        if (date)
            return date;
        date = AVParseISO8601Exact(str, kCFISO8601DateFormatWithInternetDateTime | kCFISO8601DateFormatWithFractionalSeconds);
        if (date)
            return date;
        return AVParseISO8601Exact(str, kCFISO8601DateFormatWithFullDate);
    }
    return nil;
}

- (AVKeyValueStatus)statusOfValueForKey:(NSString *)key error:(NSError **)outError
{
    return AVPlaybackStatusOfKey(self, key, outError);
}

- (void)loadValuesAsynchronouslyForKeys:(NSArray<NSString *> *)keys completionHandler:(void (^)(void))handler
{
    AVPlaybackLoadKeys(keys, handler);
}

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
