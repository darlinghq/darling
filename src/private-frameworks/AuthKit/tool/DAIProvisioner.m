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

#import "DAIProvisioner.h"
#import "DAIError.h"
#import "DarlingAnisetteClient.h"
#import <CommonCrypto/CommonRandom.h>

// For the whole exchange. Two requests to Apple are part of it.
static const NSTimeInterval kTimeout = 90;
// The real messages are far below this size.
static const NSInteger kMaximumMessageSize = 256 * 1024;

@implementation DAIProvisioner

- (id)initWithServer:(NSString *)server transport:(id<DAITransport>)transport
{
    self = [super init];
    if (self) {
        _server = [server copy];
        _client = [[DarlingAnisetteClient alloc] initWithServer:server];

        NSString *description = [_client clientDescription];
        NSString *userAgent = [_client userAgent];

        if (description && userAgent) {
            _services = [[DAIAppleServices alloc] initWithTransport:transport clientDescription:description userAgent:userAgent];
        }
    }
    return self;
}

- (void)dealloc
{
    [_server release];
    [_client release];
    [_services release];
    [_task release];
    [_deadline release];
    [super dealloc];
}

// The identity is given only to the server that the user configured.
- (void)URLSession:(NSURLSession *)session
                          task:(NSURLSessionTask *)task
    willPerformHTTPRedirection:(NSHTTPURLResponse *)response
                    newRequest:(NSURLRequest *)request
             completionHandler:(void (^)(NSURLRequest *))completionHandler
{
    completionHandler(nil);
}

- (dispatch_time_t)timeLeft
{
    return dispatch_time(DISPATCH_TIME_NOW, (int64_t)(MAX([_deadline timeIntervalSinceNow], 0) * NSEC_PER_SEC));
}

static NSError *ConnectionError(void)
{
    return DAIMakeError(DAIErrorNetwork, @"The connection to the anisette server failed or ended before the machine identity was "
        @"complete. Check that AnisetteServerURL is the address of a server for version 3 of the protocol.");
}

- (NSDictionary *)receiveWithError:(NSError **)error
{
    dispatch_semaphore_t finished = dispatch_semaphore_create(0);
    NSMutableDictionary *outcome = [NSMutableDictionary dictionary];
    NSString *text = nil;

    [_task receiveMessageWithCompletionHandler:^(NSURLSessionWebSocketMessage *message, NSError *problem) {
        if (problem == nil && [message type] == NSURLSessionWebSocketMessageTypeString) {
            [outcome setValue:[message string] forKey:@"text"];
        }
        dispatch_semaphore_signal(finished);
    }];
    // The handler retains the semaphore and the dictionary, as it may run after this method has given up waiting.
    if (dispatch_semaphore_wait(finished, [self timeLeft]) == 0) {
        text = [outcome objectForKey:@"text"];
    }
    dispatch_release(finished);
    if (text == nil) {
        return DAIFail(error, ConnectionError());
    }

    id message = [NSJSONSerialization JSONObjectWithData:[text dataUsingEncoding:NSUTF8StringEncoding] options:0 error:NULL];

    if (![message isKindOfClass:[NSDictionary class]]) {
        return DAIFail(error, DAIMakeError(DAIErrorBadReply, @"The anisette server sent a message that could not be understood."));
    }
    return message;
}

- (BOOL)send:(NSDictionary *)reply error:(NSError **)error
{
    NSData *data = [NSJSONSerialization dataWithJSONObject:reply options:0 error:NULL];
    NSString *text = [[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] autorelease];
    NSURLSessionWebSocketMessage *message = [[[NSURLSessionWebSocketMessage alloc] initWithString:text] autorelease];
    dispatch_semaphore_t finished = dispatch_semaphore_create(0);
    NSMutableDictionary *outcome = [NSMutableDictionary dictionary];
    BOOL sent = NO;

    [_task sendMessage:message completionHandler:^(NSError *problem) {
        if (problem == nil) {
            [outcome setObject:[NSNull null] forKey:@"sent"];
        }
        dispatch_semaphore_signal(finished);
    }];
    if (dispatch_semaphore_wait(finished, [self timeLeft]) == 0) {
        sent = [outcome count] != 0;
    }
    dispatch_release(finished);
    if (!sent) {
        DAIFail(error, ConnectionError());
    }
    return sent;
}

// Asks one of the two services. Returns the values of the keys, or nil if one of them is missing.
- (NSDictionary *)valuesForKeys:(NSArray *)keys
                      ofService:(NSString *)name
                        request:(NSDictionary *)request
                     identifier:(NSData *)identifier
                          error:(NSError **)error
{
    NSURL *address = [_services addressOfService:name error:error];

    if (address == nil) {
        return nil;
    }

    NSDictionary *headers = [NSDictionary dictionaryWithObjectsAndKeys:
        [DarlingAnisetteClient localUserIdentifierForIdentifier:identifier], @"X-Apple-I-MD-LU",
        [DarlingAnisetteClient deviceIdentifierForIdentifier:identifier], @"X-Mme-Device-Id", nil];
    NSDictionary *response = [_services responseForRequest:request header:[NSDictionary dictionary] URL:address headers:headers
                                                     error:error];
    NSMutableDictionary *values = [NSMutableDictionary dictionary];

    if (response == nil) {
        return nil;
    }
    for (NSString *key in keys) {
        id value = [response objectForKey:key];

        if (![value isKindOfClass:[NSString class]]) {
            return DAIFail(error, DAIMakeError(DAIErrorBadReply, @"Apple's service sent a reply without the data for the machine "
                @"identity."));
        }
        [values setObject:value forKey:key];
    }
    return values;
}

