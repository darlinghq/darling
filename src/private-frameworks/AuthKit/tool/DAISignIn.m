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

#import "DAISignIn.h"
#import "DAIAppleServices.h"
#import "DAICrypto.h"
#import "DAIError.h"
#import "DAISRPClient.h"
#import "DarlingAnisetteClient.h"

static NSString *const kApplication = @"com.apple.gs.xcode.auth";
static NSString *const kSecondFactorAddress = @"https://gsa.apple.com/auth";
static NSString *const kJSONType = @"application/json";
static NSString *const kPropertyListType = @"text/x-xml-plist";

// Error codes of the service that are known from observation or from isideload.
enum {
    kIdentityRefused = -29004,
    kWrongPassword = -22406,
    kWrongCode = -21669,
    kSMSNotSentAgain1 = -22979,   // no new message was sent, but the last code is still valid
    kSMSNotSentAgain2 = -22981,
};

// More wrong codes than this in one run are not sent.
static const int kMaximumWrongCodes = 3;

// The number that the service sends decides how long the calculation takes, so it has a limit; the lower one is the minimum
// that RFC 8018 recommends, so that a proof does not make the password easy to guess.
static const long long kMinimumIterations = 1000, kMaximumIterations = 10 * 1000 * 1000;

static NSError *BadReply(void)
{
    return DAIMakeError(DAIErrorBadReply, @"Apple's service sent a reply that could not be understood. The sign-in was stopped.");
}

static long long ServiceCode(NSError *error)
{
    return [error code] == DAIErrorService ? [[[error userInfo] objectForKey:DAIServiceCodeKey] longLongValue] : 0;
}

// Adds what the user can do about an error that the service reported during the sign-in.
static NSError *Explained(NSError *error)
{
    if ([error code] != DAIErrorService) {
        return error;
    }

    NSString *advice;

    switch (ServiceCode(error)) {
    case kWrongPassword:
        advice = @"The Apple ID or the password is wrong.";
        break;
    case kIdentityRefused:
        advice = @"Apple refuses the machine identity. This says nothing about your password.";
        break;
    default:
        advice = @"Check on another device or at https://account.apple.com that you can sign in there and that Apple does not ask "
            @"for something first. If the account is locked, see https://iforgot.apple.com.";
        break;
    }
    return DAIMakeError(DAIErrorService, @"%@\n%@\nNothing is tried again by itself, because repeated attempts can lock the account.",
        [error localizedDescription], advice);
}

static id ValueOfClass(NSDictionary *dictionary, NSString *key, Class class)
{
    id value = [dictionary objectForKey:key];

    return [value isKindOfClass:class] ? value : nil;
}

@interface DAISignIn ()
- (BOOL)signInWithError:(NSError **)error;
- (BOOL)takeSessionData:(NSData *)encrypted key:(DAISecret *)key error:(NSError **)error;
- (BOOL)passSecondFactorWithError:(NSError **)error;
- (NSDictionary *)applicationTokenWithError:(NSError **)error;
@end

@implementation DAISignIn

- (id)initWithTransport:(id<DAITransport>)transport
                 client:(DarlingAnisetteClient *)client
                console:(id<DAIConsole>)console
               userName:(NSString *)userName
           passwordHash:(DAISecret *)passwordHash
                  error:(NSError **)error
{
    self = [super init];
    if (self) {
        NSString *description = [client clientDescription], *userAgent = [client userAgent];

        if (description == nil || userAgent == nil) {
            [self release];
            return DAIFail(error, DAIMakeError(DAIErrorNetwork, @"The sign-in was not started: %@.",
                [client problem] ?: @"the anisette server did not provide a client description and a user agent"));
        }
        _services = [[DAIAppleServices alloc] initWithTransport:transport clientDescription:description userAgent:userAgent];
        _client = [client retain];
        _console = [console retain];
        _userName = [userName copy];
        _passwordHash = [passwordHash retain];
    }
    return self;
}

- (void)dealloc
{
    [_services release];
    [_client release];
    [_console release];
    [_userName release];
    [_passwordHash release];
    [_missingStep release];
    [_alternateDSID release];
    [_identityToken release];
    [_applicationKey release];
    [_sessionCookie release];
    [super dealloc];
}

