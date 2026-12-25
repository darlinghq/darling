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

#import <AuthKit/AuthKit.h>
#import <darling-stub-forwarding.h>
#import "DarlingAnisetteClient.h"
#import <time.h>

static NSString *const kIdentifierKey = @"identifier";

// QUIRK: every request gets the time in UTC, the identifier of the current locale and the abbreviation of the local time
// zone, whatever its URL is. Without machine data, these are the only fields.
// Not documented. Evidence: black-box observation on macOS 27.3 (tier 2).
// Test: tests/authkit-appleidsession.m
static NSMutableDictionary *BasicHeaders(void)
{
    NSMutableDictionary *headers = [NSMutableDictionary dictionary];
    NSString *locale = [[NSLocale currentLocale] localeIdentifier];
    NSString *timeZone = [[NSTimeZone localTimeZone] abbreviation];
    time_t now = time(NULL);
    struct tm utc;
    char date[32];

    if (gmtime_r(&now, &utc) && strftime(date, sizeof date, "%Y-%m-%dT%H:%M:%SZ", &utc) != 0) {
        [headers setObject:[NSString stringWithUTF8String:date] forKey:@"X-Apple-I-Client-Time"];
    }
    if (locale) {
        [headers setObject:locale forKey:@"X-Apple-I-Locale"];
    }
    if (timeZone) {
        [headers setObject:timeZone forKey:@"X-Apple-I-TimeZone"];
    }
    return headers;
}

static NSDictionary *HeadersWithMachineData(NSDictionary *machineHeaders)
{
    NSMutableDictionary *headers = BasicHeaders();

    if (machineHeaders) {
        [headers addEntriesFromDictionary:machineHeaders];
    }
    return headers;
}

// Returns nil if no machine data is configured or if a request to the URL must not carry it.
static DarlingAnisetteClient *ClientForURL(NSURL *url)
{
    return [DarlingAnisetteClient allowsMachineDataForURL:url] ? [DarlingAnisetteClient sharedClient] : nil;
}

@implementation AKAppleIDSession

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (id)initWithIdentifier:(NSString *)identifier
{
    self = [super init];
    if (self) {
        _identifier = [identifier copy];
    }
    return self;
}

- (void)dealloc
{
    [_identifier release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] initWithIdentifier:_identifier];
}

// The key is Darling's own; archives are not known to be exchanged with those of macOS.
- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_identifier forKey:kIdentifierKey];
}

- (id)initWithCoder:(NSCoder *)coder
{
    return [self initWithIdentifier:[coder decodeObjectOfClass:[NSString class] forKey:kIdentifierKey]];
}

// QUIRK: the status codes of the responses that a session shows to this object before it delivers them.
// Not documented. Evidence: black-box observation on macOS 27.3 (tier 2).
// Test: tests/authkit-appleidsession.m
- (NSSet *)relevantHTTPStatusCodes
{
    static const int codes[] = { 431, 433, 434, 435, 441, 442, 443, 444 };
    NSMutableSet *set = [NSMutableSet set];

    for (size_t i = 0; i < sizeof codes / sizeof *codes; i++) {
        [set addObject:[NSNumber numberWithInt:codes[i]]];
    }
    return set;
}

// May wait for the anisette server, if one is configured. A request for which there is no machine data gets the other
// fields only, never made-up values.
- (NSDictionary *)appleIDHeadersForRequest:(NSURLRequest *)request
{
    return HeadersWithMachineData([ClientForURL([request URL]) machineHeaders]);
}

// Answers a session's question on another thread, without blocking the caller.
- (void)answerForTask:(NSURLSessionTask *)task
             response:(NSHTTPURLResponse *)response
              handler:(void (^)(BOOL, NSDictionary *))handler
{
    dispatch_queue_t queue = dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0);

    if (response) {
        // The service did not accept the Apple ID headers. YES would send the request again, and as nothing here can correct
        // the headers, it would do so without end. What macOS does in this case is not known, and whatever repairs the
        // machine identity or the sign-in is not implemented. NO delivers the response to the caller.
        dispatch_async(queue, ^{
            handler(NO, nil);
        });
        return;
    }

    // The current request, not the original one: after a redirect to another host, the question is about that host.
    DarlingAnisetteClient *client = ClientForURL([[task currentRequest] URL]);

    if (client) {
        [client getMachineHeadersWithCompletionHandler:^(NSDictionary *machineHeaders) {
            handler(YES, HeadersWithMachineData(machineHeaders));
        }];
    } else {
        dispatch_async(queue, ^{
            NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

            handler(YES, HeadersWithMachineData(nil));
            [pool drain];
        });
    }
}

- (void)URLSession:(NSURLSession *)session
                            task:(NSURLSessionTask *)task
    getAppleIDHeadersForResponse:(NSHTTPURLResponse *)response
               completionHandler:(void (^)(BOOL, NSDictionary *))completionHandler
{
    [self answerForTask:task response:response handler:completionHandler];
}

- (void)URLSession:(NSURLSession *)session
                                     task:(NSURLSessionTask *)task
    getAppleIDRequestOrHeadersForResponse:(NSHTTPURLResponse *)response
                        completionHandler:(void (^)(BOOL, NSDictionary *, NSURLRequest *))completionHandler
{
    [self answerForTask:task response:response handler:^(BOOL answer, NSDictionary *headers) {
        completionHandler(answer, headers, nil);
    }];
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
