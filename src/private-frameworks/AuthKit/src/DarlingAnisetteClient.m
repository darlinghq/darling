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

/*
 Sources: the anisette v3 server protocol as it is publicly documented by its clients, in particular isideload
 (https://github.com/nab138/isideload, MIT licence). This is an independent implementation, no code was taken over.

 The part of the protocol used here:
   GET  /v3/client_info  -> {"client_info": string, "user_agent": string}
   POST /v3/get_headers  <- {"identifier": base64, "adi_pb": base64}
                         -> {"result": "Headers", "X-Apple-I-MD": ..., "X-Apple-I-MD-M": ..., "X-Apple-I-MD-RINFO": ...}
                         or {"result": "GetHeadersError", "message": string}
 The device identifier is the 16-byte identifier written as a UUID, and the local user identifier (X-Apple-I-MD-LU) is
 the SHA-256 of the identifier in hexadecimal. How an identity is created is described in ../tool/DAIProvisioner.h.
*/

#import "DarlingAnisetteClient.h"
#import <CommonCrypto/CommonDigest.h>
#import <stdatomic.h>

static NSString *const kSettingsSuite = @"org.darlinghq.AuthKit";
static NSString *const kServerKey = @"AnisetteServerURL";

// The data contains a one-time password, so it is used only for a short time.
static const NSTimeInterval kHeadersLifetime = 45;
// After a failure the server is left alone for this long, so that requests do not wait for a dead server one by one.
static const NSTimeInterval kRetryDelay = 10;
static const NSTimeInterval kRequestTimeout = 10;
// The real replies are far below this size.
static const NSUInteger kMaximumReplySize = 64 * 1024;

enum {
    kProblemServerURL = 1 << 0,
    kProblemIdentityMissing = 1 << 1,
    kProblemIdentityInvalid = 1 << 2,
    kProblemUnreachable = 1 << 3,
    kProblemRefused = 1 << 4,
    kProblemNotProvisioned = 1 << 5,
    kProblemBadReply = 1 << 6,
    kProblemClientInfo = 1 << 7,
};

static NSString *const kWithoutMachineData = @"Requests are sent without machine data.";

// Tells the user why there is no machine data, once per cause and process. These messages are listed in README.md. They
// never contain the identity, the machine data, the configured URL or text that came from the server.
static void LogProblem(unsigned int problem, NSString *message, NSString *consequence)
{
    static atomic_uint reported;

    if ((atomic_fetch_or(&reported, problem) & problem) == 0) {
        NSLog(@"AuthKit: %@. %@", message, consequence);
    }
}

// Whether the value is a string that can be a header field value. Printable ASCII only: a line break would let the
// server add header fields of its own to the request.
static BOOL IsHeaderValue(id value)
{
    if (![value isKindOfClass:[NSString class]] || [value length] == 0) {
        return NO;
    }
    for (NSUInteger i = 0; i < [value length]; i++) {
        unichar character = [value characterAtIndex:i];

        if (character < 0x20 || character > 0x7e) {
            return NO;
        }
    }
    return YES;
}

static BOOL IsWithin(NSDate *date, NSTimeInterval interval)
{
    NSTimeInterval age = date ? -[date timeIntervalSinceNow] : interval;

    // The clock may have been set back in the meantime.
    return age >= 0 && age < interval;
}

// Returns the server's base URL without a trailing slash, or nil. The requests contain the identity, so plain http is
// accepted only if it does not leave this computer.
static NSString *ServerFromSetting(id setting)
{
    if (![setting isKindOfClass:[NSString class]]) {
        return nil;
    }
    NSURL *url = [NSURL URLWithString:setting];
    NSString *scheme = [[url scheme] lowercaseString];
    NSString *host = [[url host] lowercaseString];

    if ([host length] == 0 || [url user] || [url password] || [url query] || [url fragment]) {
        return nil;
    }
    if ([scheme isEqualToString:@"http"]) {
        if (![[NSArray arrayWithObjects:@"localhost", @"127.0.0.1", @"::1", nil] containsObject:host]) {
            return nil;
        }
    } else if (![scheme isEqualToString:@"https"]) {
        return nil;
    }
    while ([setting hasSuffix:@"/"]) {
        setting = [setting substringToIndex:[setting length] - 1];
    }
    return setting;
}

