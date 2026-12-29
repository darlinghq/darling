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

#import "WKRRunnerDownload.h"
#import "WKRLegacyCoding.h"
#import <Foundation/NSURLDownload.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

// A question to the client may wait for the user (a dialog). The wait ends with the client's death.
#define WKR_ASK_TIMEOUT_MS (24u * 60u * 60u * 1000u)

// Each is kept until the client's object is gone: it can be asked for resume data after its end.
static NSMutableDictionary<NSNumber *, NSURLDownload *> *gDownloads;
static uint32_t gLastDownloadID;

@interface WKRRunnerDownloadDelegate () <NSURLDownloadDelegate>
@end

@implementation WKRRunnerDownloadDelegate {
    WKRChannel *_channel;
    uint32_t _viewID;
}

- (instancetype)initWithChannel:(WKRChannel *)channel viewID:(uint32_t)viewID
{
    if ((self = [super init])) {
        _channel = channel;
        _viewID = viewID;
    }
    return self;
}

// Sends an event; with a reply wanted, YES if there was one, which must be disposed of.
- (BOOL)_send:(uint32_t)event identifier:(uint32_t)identifier request:(NSURLRequest *)request response:(NSURLResponse *)response
       length:(uint64_t)length text:(NSString *)text error:(NSError *)error reply:(WKRMessage *)reply
{
    WKRWriter w;
    uint32_t serial = WKRChannelBeginMessage(_channel, &w, 0, reply != NULL ? WKR_FLAG_WANTS_REPLY : 0);
    WKRWriteU32(&w, event);
    WKRWriteU32(&w, identifier);
    WKRWriteU32(&w, _viewID);
    WKRWriteRequest(&w, request, NO);
    WKRWriteResponse(&w, response);
    WKRWriteU64(&w, length);
    WKRWriteString(&w, text);
    WKRWriteError(&w, error);
    if (reply == NULL) {
        WKRChannelSend(_channel, WKR_MSG_LEGACY_DOWNLOAD, &w, MACH_PORT_NULL, 0);
        return NO;
    }
    if (WKRChannelSendSync(_channel, WKR_MSG_LEGACY_DOWNLOAD, &w, MACH_PORT_NULL, 0, serial, WKR_ASK_TIMEOUT_MS, reply) != 0) {
        return NO;
    }
    if (WKRReadI32(&reply->body) != WKR_STATUS_OK) {
        WKRMessageDispose(reply);
        return NO;
    }
    return YES;
}

// WebDownload passes on some messages later than others, so whichever comes first is the beginning.
- (uint32_t)_identifierOf:(NSURLDownload *)download
{
    for (NSNumber *key in gDownloads) {
        if (gDownloads[key] == download) {
            return key.unsignedIntValue;
        }
    }
    if (gDownloads == nil) {
        gDownloads = [NSMutableDictionary new];
    }
    uint32_t identifier = ++gLastDownloadID;
    gDownloads[@(identifier)] = download;
    [self _send:WKR_DOWNLOAD_BEGIN identifier:identifier request:download.request response:nil length:0 text:nil error:nil reply:NULL];
    return identifier;
}

- (void)_send:(uint32_t)event download:(NSURLDownload *)download response:(NSURLResponse *)response length:(uint64_t)length
         text:(NSString *)text error:(NSError *)error
{
    [self _send:event identifier:[self _identifierOf:download] request:nil response:response length:length text:text error:error reply:NULL];
}

- (void)downloadDidBegin:(NSURLDownload *)download
{
    [self _identifierOf:download];
}

- (NSURLRequest *)download:(NSURLDownload *)download willSendRequest:(NSURLRequest *)request redirectResponse:(NSURLResponse *)redirectResponse
{
    WKRMessage reply;
    if ([self _send:WKR_DOWNLOAD_WILL_SEND identifier:[self _identifierOf:download] request:request response:redirectResponse
             length:0 text:nil error:nil reply:&reply]) {
        NSURLRequest *changed = WKRReadU32(&reply.body) != 0 ? WKRReadRequest(&reply.body) : nil;
        BOOL failed = reply.body.failed;
        WKRMessageDispose(&reply);
        if (!failed) {
            request = changed != nil ? WKRMergedRequest(request, changed) : nil;
        }
    }
    return request;
}