- (BOOL)identityAccepted
{
    return _identityAccepted;
}

- (NSDictionary *)resultWithError:(NSError **)error
{
    if (![self signInWithError:error]) {
        return nil;
    }
    if (_missingStep) {
        if (![self passSecondFactorWithError:error] || ![self signInWithError:error]) {
            return nil;
        }
        if (_missingStep) {
            return DAIFail(error, DAIMakeError(DAIErrorService, @"Apple accepted the code, but still wants another step (%@). The "
                @"sign-in was stopped.", DAIPrintableText(_missingStep)));
        }
    }
    return [self applicationTokenWithError:error];
}

- (NSDictionary *)machineHeadersWithError:(NSError **)error
{
    NSDictionary *headers = [_client machineHeaders];

    return headers ?: DAIFail(error, DAIMakeError(DAIErrorNetwork, @"There is no machine data for the sign-in: %@.",
        [_client problem] ?: @"the anisette server did not provide it"));
}

// Sends one of the three requests, with the machine data added to it.
- (NSDictionary *)responseForRequest:(NSDictionary *)request error:(NSError **)error
{
    NSURL *address = [_services addressOfService:@"gsService" error:error];
    NSDictionary *machine = address ? [self machineHeadersWithError:error] : nil;

    if (machine == nil) {
        return nil;
    }

    NSMutableDictionary *data = [NSMutableDictionary dictionaryWithObjectsAndKeys:
        @"true", @"bootstrap",
        @"true", @"icscrec",
        @"en_US", @"loc",
        @"false", @"pbe",
        @"true", @"prkgen",
        @"iCloud", @"svct", nil];
    NSMutableDictionary *complete = [[request mutableCopy] autorelease];

    for (NSString *name in [NSArray arrayWithObjects:@"X-Mme-Device-Id", @"X-Apple-I-MD", @"X-Apple-I-MD-M", nil]) {
        [data setObject:[machine objectForKey:name] forKey:name];
    }
    [complete setObject:data forKey:@"cpd"];
    return [_services responseForRequest:complete header:[NSDictionary dictionaryWithObject:@"1.0.1" forKey:@"Version"]
                                     URL:address headers:nil error:error];
}

#pragma mark Password

