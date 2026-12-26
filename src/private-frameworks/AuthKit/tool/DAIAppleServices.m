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

#import "DAIAppleServices.h"
#import "DAIError.h"
#import "DarlingAnisetteClient.h"

static NSString *const kListAddress = @"https://gsa.apple.com/grandslam/GsService2/lookup";
static NSString *const kPropertyListType = @"text/x-xml-plist";

static NSError *BadReply(void)
{
    return DAIMakeError(DAIErrorBadReply, @"Apple's service sent a reply that could not be understood.");
}

@implementation DAIAppleServices

- (id)initWithTransport:(id<DAITransport>)transport
      clientDescription:(NSString *)clientDescription
              userAgent:(NSString *)userAgent
{
    self = [super init];
    if (self) {
        _transport = [transport retain];
        _clientDescription = [clientDescription copy];
        _userAgent = [userAgent copy];
    }
    return self;
}

- (void)dealloc
{
    [_transport release];
    [_clientDescription release];
    [_userAgent release];
    [_addresses release];
    [super dealloc];
}

- (DAIReply *)replyForMethod:(NSString *)method
                         URL:(NSURL *)url
                 contentType:(NSString *)contentType
                     headers:(NSDictionary *)headers
                        body:(NSData *)body
                       error:(NSError **)error
{
    if (![DarlingAnisetteClient allowsMachineDataForURL:url]) {
        return DAIFail(error, DAIMakeError(DAIErrorBadReply, @"Apple's list of services contains an address that does not "
            @"belong to Apple. It is not used."));
    }

    NSMutableDictionary *fields = [NSMutableDictionary dictionaryWithObjectsAndKeys:
        contentType, @"Content-Type",
        contentType, @"Accept",
        _userAgent, @"User-Agent",
        _clientDescription, @"X-Mme-Client-Info",
        // These say what the session is wanted for: the services that Xcode uses. The service may use the version to decide
        // what it offers. The value is the one that isideload sends; whether another one works was not tried.
        @"com.apple.gs.xcode.auth", @"X-Apple-App-Info",
        @"27.0 (27A5218g)", @"X-Xcode-Version", nil];

    [fields addEntriesFromDictionary:headers];
    // A line break in a value would add header fields. The values come from the anisette server and from earlier replies.
    for (NSString *name in fields) {
        if (![DarlingAnisetteClient isHeaderValue:[fields objectForKey:name]]) {
            return DAIFail(error, DAIMakeError(DAIErrorBadReply, @"A value for the header field %@ is not valid, so the request "
                @"was not sent.", name));
        }
    }

    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:url];

    [request setHTTPMethod:method];
    [request setAllHTTPHeaderFields:fields];
    [request setHTTPBody:body];
    return [_transport replyForRequest:request error:error];
}

- (NSURL *)addressOfService:(NSString *)name error:(NSError **)error
{
    if (_addresses == nil) {
        DAIReply *reply = [self replyForMethod:@"GET" URL:[NSURL URLWithString:kListAddress] contentType:kPropertyListType
                                       headers:nil body:nil error:error];

        if (reply == nil) {
            return nil;
        }
        if ([reply statusCode] != 200) {
            return DAIFail(error, [[self class] errorForStatusCode:[reply statusCode]]);
        }

        id addresses = [[[self class] dictionaryInReply:reply] objectForKey:@"urls"];

        if (![addresses isKindOfClass:[NSDictionary class]]) {
            return DAIFail(error, BadReply());
        }
        _addresses = [addresses copy];
    }

    id address = [_addresses objectForKey:name];
    NSURL *url = [address isKindOfClass:[NSString class]] ? [NSURL URLWithString:address] : nil;

    if (url == nil) {
        return DAIFail(error, DAIMakeError(DAIErrorBadReply, @"Apple's list of services does not contain %@.", name));
    }
    return url;
}

+ (NSError *)errorForStatusCode:(NSInteger)statusCode
{
    if (statusCode == 503) {
        return DAIMakeError(DAIErrorNetwork, @"Apple's service is not available for this computer at the moment (HTTP status "
            @"503). It also answers like this after many requests in a short time. Wait a while before you try again.");
    }
    if (statusCode == 429) {
        return DAIMakeError(DAIErrorNetwork, @"Apple's service says that there were too many requests (HTTP status 429). Wait a "
            @"while before you try again.");
    }
    return DAIMakeError(DAIErrorNetwork, @"Apple's service answered with HTTP status %ld.", (long)statusCode);
}

+ (NSDictionary *)dictionaryInReply:(DAIReply *)reply
{
    id value = [[reply body] length] == 0 ? nil
        : [NSPropertyListSerialization propertyListWithData:[reply body] options:NSPropertyListImmutable format:NULL error:NULL];

    return [value isKindOfClass:[NSDictionary class]] ? value : nil;
}

+ (NSError *)errorInResponse:(NSDictionary *)response
{
    id status = [response objectForKey:@"Status"];
    NSDictionary *source = [status isKindOfClass:[NSDictionary class]] ? status : response;
    id code = [source objectForKey:@"ec"];

    if ([[source objectForKey:@"hsc"] isEqual:[NSNumber numberWithInt:434]]) {
        return DAIMakeError(DAIErrorService, @"Apple asks for the machine identity to be synchronised, which darling-appleid cannot do. "
            @"A new identity may help: darling-appleid create-identity --replace");
    }
    if (code == nil || ([code isKindOfClass:[NSNumber class]] && [code longLongValue] == 0)) {
        return nil;
    }
    if (![code isKindOfClass:[NSNumber class]]) {
        return BadReply();
    }

    NSString *text = DAIPrintableText([source objectForKey:@"em"]);
    NSString *description = [NSString stringWithFormat:@"Apple's service refused the request with error %lld%@%@", [code longLongValue],
        [text length] ? @": " : @".", text];

    return [NSError errorWithDomain:DAIErrorDomain code:DAIErrorService userInfo:[NSDictionary dictionaryWithObjectsAndKeys:
        description, NSLocalizedDescriptionKey,
        [NSNumber numberWithLongLong:[code longLongValue]], DAIServiceCodeKey, nil]];
}

- (NSDictionary *)responseForRequest:(NSDictionary *)request
                              header:(NSDictionary *)header
                                 URL:(NSURL *)url
                             headers:(NSDictionary *)headers
                               error:(NSError **)error
{
    NSDictionary *message = [NSDictionary dictionaryWithObjectsAndKeys:header, @"Header", request, @"Request", nil];
    NSData *body = [NSPropertyListSerialization dataWithPropertyList:message format:NSPropertyListXMLFormat_v1_0 options:0 error:NULL];

    if (body == nil) {
        return DAIFail(error, DAIMakeError(DAIErrorGeneral, @"A request could not be written as a property list."));
    }

    DAIReply *reply = [self replyForMethod:@"POST" URL:url contentType:kPropertyListType headers:headers body:body error:error];

    if (reply == nil) {
        return nil;
    }

    // An error code says more than the HTTP status, which can come together with it.
    id response = [[[self class] dictionaryInReply:reply] objectForKey:@"Response"];
    NSError *serviceError = [response isKindOfClass:[NSDictionary class]] ? [[self class] errorInResponse:response] : nil;

    if ([reply statusCode] != 200 && serviceError == nil) {
        return DAIFail(error, [[self class] errorForStatusCode:[reply statusCode]]);
    }
    if (serviceError) {
        return DAIFail(error, serviceError);
    }
    if (![response isKindOfClass:[NSDictionary class]]) {
        return DAIFail(error, BadReply());
    }
    return response;
}

@end
