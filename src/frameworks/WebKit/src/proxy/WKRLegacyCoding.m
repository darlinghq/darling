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

#import "WKRLegacyCoding.h"
#include <stdlib.h>

#ifndef __has_feature
#define __has_feature(x) 0
#endif

NSString *WKRReadString(WKRReader *r)
{
    char *utf8 = WKRReadCStringCopy(r);
    NSString *string = nil;
    if (utf8 != NULL) {
        string = [NSString stringWithUTF8String:utf8];
        free(utf8);
    }
    return string;
}

void WKRWriteString(WKRWriter *w, NSString *string)
{
    WKRWriteCString(w, string ? [string UTF8String] : NULL);
}

static void writeHeaders(WKRWriter *w, NSDictionary *headers)
{
    NSArray *names = [headers allKeys];
    NSUInteger i, count = [names count];
    WKRWriteU32(w, (uint32_t)count);
    for (i = 0; i < count; i++) {
        NSString *name = [names objectAtIndex:i];
        WKRWriteString(w, name);
        WKRWriteString(w, [headers objectForKey:name]);
    }
}

static NSDictionary *readHeaders(WKRReader *r)
{
    NSMutableDictionary *headers = [NSMutableDictionary dictionary];
    uint32_t i, count = WKRReadCount(r, 8);
    for (i = 0; i < count && !r->failed; i++) {
        NSString *name = WKRReadString(r);
        NSString *value = WKRReadString(r);
        if (name != nil && value != nil) {
            [headers setObject:value forKey:name];
        }
    }
    return headers;
}

// A body stream can only be sent by reading it all; the runner loads the data.
static NSData *bodyOfRequest(NSURLRequest *request, BOOL readStream)
{
    NSData *body = [request HTTPBody];
    NSInputStream *stream = (body != nil || !readStream) ? nil : [request HTTPBodyStream];
    NSMutableData *data;
    uint8_t buffer[4096];
    NSInteger length;
    if (stream == nil) {
        return body;
    }
    data = [NSMutableData data];
    [stream open];
    while ((length = [stream read:buffer maxLength:sizeof(buffer)]) > 0 && [data length] < WKR_BODY_MAX / 2) {
        [data appendBytes:buffer length:(NSUInteger)length];
    }
    [stream close];
    return data;
}

void WKRWriteRequest(WKRWriter *w, NSURLRequest *request, BOOL readBodyStream)
{
    NSData *body = bodyOfRequest(request, readBodyStream);
    WKRWriteString(w, [[request URL] absoluteString]);
    WKRWriteString(w, [request HTTPMethod]);
    if (body != nil) {
        WKRWriteBytes(w, [body length] ? [body bytes] : "", (uint32_t)[body length]);
    } else {
        WKRWriteNullBytes(w);
    }
    writeHeaders(w, [request allHTTPHeaderFields]);
    WKRWriteU32(w, (uint32_t)[request cachePolicy]);
    WKRWriteF64(w, (double)[request timeoutInterval]);
}

NSMutableURLRequest *WKRReadRequest(WKRReader *r)
{
    NSString *URLString = WKRReadString(r);
    NSString *method = WKRReadString(r);
    uint32_t length = 0;
    int isNull = 0;
    const uint8_t *bytes = WKRReadBytes(r, &length, &isNull);
    NSDictionary *headers = readHeaders(r);
    uint32_t policy = WKRReadU32(r);
    double timeout = WKRReadF64(r);
    NSURL *URL = URLString ? [NSURL URLWithString:URLString] : nil;
    NSMutableURLRequest *request;
    if (r->failed || URL == nil) {
        return nil;
    }
    request = [NSMutableURLRequest requestWithURL:URL];
    if (method != nil) {
        [request setHTTPMethod:method];
    }
    if (!isNull) {
        [request setHTTPBody:[NSData dataWithBytes:bytes length:length]];
    }
    if ([headers count] != 0) {
        [request setAllHTTPHeaderFields:headers];
    }
    [request setCachePolicy:(NSURLRequestCachePolicy)policy];
    if (timeout > 0) {
        [request setTimeoutInterval:timeout];
    }
    return request;
}

void WKRWriteResponse(WKRWriter *w, NSURLResponse *response)
{
    BOOL http = [response isKindOfClass:[NSHTTPURLResponse class]];
    WKRWriteString(w, [[response URL] absoluteString]);
    WKRWriteString(w, [response MIMEType]);
    WKRWriteString(w, [response textEncodingName]);
    WKRWriteI64(w, response ? (int64_t)[response expectedContentLength] : -1);
    WKRWriteI32(w, http ? (int32_t)[(NSHTTPURLResponse *)response statusCode] : 0);
    writeHeaders(w, http ? [(NSHTTPURLResponse *)response allHeaderFields] : nil);
}

NSURLResponse *WKRReadResponse(WKRReader *r)
{
    NSString *URLString = WKRReadString(r);
    NSString *MIMEType = WKRReadString(r);
    NSString *encoding = WKRReadString(r);
    int64_t length = WKRReadI64(r);
    int32_t status = WKRReadI32(r);
    NSDictionary *headers = readHeaders(r);
    NSURL *URL = URLString ? [NSURL URLWithString:URLString] : nil;
    id response;
    if (r->failed || URL == nil) {
        return nil;
    }
    if (status != 0) {
        response = [NSHTTPURLResponse alloc];
        response = [response initWithURL:URL statusCode:status HTTPVersion:@"HTTP/1.1" headerFields:headers];
    } else {
        response = [NSURLResponse alloc];
        response = [response initWithURL:URL MIMEType:MIMEType expectedContentLength:(NSInteger)length textEncodingName:encoding];
    }
#if !__has_feature(objc_arc)
    [response autorelease];
#endif
    return response;
}

void WKRWriteError(WKRWriter *w, NSError *error)
{
    id failingURL = [[error userInfo] objectForKey:NSURLErrorFailingURLStringErrorKey];
    WKRWriteString(w, [error domain]);
    WKRWriteI64(w, (int64_t)[error code]);
    WKRWriteString(w, [error localizedDescription]);
    WKRWriteString(w, [failingURL isKindOfClass:[NSString class]] ? (NSString *)failingURL : nil);
}

NSError *WKRReadError(WKRReader *r)
{
    NSString *domain = WKRReadString(r);
    int64_t code = WKRReadI64(r);
    NSString *description = WKRReadString(r);
    NSString *failingURL = WKRReadString(r);
    NSMutableDictionary *userInfo = [NSMutableDictionary dictionary];
    if (r->failed || domain == nil) {
        return nil;
    }
    if (description != nil) {
        [userInfo setObject:description forKey:NSLocalizedDescriptionKey];
    }
    if (failingURL != nil) {
        [userInfo setObject:failingURL forKey:NSURLErrorFailingURLStringErrorKey];
    }
    return [NSError errorWithDomain:domain code:(NSInteger)code userInfo:userInfo];
}