- (BOOL)signInWithError:(NSError **)error
{
    DAISRPClient *client = [[[DAISRPClient alloc] init] autorelease];
    NSError *problem = nil;

    [_missingStep release];
    _missingStep = nil;
    _codeWasSent = NO;
    if (client == nil) {
        DAIFail(error, DAIMakeError(DAIErrorGeneral, @"The calculation for the sign-in could not be started."));
        return NO;
    }

    NSDictionary *response = [self responseForRequest:[NSDictionary dictionaryWithObjectsAndKeys:
        @"init", @"o",
        _userName, @"u",
        [client publicValue], @"A2k",
        [NSArray arrayWithObjects:@"s2k", @"s2k_fo", nil], @"ps", nil] error:&problem];

    if (response == nil) {
        // Only here, before the first proof was sent, it is known that the refusal is not about the password.
        if (ServiceCode(problem) == kIdentityRefused && !_identityAccepted) {
            problem = DAIMakeError(DAIErrorIdentityRefused, @"Apple refuses this computer's machine identity (error -29004). The "
                @"password was not checked. As far as is known, this does not change for an identity, but another one may be accepted.");
        }
        DAIFail(error, Explained(problem));
        return NO;
    }

    NSData *salt = ValueOfClass(response, @"s", [NSData class]);
    NSData *serverValue = ValueOfClass(response, @"B", [NSData class]);
    long long iterations = [ValueOfClass(response, @"i", [NSNumber class]) longLongValue];
    NSString *protocol = ValueOfClass(response, @"sp", [NSString class]);
    NSString *cookie = ValueOfClass(response, @"c", [NSString class]);

    if (salt == nil || serverValue == nil || protocol == nil || cookie == nil) {
        DAIFail(error, BadReply());
        return NO;
    }
    _identityAccepted = YES;

    DAISecret *password = [salt length] >= 8 && iterations >= kMinimumIterations && iterations <= kMaximumIterations
        ? DAIStretchedPassword(_passwordHash, protocol, salt, (uint32_t)iterations) : nil;

    if (password == nil || ![client takeServerValue:serverValue salt:salt userName:_userName password:password]) {
        DAIFail(error, DAIMakeError(DAIErrorBadReply, @"Apple's service asked for a calculation with the password that is not known or "
            @"not safe. The sign-in was stopped."));
        return NO;
    }

    response = [self responseForRequest:[NSDictionary dictionaryWithObjectsAndKeys:
        @"complete", @"o",
        _userName, @"u",
        cookie, @"c",
        [client proof], @"M1", nil] error:&problem];
    if (response == nil) {
        DAIFail(error, Explained(problem));
        return NO;
    }

    // Before anything else of the reply is used: only a server that knows the password's verifier can send the right proof.
    DAISecret *key = [client sessionKeyForServerProof:ValueOfClass(response, @"M2", [NSData class])];

    if (key == nil) {
        DAIFail(error, DAIMakeError(DAIErrorBadReply, @"The server could not prove that it is Apple's service. The sign-in was "
            @"stopped."));
        return NO;
    }
    if (![self takeSessionData:ValueOfClass(response, @"spd", [NSData class]) key:key error:error]) {
        return NO;
    }

    NSDictionary *status = ValueOfClass(response, @"Status", [NSDictionary class]);
    id missing = [status objectForKey:@"au"];

    if (missing && ![missing isKindOfClass:[NSString class]]) {
        DAIFail(error, BadReply());
        return NO;
    }
    if ([missing length] != 0 && ![missing isEqual:@"repair"]) { // "repair": the account has no second factor
        _missingStep = [missing copy];
    } else if ([ValueOfClass(status, @"hsc", [NSNumber class]) longLongValue] == 409) {
        // A code is needed and was sent to the trusted devices already.
        _missingStep = [@"trustedDeviceSecondaryAuth" copy];
        _codeWasSent = YES;
    }
    return YES;
}

- (BOOL)takeSessionData:(NSData *)encrypted key:(DAISecret *)key error:(NSError **)error
{
    NSDictionary *session = [DAIDecryptSessionData(key, encrypted) dictionaryFromPropertyList];
    NSString *alternateDSID = ValueOfClass(session, @"adsid", [NSString class]);
    NSString *identityToken = ValueOfClass(session, @"GsIdmsToken", [NSString class]);
    NSData *applicationKey = ValueOfClass(session, @"sk", [NSData class]);
    NSData *cookie = ValueOfClass(session, @"c", [NSData class]);

    // Both strings become part of a header field. The rest is only needed, and maybe only there, once nothing is missing.
    if (![DarlingAnisetteClient isHeaderValue:alternateDSID] || ![DarlingAnisetteClient isHeaderValue:identityToken]) {
        DAIFail(error, BadReply());
        return NO;
    }
    [_alternateDSID release];
    _alternateDSID = [alternateDSID copy];
    [_identityToken release];
    _identityToken = [identityToken copy];
    [_applicationKey release];
    _applicationKey = [[DAISecret secretWithBytes:[applicationKey bytes] length:[applicationKey length]] retain];
    [_sessionCookie release];
    _sessionCookie = [cookie copy];
    return YES;
}

#pragma mark Second factor

- (DAIReply *)replyForMethod:(NSString *)method
                         URL:(NSURL *)url
                 contentType:(NSString *)contentType
                        code:(NSString *)code
                        JSON:(NSDictionary *)message
                       error:(NSError **)error
{
    NSDictionary *machine = [self machineHeadersWithError:error];

    if (machine == nil) {
        return nil;
    }

    NSData *identity = [[NSString stringWithFormat:@"%@:%@", _alternateDSID, _identityToken] dataUsingEncoding:NSUTF8StringEncoding];
    NSMutableDictionary *headers = [NSMutableDictionary dictionaryWithObject:[identity base64EncodedStringWithOptions:0]
                                                                      forKey:@"X-Apple-Identity-Token"];

    for (NSString *name in [NSArray arrayWithObjects:@"X-Mme-Device-Id", @"X-Apple-I-MD", @"X-Apple-I-MD-M", @"X-Apple-I-MD-RINFO", nil]) {
        [headers setObject:[machine objectForKey:name] forKey:name];
    }
    [headers setValue:code forKey:@"security-code"];
    return [_services replyForMethod:method URL:url contentType:contentType headers:headers
        body:message ? [NSJSONSerialization dataWithJSONObject:message options:0 error:NULL] : nil error:error];
}

