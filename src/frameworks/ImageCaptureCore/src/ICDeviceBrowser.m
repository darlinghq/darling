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
#import <CommonCrypto/CommonDigest.h>

// SANE has no notification of devices coming and going, so the list is read again this often.
#define POLL_SECONDS 15

static BOOL hasPrefix(NSString *name, NSString *prefix)
{
    return [name hasPrefix:prefix];
}

static ICDeviceLocationType locationOf(NSString *name)
{
    if (hasPrefix(name, @"airscan:") || hasPrefix(name, @"escl:")) {
        return ICDeviceLocationTypeBonjour;
    }
    return hasPrefix(name, @"net:") ? ICDeviceLocationTypeShared : ICDeviceLocationTypeLocal;
}

// The same for a device every time it is found.
static NSString *uuidOf(NSString *name)
{
    unsigned char digest[CC_MD5_DIGEST_LENGTH];
    const char *bytes = [name UTF8String];
    CC_MD5(bytes, (CC_LONG)strlen(bytes), digest);
    CFUUIDRef uuid = CFUUIDCreateWithBytes(NULL, digest[0], digest[1], digest[2], digest[3], digest[4], digest[5],
        digest[6], digest[7], digest[8], digest[9], digest[10], digest[11], digest[12], digest[13], digest[14],
        digest[15]);
    NSString *string = [(NSString *)CFUUIDCreateString(NULL, uuid) autorelease];
    CFRelease(uuid);
    return string;
}

@implementation ICDeviceBrowser

@synthesize delegate = _delegate;
@synthesize browsedDeviceTypeMask = _browsedDeviceTypeMask;
@synthesize browsing = _browsing;

- (instancetype)init
{
    if ((self = [super init])) {
        _devices = [[NSMutableArray alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [_devices release];
    [super dealloc];
}

- (BOOL)isSuspended
{
    return NO;
}

- (NSArray *)devices
{
    return [[_devices copy] autorelease];
}

- (void)didEnumerate
{
    if ([_delegate respondsToSelector:@selector(deviceBrowserDidEnumerateLocalDevices:)]) {
        [_delegate deviceBrowserDidEnumerateLocalDevices:self];
    }
}

- (BOOL)browses:(ICDeviceLocationType)location
{
    NSUInteger wanted = _browsedDeviceTypeMask & (ICDeviceLocationTypeMaskLocal | ICDeviceLocationTypeMaskRemote);
    return !wanted || (wanted & location);
}

- (void)found:(NSArray *)found generation:(NSUInteger)generation first:(BOOL)first
{
    if (generation != _generation) {
        return;
    }
    NSMutableDictionary *known = [NSMutableDictionary dictionary];
    for (ICScannerDevice *device in _devices) {
        [known setObject:device forKey:[device UUIDString]];
    }
    NSMutableArray *added = [NSMutableArray array];
    for (NSDictionary *entry in found) {
        NSString *name = entry[@"name"];
        NSString *uuid = uuidOf(name);
        ICDeviceLocationType location = locationOf(name);
        if ([known objectForKey:uuid]) {
            [known removeObjectForKey:uuid];
            continue;
        }
        if (![self browses:location]) {
            continue;
        }
        ICScannerDevice *device = [[[ICScannerDevice alloc] initWithSANEName:name] autorelease];
        NSString *title = [[NSString stringWithFormat:@"%@ %@", entry[@"vendor"], entry[@"model"]]
            stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
        ICDeviceTransport transport = location != ICDeviceLocationTypeLocal ? ICTransportTypeTCPIP
            : [name rangeOfString:@"usb"].location != NSNotFound ? ICTransportTypeUSB : nil;
        [device setType:(ICDeviceType)(ICDeviceTypeScanner | location) name:[title length] ? title : name
            UUID:uuid transport:transport location:name];
        [added addObject:device];
    }

    NSUInteger gone = [known count];
    for (ICScannerDevice *device in [known allValues]) {
        [[device retain] autorelease];
        [_devices removeObject:device];
        [device wasRemoved];
        [_delegate deviceBrowser:self didRemoveDevice:device moreGoing:--gone > 0];
        if (generation != _generation) {
            return;
        }
    }
    for (NSUInteger i = 0; i < [added count]; i++) {
        ICScannerDevice *device = added[i];
        [_devices addObject:device];
        [_delegate deviceBrowser:self didAddDevice:device moreComing:i + 1 < [added count]];
        if (generation != _generation) {
            return;
        }
    }
    if (first) {
        [self didEnumerate];
    }
}

// Runs on the backend's queue.
- (void)enumerate:(NSUInteger)generation first:(BOOL)first
{
    if (!_acquired) {
        return;
    }
    // Looking for devices while one is in use can disturb it, so only the first look is made then.
    if (first || !ICScannerBackendHasOpenDevice()) {
        NSArray *found = ICScannerBackendDevices();
        dispatch_async(dispatch_get_main_queue(), ^{
            [self found:found generation:generation first:first];
        });
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, POLL_SECONDS * NSEC_PER_SEC), ICScannerBackendQueue(), ^{
        // A browser that was stopped or started again has its own chain.
        dispatch_async(dispatch_get_main_queue(), ^{
            if (generation == _generation) {
                dispatch_async(ICScannerBackendQueue(), ^{
                    [self enumerate:generation first:NO];
                });
            }
        });
    });
}

- (void)start
{
    if (_browsing) {
        return;
    }
    _browsing = YES;
    NSUInteger generation = ++_generation;
    if (!(_browsedDeviceTypeMask & ICDeviceTypeMaskScanner)) {
        dispatch_async(dispatch_get_main_queue(), ^{
            if (generation == _generation) {
                [self didEnumerate];
            }
        });
        return;
    }
    dispatch_async(ICScannerBackendQueue(), ^{
        if (!_acquired) {
            _acquired = ICScannerBackendAcquire();
        }
        if (_acquired) {
            [self enumerate:generation first:YES];
        } else {
            // No libsane: there are no scanners.
            dispatch_async(dispatch_get_main_queue(), ^{
                if (generation == _generation) {
                    [self didEnumerate];
                }
            });
        }
    });
}

- (void)stop
{
    if (!_browsing) {
        return;
    }
    _browsing = NO;
    _generation++;
    [_devices removeAllObjects];
    dispatch_async(ICScannerBackendQueue(), ^{
        if (_acquired) {
            _acquired = NO;
            ICScannerBackendRelease();
        }
    });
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