- (void)download:(NSURLDownload *)download didReceiveResponse:(NSURLResponse *)response
{
    [self _send:WKR_DOWNLOAD_RESPONSE download:download response:response length:0 text:nil error:nil];
}

- (BOOL)download:(NSURLDownload *)download shouldDecodeSourceDataOfMIMEType:(NSString *)encodingType
{
    WKRMessage reply;
    BOOL decode = NO;
    if ([self _send:WKR_DOWNLOAD_SHOULD_DECODE identifier:[self _identifierOf:download] request:nil response:nil length:0
               text:encodingType error:nil reply:&reply]) {
        decode = WKRReadU32(&reply.body) != 0;
        WKRMessageDispose(&reply);
    }
    return decode;
}

// The client's delegate sets the destination, if it does, with a message of its own.
- (void)download:(NSURLDownload *)download decideDestinationWithSuggestedFilename:(NSString *)filename
{
    WKRMessage reply;
    if ([self _send:WKR_DOWNLOAD_DECIDE_DESTINATION identifier:[self _identifierOf:download] request:nil response:nil length:0
               text:filename error:nil reply:&reply]) {
        WKRMessageDispose(&reply);
    }
}

- (void)download:(NSURLDownload *)download didCreateDestination:(NSString *)path
{
    [self _send:WKR_DOWNLOAD_CREATED download:download response:nil length:0 text:path error:nil];
}

- (void)download:(NSURLDownload *)download didReceiveDataOfLength:(NSUInteger)length
{
    [self _send:WKR_DOWNLOAD_DATA download:download response:nil length:length text:nil error:nil];
}

- (void)downloadDidFinish:(NSURLDownload *)download
{
    [self _send:WKR_DOWNLOAD_FINISHED download:download response:nil length:0 text:nil error:nil];
}

- (void)download:(NSURLDownload *)download didFailWithError:(NSError *)error
{
    [self _send:WKR_DOWNLOAD_FAILED download:download response:nil length:0 text:nil error:error];
}

@end

BOOL WKRRunnerHandleDownloadMessage(WKRChannel *channel, WKRMessage *message)
{
    WKRReader *r = &message->body;
    if (message->msgID != WKR_MSG_LEGACY_DOWNLOAD_ACTION) {
        return NO;
    }
    NSNumber *key = @(WKRReadU32(r));
    uint32_t action = WKRReadU32(r);
    NSString *path = WKRReadString(r);
    BOOL flag = WKRReadU32(r) != 0;
    NSURLDownload *download = r->failed ? nil : gDownloads[key];

    switch (action) {
    case WKR_DOWNLOAD_ACTION_CANCEL:
        [download cancel];
        break;
    case WKR_DOWNLOAD_ACTION_DESTINATION:
        if (path != nil) {
            [download setDestination:path allowOverwrite:flag];
        }
        break;
    case WKR_DOWNLOAD_ACTION_DELETES_FILE:
        download.deletesFileUponFailure = flag;
        break;
    case WKR_DOWNLOAD_ACTION_RELEASE:
        [gDownloads removeObjectForKey:key];
        break;
    case WKR_DOWNLOAD_ACTION_RESUME_DATA: {
        NSData *data = download.resumeData;
        WKRWriter w;
        WKRChannelBeginReply(channel, &w, message, WKR_STATUS_OK);
        if (data != nil) {
            WKRWriteBytes(&w, data.bytes, (uint32_t)data.length);
        } else {
            WKRWriteNullBytes(&w);
        }
        WKRChannelSend(channel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
        return YES;
    }
    default:
        break;
    }
    return YES;
}