// The error for a message that was not expected, which includes those in which the server gives up.
static NSError *ErrorForMessage(NSString *type)
{
    if ([type isEqual:@"Timeout"]) {
        return DAIMakeError(DAIErrorNetwork, @"The anisette server waited too long for an answer. Try again.");
    }
    if ([type isEqual:@"InvalidIdentifier"]) {
        return DAIMakeError(DAIErrorBadReply, @"The anisette server did not accept the identifier for the machine identity.");
    }
    if ([type isEqual:@"StartProvisioningError"] || [type isEqual:@"EndProvisioningError"]) {
        return DAIMakeError(DAIErrorBadReply, @"The anisette server could not create the machine identity (%@). See the server's "
            @"own log.", type);
    }
    return DAIMakeError(DAIErrorBadReply, @"The anisette server sent a message that was not expected.");
}

- (NSDictionary *)exchangeWithIdentifier:(NSData *)identifier error:(NSError **)error
{
    NSArray *const order = [NSArray arrayWithObjects:@"GiveIdentifier", @"GiveStartProvisioningData", @"GiveEndProvisioningData",
        @"ProvisioningSuccess", nil];

    for (NSString *expected in order) {
        NSDictionary *message = [self receiveWithError:error];
        NSDictionary *reply = nil;

        if (message == nil) {
            return nil;
        }
        if (![[message objectForKey:@"result"] isEqual:expected]) {
            return DAIFail(error, ErrorForMessage([message objectForKey:@"result"]));
        }

        if ([expected isEqual:@"GiveIdentifier"]) {
            reply = [NSDictionary dictionaryWithObject:[identifier base64EncodedStringWithOptions:0] forKey:@"identifier"];
        } else if ([expected isEqual:@"GiveStartProvisioningData"]) {
            reply = [self valuesForKeys:[NSArray arrayWithObject:@"spim"] ofService:@"midStartProvisioning"
                                request:[NSDictionary dictionary] identifier:identifier error:error];
        } else if ([expected isEqual:@"GiveEndProvisioningData"]) {
            id cpim = [message objectForKey:@"cpim"];

            // It becomes part of an XML document, in which not every character is possible. The real value is base64.
            if (![DarlingAnisetteClient isHeaderValue:cpim]) {
                return DAIFail(error, ErrorForMessage(nil));
            }
            reply = [self valuesForKeys:[NSArray arrayWithObjects:@"ptm", @"tk", nil] ofService:@"midFinishProvisioning"
                                request:[NSDictionary dictionaryWithObject:cpim forKey:@"cpim"] identifier:identifier error:error];
        } else {
            id encoded = [message objectForKey:@"adi_pb"];
            NSData *provisioning = [encoded isKindOfClass:[NSString class]]
                ? [[[NSData alloc] initWithBase64EncodedString:encoded options:0] autorelease] : nil;

            if ([provisioning length] == 0) {
                return DAIFail(error, ErrorForMessage(nil));
            }
            return [NSDictionary dictionaryWithObjectsAndKeys:
                identifier, @"identifier",
                provisioning, @"adi_pb",
                [_client clientDescription], @"client_info",
                [_client userAgent], @"user_agent", nil];
        }
        if (reply == nil || ![self send:reply error:error]) {
            return nil;
        }
    }
    return nil; // not reached: the last message returns
}

- (NSDictionary *)createIdentityWithError:(NSError **)error
{
    unsigned char identifier[16];

    if (_services == nil) {
        NSString *problem = [_client problem] ?: @"the anisette server did not provide a client description and a user agent";

        return DAIFail(error, DAIMakeError(DAIErrorNetwork, @"No machine identity was created: %@.", problem));
    }
    if (CCRandomGenerateBytes(identifier, sizeof identifier) != kCCSuccess) {
        return DAIFail(error, DAIMakeError(DAIErrorGeneral, @"The system did not provide random numbers."));
    }

    // http becomes ws, and https becomes wss.
    NSURLComponents *address = [NSURLComponents componentsWithString:[_server stringByAppendingString:@"/v3/provisioning_session"]];
    [address setScheme:[[[address scheme] lowercaseString] isEqual:@"https"] ? @"wss" : @"ws"];

    NSURLSessionConfiguration *configuration = [NSURLSessionConfiguration ephemeralSessionConfiguration];
    [configuration setURLCache:nil];
    [configuration setHTTPCookieStorage:nil];
    [configuration setTimeoutIntervalForRequest:kTimeout];

    // The session retains its delegate until it is invalidated.
    NSURLSession *session = [NSURLSession sessionWithConfiguration:configuration delegate:self delegateQueue:nil];

    [_task release];
    _task = [[session webSocketTaskWithURL:[address URL]] retain];
    [_task setMaximumMessageSize:kMaximumMessageSize];
    [_deadline release];
    _deadline = [[NSDate alloc] initWithTimeIntervalSinceNow:kTimeout];
    [_task resume];

    NSDictionary *identity = [self exchangeWithIdentifier:[NSData dataWithBytes:identifier length:sizeof identifier] error:error];

    [_task cancelWithCloseCode:NSURLSessionWebSocketCloseCodeNormalClosure reason:nil];
    [session finishTasksAndInvalidate];
    return identity;
}

@end