@implementation DarlingAnisetteClient

+ (id)serverSetting
{
    // There is no default server: machine data and the identity are given to a third party only if the user says so.
    NSUserDefaults *defaults = [[[NSUserDefaults alloc] initWithSuiteName:kSettingsSuite] autorelease];

    return [defaults objectForKey:kServerKey];
}

+ (NSString *)serverFromSetting:(id)setting
{
    return ServerFromSetting(setting);
}

+ (NSString *)identityPath
{
    NSString *directory = [NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES) firstObject];

    return [directory stringByAppendingPathComponent:@"org.darlinghq.AuthKit/identity.plist"];
}

+ (BOOL)isHeaderValue:(id)value
{
    return IsHeaderValue(value);
}

+ (NSString *)deviceIdentifierForIdentifier:(NSData *)identifier
{
    return [[[[NSUUID alloc] initWithUUIDBytes:[identifier bytes]] autorelease] UUIDString];
}

+ (NSString *)localUserIdentifierForIdentifier:(NSData *)identifier
{
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    NSMutableString *localUser = [NSMutableString stringWithCapacity:2 * sizeof digest];

    CC_SHA256([identifier bytes], (CC_LONG)[identifier length], digest);
    for (size_t i = 0; i < sizeof digest; i++) {
        [localUser appendFormat:@"%02x", digest[i]];
    }
    return localUser;
}

+ (DarlingAnisetteClient *)newClientFromSettings
{
    id setting = [self serverSetting];

    if (setting == nil) {
        return nil;
    }

    NSString *server = [self serverFromSetting:setting];

    if (server == nil) {
        LogProblem(kProblemServerURL, @"AnisetteServerURL is not usable: it has to be an https URL (http only for this "
            @"computer) without user name, query and fragment", kWithoutMachineData);
        return nil;
    }

    NSData *data = [NSData dataWithContentsOfFile:[self identityPath]];

    if (data == nil) {
        LogProblem(kProblemIdentityMissing, @"an anisette server is configured, but there is no readable machine identity "
            @"(identity.plist)", kWithoutMachineData);
        return nil;
    }

    id identity = [NSPropertyListSerialization propertyListWithData:data options:NSPropertyListImmutable format:NULL error:NULL];
    DarlingAnisetteClient *client = [[self alloc] initWithServer:server identity:identity];

    if (client == nil) {
        LogProblem(kProblemIdentityInvalid, @"the machine identity (identity.plist) is not valid", kWithoutMachineData);
    } else {
        client->_logsProblems = YES;
    }
    return client;
}

+ (DarlingAnisetteClient *)sharedClient
{
    static DarlingAnisetteClient *client;
    static dispatch_once_t once;

    dispatch_once(&once, ^{
        client = [self newClientFromSettings];
    });
    return client;
}

// The machine data identifies the machine to Apple and contains a one-time password, so it is given to nobody else: not to
// other hosts that a session with an Apple ID context talks to or is redirected to, and not over plain http.
+ (BOOL)allowsMachineDataForURL:(NSURL *)url
{
    NSString *host = [[url host] lowercaseString];

    if (host == nil || ![[[url scheme] lowercaseString] isEqualToString:@"https"]) {
        return NO;
    }
    // The dot makes this a comparison of whole labels: "notapple.com" does not match.
    return [host isEqualToString:@"apple.com"] || [host hasSuffix:@".apple.com"];
}