// The error that a reply of the services for text messages means, or nil for success.
static NSError *ErrorInJSONReply(DAIReply *reply)
{
    id message = [[reply body] length] ? [NSJSONSerialization JSONObjectWithData:[reply body] options:0 error:NULL] : nil;

    if ([reply statusCode] >= 200 && [reply statusCode] < 300) {
        return nil;
    }
    message = [message isKindOfClass:[NSDictionary class]] ? message : nil;

    id first = [ValueOfClass(message, @"serviceErrors", [NSArray class]) firstObject];
    id code = [first isKindOfClass:[NSDictionary class]] ? [first objectForKey:@"code"] : nil;

    if ([code isKindOfClass:[NSString class]] || [code isKindOfClass:[NSNumber class]]) {
        return [DAIAppleServices errorInResponse:[NSDictionary dictionaryWithObjectsAndKeys:
            [NSNumber numberWithLongLong:[code longLongValue] ?: -1], @"ec",
            [first objectForKey:@"message"] ?: @"", @"em", nil]];
    }
    return [DAIAppleServices errorForStatusCode:[reply statusCode]];
}

- (NSArray *)telephoneNumbersWithError:(NSError **)error
{
    DAIReply *reply = [self replyForMethod:@"GET" URL:[NSURL URLWithString:kSecondFactorAddress] contentType:kJSONType code:nil
                                      JSON:nil error:error];

    if (reply == nil) {
        return nil;
    }

    id message = [[reply body] length] ? [NSJSONSerialization JSONObjectWithData:[reply body] options:0 error:NULL] : nil;
    NSMutableArray *numbers = [NSMutableArray array];

    message = [message isKindOfClass:[NSDictionary class]] ? message : nil;
    for (id number in ValueOfClass(message, @"trustedPhoneNumbers", [NSArray class])) {
        if ([number isKindOfClass:[NSDictionary class]] && ValueOfClass(number, @"id", [NSNumber class])) {
            [numbers addObject:number];
        }
    }
    return [numbers count] ? numbers : DAIFail(error, DAIMakeError(DAIErrorService, @"Apple did not provide a telephone number to send "
        @"a text message to."));
}

// Whether a reply says that a code was sent to the number a short time ago and can still be used.
static BOOL IsActiveChallenge(DAIReply *reply, NSNumber *number)
{
    id message = [reply statusCode] == 412 && [[reply body] length]
        ? [NSJSONSerialization JSONObjectWithData:[reply body] options:0 error:NULL] : nil;

    if (![message isKindOfClass:[NSDictionary class]]) {
        return NO;
    }

    NSDictionary *code = ValueOfClass(message, @"securityCode", [NSDictionary class]);

    for (NSString *obstacle in [NSArray arrayWithObjects:@"tooManyCodesSent", @"tooManyCodesValidated", @"securityCodeLocked",
             @"securityCodeCooldown", nil]) {
        NSNumber *value = ValueOfClass(code, obstacle, [NSNumber class]);

        if (value == nil || [value boolValue]) {
            return NO;
        }
    }
    return [[message objectForKey:@"mode"] isEqual:@"sms"] && [[message objectForKey:@"type"] isEqual:@"verification"]
        && [[message objectForKey:@"authenticationType"] isEqual:@"hsa2"]
        && [[ValueOfClass(message, @"trustedPhoneNumber", [NSDictionary class]) objectForKey:@"id"] isEqual:number];
}

