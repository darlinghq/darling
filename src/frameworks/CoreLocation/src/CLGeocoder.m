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

#import <CoreLocation/CLGeocoder.h>
#import <CoreLocation/CLError.h>
#import <CoreLocation/CLErrorDomain.h>
#import <CoreLocation/CLGeocoderInternal.h>
#import <darling-stub-forwarding.h>
#import <dispatch/dispatch.h>

@interface CLGeocoder ()
- (void)_failRequestWithCompletionHandler:(CLGeocodeCompletionHandler)completionHandler;
@end

@implementation CLGeocoder

- (instancetype)init
{
    self = [super init];
    if (self)
        _internal = [[CLGeocoderInternal alloc] init];
    return self;
}

- (void)dealloc
{
    [_internal release];
    [super dealloc];
}

// Darling sends no address and no position to a network service, so every
// request fails: asynchronously, on the main thread.
// GUESS: each handler runs once.
- (void)_failRequestWithCompletionHandler:(CLGeocodeCompletionHandler)completionHandler
{
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSLog(@"CLGeocoder: geocoding is not available in Darling");
    });

    // Every request gets its own answer. macOS 26.7.3 did not run the handler
    // of a second request made while one was pending; Darling does on purpose,
    // so that no caller waits for ever.
    NSUInteger cancelCount;
    @synchronized (_internal) {
        cancelCount = _internal->_cancelCount;
    }

    // The queued block keeps self and a copy of the handler until it has run.
    dispatch_async(dispatch_get_main_queue(), ^{
        // GUESS: kCLErrorNetwork stands for "there is no geocoding service".
        CLError code = kCLErrorNetwork;
        @synchronized (_internal) {
            // The code macOS 26.7.3 gave a cancelled request.
            if (cancelCount != _internal->_cancelCount)
                code = kCLErrorGeocodeCanceled;
        }
        // GUESS: the error carries no userInfo.
        // GUESS: a nil handler is ignored, although the header declares it nonnull.
        if (completionHandler)
            completionHandler(nil, [NSError errorWithDomain:kCLErrorDomain code:code userInfo:nil]);
    });
}

// QUIRK: NO also while a request is pending, although the documentation
// describes the property as telling whether one is in process. Evidence: a
// public-API program on macOS 26.7.3 read NO right after a request, one run
// loop turn later, after -cancelGeocode and inside the handler.
// Test: corelocation_geocoder.m.
- (BOOL)isGeocoding
{
    return NO;
}

- (void)cancelGeocode
{
    // GUESS: one cancel ends every pending request, and no handler runs from
    // inside this method; each runs later.
    @synchronized (_internal) {
        _internal->_cancelCount++;
    }
}

- (void)reverseGeocodeLocation:(CLLocation *)location completionHandler:(CLGeocodeCompletionHandler)completionHandler
{
    [self _failRequestWithCompletionHandler:completionHandler];
}

- (void)reverseGeocodeLocation:(CLLocation *)location preferredLocale:(NSLocale *)locale completionHandler:(CLGeocodeCompletionHandler)completionHandler
{
    [self _failRequestWithCompletionHandler:completionHandler];
}

- (void)geocodeAddressDictionary:(NSDictionary *)addressDictionary completionHandler:(CLGeocodeCompletionHandler)completionHandler
{
    [self _failRequestWithCompletionHandler:completionHandler];
}

- (void)geocodeAddressString:(NSString *)addressString completionHandler:(CLGeocodeCompletionHandler)completionHandler
{
    [self _failRequestWithCompletionHandler:completionHandler];
}

- (void)geocodeAddressString:(NSString *)addressString inRegion:(CLRegion *)region completionHandler:(CLGeocodeCompletionHandler)completionHandler
{
    [self _failRequestWithCompletionHandler:completionHandler];
}

- (void)geocodeAddressString:(NSString *)addressString inRegion:(CLRegion *)region preferredLocale:(NSLocale *)locale completionHandler:(CLGeocodeCompletionHandler)completionHandler
{
    [self _failRequestWithCompletionHandler:completionHandler];
}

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

@implementation CLGeocoder (ContactsAdditions)

- (void)geocodePostalAddress:(CNPostalAddress *)postalAddress completionHandler:(CLGeocodeCompletionHandler)completionHandler
{
    [self _failRequestWithCompletionHandler:completionHandler];
}

- (void)geocodePostalAddress:(CNPostalAddress *)postalAddress preferredLocale:(NSLocale *)locale completionHandler:(CLGeocodeCompletionHandler)completionHandler
{
    [self _failRequestWithCompletionHandler:completionHandler];
}

@end