- (id)initWithServer:(NSString *)server
{
    self = [super init];
    if (self) {
        // An ephemeral configuration has no Apple ID context, so these requests do not lead back into AKAppleIDSession.
        NSURLSessionConfiguration *configuration = [NSURLSessionConfiguration ephemeralSessionConfiguration];

        _server = [server copy];
        _queue = dispatch_queue_create("org.darlinghq.AuthKit.anisette", DISPATCH_QUEUE_SERIAL);
        [configuration setTimeoutIntervalForRequest:kRequestTimeout];
        [configuration setTimeoutIntervalForResource:kRequestTimeout];
        [configuration setURLCache:nil];
        [configuration setHTTPCookieStorage:nil];
        _session = [[NSURLSession sessionWithConfiguration:configuration delegate:self delegateQueue:nil] retain];
    }
    return self;
}

- (id)initWithServer:(NSString *)server identity:(NSDictionary *)identity
{
    if (![identity isKindOfClass:[NSDictionary class]]) {
        [self release];
        return nil;
    }

    NSData *identifier = [identity objectForKey:@"identifier"];
    id provisioning = [identity objectForKey:@"adi_pb"];
    id description = [identity objectForKey:@"client_info"];
    id userAgent = [identity objectForKey:@"user_agent"];

    // The protocol transports it as base64, so both that text and the bytes themselves are accepted.
    if ([provisioning isKindOfClass:[NSString class]]) {
        NSArray *lines = [provisioning componentsSeparatedByCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];

        provisioning = [[[NSData alloc] initWithBase64EncodedString:[lines componentsJoinedByString:@""] options:0] autorelease];
    }
    if (![identifier isKindOfClass:[NSData class]] || [identifier length] != 16
        || ![provisioning isKindOfClass:[NSData class]] || [provisioning length] == 0
        || (description != nil && !IsHeaderValue(description)) || (userAgent != nil && !IsHeaderValue(userAgent))) {
        [self release];
        return nil;
    }

    self = [self initWithServer:server];
    if (self) {
        NSDictionary *body = [NSDictionary dictionaryWithObjectsAndKeys:
            [identifier base64EncodedStringWithOptions:0], @"identifier",
            [provisioning base64EncodedStringWithOptions:0], @"adi_pb", nil];

        _deviceIdentifier = [[[self class] deviceIdentifierForIdentifier:identifier] copy];
        _localUserIdentifier = [[[self class] localUserIdentifierForIdentifier:identifier] copy];
        _clientDescription = [description copy];
        _userAgent = [userAgent copy];
        _requestBody = [[NSJSONSerialization dataWithJSONObject:body options:0 error:NULL] retain];
    }
    return self;
}

- (void)dealloc
{
    [_server release];
    [_deviceIdentifier release];
    [_localUserIdentifier release];
    [_requestBody release];
    [_session release];
    if (_queue) {
        dispatch_release(_queue);
    }
    [_problem release];
    [_clientDescription release];
    [_userAgent release];
    [_clientInformationFailure release];
    [_headers release];
    [_headersDate release];
    [_headersFailure release];
    [super dealloc];
}

// The request contains the identity, so it goes only to the server that the user configured. The redirect response itself
// becomes the result, which is then rejected for its status code.
- (void)URLSession:(NSURLSession *)session
                          task:(NSURLSessionTask *)task
    willPerformHTTPRedirection:(NSHTTPURLResponse *)response
                    newRequest:(NSURLRequest *)request
             completionHandler:(void (^)(NSURLRequest *))completionHandler
{
    completionHandler(nil);
}

// Runs on _queue.
- (void)reportProblem:(unsigned int)problem message:(NSString *)message consequence:(NSString *)consequence
{
    [_problem release];
    _problem = [message copy];
    if (_logsProblems) {
        LogProblem(problem, message, consequence);
    }
}

- (void)reportProblem:(unsigned int)problem message:(NSString *)message
{
    [self reportProblem:problem message:message consequence:kWithoutMachineData];
}