// Has a text message sent. Returns the number of the telephone, as the service counts them.
- (NSNumber *)sendTextMessageWithError:(NSError **)error
{
    NSArray *numbers = [self telephoneNumbersWithError:error];
    NSNumber *number = nil;

    if (numbers == nil) {
        return nil;
    }
    if ([numbers count] == 1) {
        number = [[numbers firstObject] objectForKey:@"id"];
    } else {
        [_console showMessage:@"Apple can send a text message with a code to:"];
        for (NSUInteger i = 0; i < [numbers count]; i++) {
            [_console showMessage:[NSString stringWithFormat:@"  %lu: %@", (unsigned long)i + 1,
                DAIPrintableText([[numbers objectAtIndex:i] objectForKey:@"numberWithDialCode"])]];
        }

        NSInteger choice = [[_console readLineWithPrompt:@"Which one? "] integerValue];

        if (choice < 1 || (NSUInteger)choice > [numbers count]) {
            return DAIFail(error, DAIMakeError(DAIErrorGeneral, @"No telephone number was chosen. The sign-in was stopped."));
        }
        number = [[numbers objectAtIndex:choice - 1] objectForKey:@"id"];
    }

    NSDictionary *message = [NSDictionary dictionaryWithObjectsAndKeys:
        [NSDictionary dictionaryWithObject:number forKey:@"id"], @"phoneNumber", @"sms", @"mode", nil];
    DAIReply *reply = [self replyForMethod:@"PUT" URL:[NSURL URLWithString:[kSecondFactorAddress stringByAppendingString:@"/verify/phone"]]
                               contentType:kJSONType code:nil JSON:message error:error];
    NSError *problem = reply ? ErrorInJSONReply(reply) : nil;

    if (reply == nil) {
        return nil;
    }
    if (ServiceCode(problem) == kSMSNotSentAgain1 || ServiceCode(problem) == kSMSNotSentAgain2 || IsActiveChallenge(reply, number)) {
        [_console showMessage:@"Apple did not send a new text message, but the last code can still be used."];
    } else if (problem) {
        return DAIFail(error, Explained(problem));
    }
    return number;
}

// number: where the text message went, or nil for a code from a trusted device. Returns the error, or nil for success.
- (NSError *)errorForCode:(NSString *)code number:(NSNumber *)number
{
    NSError *error = nil;
    DAIReply *reply;

    if (number) {
        NSDictionary *message = [NSDictionary dictionaryWithObjectsAndKeys:
            [NSDictionary dictionaryWithObject:code forKey:@"code"], @"securityCode",
            [NSDictionary dictionaryWithObject:number forKey:@"id"], @"phoneNumber", @"sms", @"mode", nil];

        reply = [self replyForMethod:@"POST" URL:[NSURL URLWithString:[kSecondFactorAddress
            stringByAppendingString:@"/verify/phone/securitycode"]] contentType:kJSONType code:nil JSON:message error:&error];
        return reply ? ErrorInJSONReply(reply) : error;
    }

    NSURL *address = [_services addressOfService:@"validateCode" error:&error];

    reply = address ? [self replyForMethod:@"GET" URL:address contentType:kPropertyListType code:code JSON:nil error:&error] : nil;
    if (reply == nil) {
        return error;
    }

    NSDictionary *message = [DAIAppleServices dictionaryInReply:reply];

    error = message ? [DAIAppleServices errorInResponse:message] : nil;
    if (error == nil && [reply statusCode] != 200) {
        error = [DAIAppleServices errorForStatusCode:[reply statusCode]];
    }
    return error == nil && message == nil ? BadReply() : error;
}

static BOOL IsCode(NSString *text)
{
    return [text length] == 6
        && [text rangeOfCharacterFromSet:[[NSCharacterSet characterSetWithCharactersInString:@"0123456789"] invertedSet]].location == NSNotFound;
}

