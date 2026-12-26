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

#import "DAITransport.h"
#import "DAIError.h"
#import "AppleRootCertificate.h"
#import <curl/curl.h>

static const long kConnectTimeout = 20;
static const long kTimeout = 60;
// The real replies are far below this size.
static const size_t kMaximumReplySize = 1024 * 1024;

@implementation DAIReply

- (id)initWithStatusCode:(NSInteger)statusCode body:(NSData *)body
{
    self = [super init];
    if (self) {
        _statusCode = statusCode;
        _body = [body copy];
    }
    return self;
}

- (void)dealloc
{
    [_body release];
    [super dealloc];
}

- (NSInteger)statusCode
{
    return _statusCode;
}

- (NSData *)body
{
    return _body;
}

@end

static size_t AppendBytes(char *bytes, size_t size, size_t count, void *context)
{
    NSMutableData *body = context;
    size_t length = size * count;

    if (length > kMaximumReplySize - [body length]) {
        return 0; // ends the transfer with CURLE_WRITE_ERROR
    }
    [body appendBytes:bytes length:length];
    return length;
}

@implementation DAICurlTransport

- (id)init
{
    return [self initWithAdditionalCertificates:[NSData dataWithBytes:kAppleRootCertificate length:strlen(kAppleRootCertificate)]];
}

- (id)initWithAdditionalCertificates:(NSData *)certificates
{
    self = [super init];
    if (self) {
        static dispatch_once_t once;

        dispatch_once(&once, ^{
            curl_global_init(CURL_GLOBAL_DEFAULT);
        });

        const char *path = curl_version_info(CURLVERSION_NOW)->cainfo;
        NSMutableData *all = path ? [NSMutableData dataWithContentsOfFile:[NSString stringWithUTF8String:path]] : nil;

        if ([all length] == 0) {
            [self release];
            return nil;
        }
        [all appendBytes:"\n" length:1];
        [all appendData:certificates];
        _certificates = [all copy];
    }
    return self;
}

- (void)dealloc
{
    [_certificates release];
    [super dealloc];
}

- (DAIReply *)replyForRequest:(NSURLRequest *)request error:(NSError **)error
{
    CURL *curl = curl_easy_init();
    struct curl_blob blob = { (void *)[_certificates bytes], [_certificates length], CURL_BLOB_NOCOPY };
    struct curl_slist *fields = curl_slist_append(NULL, "Expect:");
    NSDictionary *headers = [request allHTTPHeaderFields];
    NSMutableData *body = [NSMutableData data];
    NSData *requestBody = [request HTTPBody];
    NSString *host = [[request URL] host];
    long status = 0;

    if (curl == NULL || fields == NULL) {
        curl_slist_free_all(fields);
        curl_easy_cleanup(curl);
        return DAIFail(error, DAIMakeError(DAIErrorGeneral, @"libcurl could not be started."));
    }
    for (NSString *name in headers) {
        NSString *field = [NSString stringWithFormat:@"%@: %@", name, [headers objectForKey:name]];
        struct curl_slist *longer = curl_slist_append(fields, [field UTF8String]);

        if (longer == NULL) {
            curl_slist_free_all(fields);
            curl_easy_cleanup(curl);
            return DAIFail(error, DAIMakeError(DAIErrorGeneral, @"There is not enough memory for a request."));
        }
        fields = longer;
    }

    curl_easy_setopt(curl, CURLOPT_URL, [[[request URL] absoluteString] UTF8String]);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, kConnectTimeout);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, kTimeout);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, AppendBytes);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, body);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, fields);
    if (requestBody) {
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, [requestBody bytes]);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)[requestBody length]);
    }
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, [[request HTTPMethod] UTF8String]);

    // The settings that the safety of the connection depends on. No request is sent if libcurl does not take one of them.
    CURLcode code = curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https");

    if (code == CURLE_OK) {
        code = curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    }
    if (code == CURLE_OK) {
        code = curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    }
    if (code == CURLE_OK) {
        code = curl_easy_setopt(curl, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_2);
    }
    if (code == CURLE_OK) {
        code = curl_easy_setopt(curl, CURLOPT_CAINFO_BLOB, &blob);
    }
    if (code == CURLE_OK) {
        code = curl_easy_perform(curl);
    }
    if (code == CURLE_OK) {
        code = curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    }
    curl_easy_cleanup(curl);
    curl_slist_free_all(fields);

    switch (code) {
    case CURLE_OK:
        return [[[DAIReply alloc] initWithStatusCode:status body:body] autorelease];
    case CURLE_PEER_FAILED_VERIFICATION:
        return DAIFail(error, DAIMakeError(DAIErrorNetwork, @"The certificate of %@ is not trusted, so no request was sent. "
            @"Check the date of this computer, and whether something in the network intercepts connections.", host));
    case CURLE_WRITE_ERROR:
        return DAIFail(error, DAIMakeError(DAIErrorBadReply, @"The reply of %@ is too long.", host));
    default:
        return DAIFail(error, DAIMakeError(DAIErrorNetwork, @"The connection to %@ failed: %s.", host, curl_easy_strerror(code)));
    }
}

@end