// Sends a request to the server and waits for the reply, which has to be a JSON object. Runs on _queue. Returns nil after
// reporting the problem.
- (NSDictionary *)replyForPath:(NSString *)path body:(NSData *)body
{
    NSURL *url = [NSURL URLWithString:[_server stringByAppendingString:path]];
    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:url];
    dispatch_semaphore_t finished = dispatch_semaphore_create(0);
    NSMutableDictionary *outcome = [NSMutableDictionary dictionary];
    NSData *result = nil;
    NSInteger status = 0;

    if (body) {
        [request setHTTPMethod:@"POST"];
        [request setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
        [request setHTTPBody:body];
    }

    // The handler owns a reference of its own, as it may run after this method has given up waiting. Blocks do not retain
    // dispatch objects on the legacy Objective-C runtime.
    dispatch_retain(finished);

    NSURLSessionTask *task = [_session dataTaskWithRequest:request completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
        if (error == nil && [response isKindOfClass:[NSHTTPURLResponse class]]) {
            [outcome setObject:[NSNumber numberWithInteger:[(NSHTTPURLResponse *)response statusCode]] forKey:@"status"];
            [outcome setValue:data forKey:@"data"];
        }
        dispatch_semaphore_signal(finished);
        dispatch_release(finished);
    }];

    [task resume];
    // The session's timeouts normally end the task before this.
    if (dispatch_semaphore_wait(finished, dispatch_time(DISPATCH_TIME_NOW, (int64_t)((kRequestTimeout + 2) * NSEC_PER_SEC))) == 0) {
        status = [[outcome objectForKey:@"status"] integerValue];
        result = [outcome objectForKey:@"data"];
    } else {
        [task cancel];
    }
    dispatch_release(finished);

    if (status == 0) {
        [self reportProblem:kProblemUnreachable message:@"the anisette server could not be reached"];
        return nil;
    }
    if (status != 200) {
        [self reportProblem:kProblemRefused message:[NSString stringWithFormat:@"the anisette server answered with HTTP "
            @"status %ld", (long)status]];
        return nil;
    }

    id reply = nil;

    if ([result length] > 0 && [result length] <= kMaximumReplySize) {
        reply = [NSJSONSerialization JSONObjectWithData:result options:0 error:NULL];
    }
    if (![reply isKindOfClass:[NSDictionary class]]) {
        [self reportProblem:kProblemBadReply message:@"the anisette server sent a reply that is not valid"];
        return nil;
    }
    return reply;
}

- (NSDictionary *)fetchHeaders
{
    NSDictionary *reply = [self replyForPath:@"/v3/get_headers" body:_requestBody];

    if (reply == nil) {
        return nil;
    }
    if ([[reply objectForKey:@"result"] isEqual:@"GetHeadersError"]) {
        id message = [reply objectForKey:@"message"];

        // The protocol has no separate field for the cause. -45061 stands for an identity that is not provisioned.
        if ([message isKindOfClass:[NSString class]] && [message rangeOfString:@"-45061"].location != NSNotFound) {
            [self reportProblem:kProblemNotProvisioned message:@"the anisette server says that the machine identity is "
                @"not provisioned"];
        } else {
            [self reportProblem:kProblemRefused message:@"the anisette server could not make machine data for the machine "
                @"identity"];
        }
        return nil;
    }

    NSMutableDictionary *headers = [NSMutableDictionary dictionary];
    BOOL valid = [[reply objectForKey:@"result"] isEqual:@"Headers"];

    // Only these fields are taken over; a server cannot add others.
    for (NSString *name in [NSArray arrayWithObjects:@"X-Apple-I-MD", @"X-Apple-I-MD-M", @"X-Apple-I-MD-RINFO", nil]) {
        id value = [reply objectForKey:name];

        if (IsHeaderValue(value)) {
            [headers setObject:value forKey:name];
        } else {
            valid = NO;
        }
    }
    if (!valid) {
        [self reportProblem:kProblemBadReply message:@"the anisette server sent a reply that is not valid"];
        return nil;
    }
    [headers setObject:_localUserIdentifier forKey:@"X-Apple-I-MD-LU"];
    // The machine data is valid only together with the device it was made for.
    [headers setObject:_deviceIdentifier forKey:@"X-Mme-Device-Id"];
    return headers;
}