- (BOOL)passSecondFactorWithError:(NSError **)error
{
    BOOL trustedDevice = [_missingStep isEqual:@"trustedDeviceSecondaryAuth"];
    NSNumber *number = nil;

    if (trustedDevice) {
        if (!_codeWasSent) {
            NSURL *address = [_services addressOfService:@"trustedDeviceSecondaryAuth" error:error];
            DAIReply *reply = address ? [self replyForMethod:@"GET" URL:address contentType:kPropertyListType code:nil JSON:nil
                                                       error:error] : nil;

            if (reply == nil) {
                return NO;
            }
            if ([reply statusCode] < 200 || [reply statusCode] > 299) {
                DAIFail(error, [DAIAppleServices errorForStatusCode:[reply statusCode]]);
                return NO;
            }
        }
        [_console showMessage:@"Apple shows a code on the devices that are signed in with this Apple ID."];
    } else if ([_missingStep isEqual:@"secondaryAuth"]) {
        number = [self sendTextMessageWithError:error];
        if (number == nil) {
            return NO;
        }
    } else {
        DAIFail(error, DAIMakeError(DAIErrorService, @"Apple wants a step that darling-appleid does not know (%@). Sign in at "
            @"https://account.apple.com and see what it asks for.", DAIPrintableText(_missingStep)));
        return NO;
    }

    for (int wrong = 0; wrong < kMaximumWrongCodes;) {
        NSString *answer = [_console readLineWithPrompt:number ? @"Code from the text message: "
            : @"Code (or \"sms\" to get one as a text message): "];

        answer = [answer stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
        if ([answer length] == 0) {
            DAIFail(error, DAIMakeError(DAIErrorGeneral, @"No code was entered. The sign-in was stopped."));
            return NO;
        }
        if (number == nil && [answer caseInsensitiveCompare:@"sms"] == NSOrderedSame) {
            number = [self sendTextMessageWithError:error];
            if (number == nil) {
                return NO;
            }
            continue;
        }
        if (!IsCode(answer)) {
            [_console showMessage:@"A code has six digits."];
            continue;
        }

        NSError *problem = [self errorForCode:answer number:number];

        if (problem == nil) {
            return YES;
        }
        if (ServiceCode(problem) != kWrongCode) {
            DAIFail(error, Explained(problem));
            return NO;
        }
        [_console showMessage:@"The code is wrong."];
        wrong++;
    }
    DAIFail(error, DAIMakeError(DAIErrorService, @"The code was wrong %d times. The sign-in was stopped.", kMaximumWrongCodes));
    return NO;
}

#pragma mark Token

- (NSDictionary *)applicationTokenWithError:(NSError **)error
{
    if ([_applicationKey length] != 32 || _sessionCookie == nil) {
        return DAIFail(error, BadReply());
    }

    DAISecret *checksum = DAIAuthenticationCode(_applicationKey, [NSArray arrayWithObjects:@"apptokens", _alternateDSID, kApplication, nil]);
    NSError *problem = nil;
    NSDictionary *response = [self responseForRequest:[NSDictionary dictionaryWithObjectsAndKeys:
        @"apptokens", @"o",
        _alternateDSID, @"u",
        [NSArray arrayWithObject:kApplication], @"app",
        _identityToken, @"t",
        _sessionCookie, @"c",
        [NSData dataWithBytes:[checksum bytes] length:[checksum length]], @"checksum", nil] error:&problem];

    if (response == nil) {
        return DAIFail(error, Explained(problem));
    }

    NSDictionary *reply = [DAIDecryptApplicationToken(_applicationKey, ValueOfClass(response, @"et", [NSData class]))
        dictionaryFromPropertyList];
    NSNumber *statusCode = ValueOfClass(reply, @"status-code", [NSNumber class]);

    if (statusCode == nil) {
        return DAIFail(error, BadReply());
    }
    if ([statusCode longLongValue] != 200) {
        return DAIFail(error, DAIMakeError(DAIErrorService, @"Apple did not provide a token for Xcode's services (status %lld).",
            [statusCode longLongValue]));
    }

    NSDictionary *details = ValueOfClass(ValueOfClass(reply, @"t", [NSDictionary class]), kApplication, [NSDictionary class]);
    NSString *token = ValueOfClass(details, @"token", [NSString class]);
    NSNumber *expiry = ValueOfClass(details, @"expiry", [NSNumber class]);
    NSNumber *duration = ValueOfClass(details, @"duration", [NSNumber class]);

    if (![DarlingAnisetteClient isHeaderValue:token] || expiry == nil || duration == nil) {
        return DAIFail(error, BadReply());
    }
    return [NSDictionary dictionaryWithObjectsAndKeys:
        _userName, @"user_name",
        _alternateDSID, @"alternate_dsid",
        kApplication, @"application",
        token, @"token",
        expiry, @"expiry",
        duration, @"duration", nil];
}

@end