// Runs on _queue, so that callers who arrive during a fetch find its result, good or bad.
- (NSDictionary *)currentHeaders
{
    if (_requestBody == nil) {
        return nil;
    }
    if (_headers && IsWithin(_headersDate, kHeadersLifetime)) {
        return _headers;
    }
    [_headers release];
    _headers = nil;
    if (IsWithin(_headersFailure, kRetryDelay)) {
        return nil;
    }

    // Counted from before the request: the one-time password is at least not older than that.
    NSDate *start = [NSDate date];

    _headers = [[self fetchHeaders] copy];
    if (_headers) {
        [_headersDate release];
        _headersDate = [start retain];
    } else {
        [_headersFailure release];
        _headersFailure = [[NSDate alloc] init];
    }
    return _headers;
}

- (NSString *)deviceIdentifier
{
    return _deviceIdentifier;
}

// Asks the server for whatever the identity does not have. Runs on _queue.
- (void)fetchClientInformation
{
    if (IsWithin(_clientInformationFailure, kRetryDelay)) {
        return;
    }

    NSDictionary *reply = [self replyForPath:@"/v3/client_info" body:nil];
    id description = [reply objectForKey:@"client_info"];
    id userAgent = [reply objectForKey:@"user_agent"];

    if (_userAgent == nil && IsHeaderValue(userAgent)) {
        _userAgent = [userAgent copy];
    }
    if (_clientDescription == nil && IsHeaderValue(description)) {
        _clientDescription = [description copy];
    }
    if (_clientDescription == nil || _userAgent == nil) {
        [_clientInformationFailure release];
        _clientInformationFailure = [[NSDate alloc] init];
    }
    if (_clientDescription == nil) {
        // Without a reply, the reason for that has been reported already, and is the more useful one to keep.
        NSString *reason = reply ? nil : [[_problem retain] autorelease];

        [self reportProblem:kProblemClientInfo message:@"the anisette server did not provide a client description"
                consequence:@"The description of this system is used instead."];
        if (reason) {
            [_problem release];
            _problem = [reason copy];
        }
    }
}

- (NSString *)clientDescription
{
    __block NSString *description = nil;

    dispatch_sync(_queue, ^{
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

        if (_clientDescription == nil) {
            [self fetchClientInformation];
        }
        description = [_clientDescription retain];
        [pool drain];
    });
    return [description autorelease];
}

- (NSString *)userAgent
{
    __block NSString *userAgent = nil;

    dispatch_sync(_queue, ^{
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

        if (_userAgent == nil) {
            [self fetchClientInformation];
        }
        userAgent = [_userAgent retain];
        [pool drain];
    });
    return [userAgent autorelease];
}

- (NSString *)problem
{
    __block NSString *problem = nil;

    dispatch_sync(_queue, ^{
        problem = [_problem retain];
    });
    return [problem autorelease];
}

- (NSDictionary *)machineHeaders
{
    __block NSDictionary *headers = nil;

    dispatch_sync(_queue, ^{
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

        headers = [[self currentHeaders] retain];
        [pool drain];
    });
    return [headers autorelease];
}

- (void)getMachineHeadersWithCompletionHandler:(void (^)(NSDictionary *headers))handler
{
    dispatch_async(_queue, ^{
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
        NSDictionary *headers = [self currentHeaders];

        // Not on _queue: the handler may take its time or ask for the headers again.
        dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
            NSAutoreleasePool *handlerPool = [[NSAutoreleasePool alloc] init];

            handler(headers);
            [handlerPool drain];
        });
        [pool drain];
    });
}

@end
