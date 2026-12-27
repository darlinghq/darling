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

#import "WKRDownload.h"
#import <WebKit/WebDownload.h>
#import "../WebViewInternal.h"
#import "WKRClient.h"
#import "WKRLegacyCoding.h"

#define WKR_SYNC_TIMEOUT_MS 10000u

// A WebDownload whose transfer is in the runner. It is kept, with its delegate, until the download
// ends or is cancelled, as any download is.
@interface WKRRemoteDownload : WebDownload {
@public
    uint32_t downloadID;       // in the runner of this generation
    unsigned generation;
    id realDelegate;           // retained while active
    BOOL active;
    NSURLRequest *firstRequest;
    BOOL keepsFile;
}
@end

static NSMutableDictionary *gDownloads;    // NSNumber download ID -> the active WKRRemoteDownload
static unsigned gGeneration;               // changes with every runner: each numbers its downloads anew

static NSNumber *keyOf(uint32_t downloadID) {
    return [NSNumber numberWithUnsignedInt:downloadID];
}

@implementation WKRRemoteDownload

- (void)_send:(uint32_t)action path:(NSString *)path flag:(BOOL)flag {
    WKRChannel *channel = generation == gGeneration ? WKRClientCurrentChannel() : NULL;
    WKRWriter w;
    if (channel != NULL) {
        WKRChannelBeginMessage(channel, &w, 0, 0);
        WKRWriteU32(&w, downloadID);
        WKRWriteU32(&w, action);
        WKRWriteString(&w, path);
        WKRWriteU32(&w, flag ? 1 : 0);
        WKRChannelSend(channel, WKR_MSG_LEGACY_DOWNLOAD_ACTION, &w, MACH_PORT_NULL, 0);
    }
}

- (void)dealloc {
    [self _send:WKR_DOWNLOAD_ACTION_RELEASE path:nil flag:NO];
    [realDelegate release];
    [firstRequest release];
    [super dealloc];
}

// No more messages to the delegate.
- (void)_end {
    if (active) {
        active = NO;
        [realDelegate autorelease];
        realDelegate = nil;
        [[self retain] autorelease];
        [gDownloads removeObjectForKey:keyOf(downloadID)];
    }
}

- (NSURLRequest *)request {
    return [[firstRequest retain] autorelease];
}

- (void)cancel {
    if (active) {
        [self _send:WKR_DOWNLOAD_ACTION_CANCEL path:nil flag:NO];
        [self _end];
    }
}

- (void)setDestination:(NSString *)path allowOverwrite:(BOOL)allowOverwrite {
    if (active && path != nil) {
        [self _send:WKR_DOWNLOAD_ACTION_DESTINATION path:path flag:allowOverwrite];
    }
}

- (BOOL)deletesFileUponFailure {
    return !keepsFile;
}

- (void)setDeletesFileUponFailure:(BOOL)flag {
    keepsFile = !flag;
    [self _send:WKR_DOWNLOAD_ACTION_DELETES_FILE path:nil flag:flag];
}

- (NSData *)resumeData {
    WKRChannel *channel = (generation == gGeneration && !active) ? WKRClientCurrentChannel() : NULL;
    WKRWriter w;
    WKRMessage reply;
    uint32_t serial, length = 0;
    int isNull = 0;
    const uint8_t *bytes;
    NSData *data = nil;
    if (channel == NULL) {
        return nil;
    }
    serial = WKRChannelBeginMessage(channel, &w, 0, WKR_FLAG_WANTS_REPLY);
    WKRWriteU32(&w, downloadID);
    WKRWriteU32(&w, WKR_DOWNLOAD_ACTION_RESUME_DATA);
    WKRWriteString(&w, nil);
    WKRWriteU32(&w, 0);
    if (WKRChannelSendSync(channel, WKR_MSG_LEGACY_DOWNLOAD_ACTION, &w, MACH_PORT_NULL, 0, serial, WKR_SYNC_TIMEOUT_MS, &reply) == 0) {
        if (WKRReadI32(&reply.body) == WKR_STATUS_OK) {
            bytes = WKRReadBytes(&reply.body, &length, &isNull);
            if (!reply.body.failed && !isNull) {
                data = [NSData dataWithBytes:bytes length:length];
            }
        }
        WKRMessageDispose(&reply);
    }
    return data;
}

@end

static WKRRemoteDownload *newDownload(uint32_t downloadID, uint32_t viewID, NSURLRequest *request)
{
    WKRRemoteDownload *download = [[WKRRemoteDownload alloc] init];
    id owner = [WKRClientViewForID(viewID) owner];
    id delegate = [owner isKindOfClass:[WebViewPrivate class]] ? ((WebViewPrivate *)owner)->downloadDelegate : nil;
    download->downloadID = downloadID;
    download->generation = gGeneration;
    download->realDelegate = [delegate retain];
    download->active = YES;
    download->firstRequest = [request copy];
    if (gDownloads == nil) {
        gDownloads = [[NSMutableDictionary alloc] init];
    }
    [gDownloads setObject:download forKey:keyOf(downloadID)];
    return download;
}

static void handleEvent(WKRChannel *channel, WKRMessage *message)
{
    WKRReader *r = &message->body;
    uint32_t event = WKRReadU32(r);
    uint32_t downloadID = WKRReadU32(r);
    uint32_t viewID = WKRReadU32(r);
    NSURLRequest *request = WKRReadRequest(r);
    NSURLResponse *response = WKRReadResponse(r);
    uint64_t length = WKRReadU64(r);
    NSString *text = WKRReadString(r);
    NSError *error = WKRReadError(r);
    WKRRemoteDownload *download;
    id delegate;
    BOOL decode = NO;
    WKRWriter w;

    if (r->failed) {
        WKRChannelReplyStatus(channel, message, WKR_STATUS_BAD_MESSAGE);
        return;
    }
    download = [gDownloads objectForKey:keyOf(downloadID)];
    if (event == WKR_DOWNLOAD_BEGIN && download == nil) {
        download = [newDownload(downloadID, viewID, request) autorelease];
    }
    // the delegate may cancel the download, which lets go of both
    [[download retain] autorelease];
    delegate = download != nil ? [[download->realDelegate retain] autorelease] : nil;

    switch (event) {
    case WKR_DOWNLOAD_BEGIN:
        if ([delegate respondsToSelector:@selector(downloadDidBegin:)]) {
            [delegate downloadDidBegin:download];
        }
        break;
    case WKR_DOWNLOAD_WILL_SEND:
        if ([delegate respondsToSelector:@selector(download:willSendRequest:redirectResponse:)]) {
            request = [delegate download:download willSendRequest:request redirectResponse:response];
        }
        break;
    case WKR_DOWNLOAD_RESPONSE:
        if ([delegate respondsToSelector:@selector(download:didReceiveResponse:)]) {
            [delegate download:download didReceiveResponse:response];
        }
        break;
    case WKR_DOWNLOAD_SHOULD_DECODE:
        if ([delegate respondsToSelector:@selector(download:shouldDecodeSourceDataOfMIMEType:)]) {
            decode = [delegate download:download shouldDecodeSourceDataOfMIMEType:text];
        }
        break;
    case WKR_DOWNLOAD_DECIDE_DESTINATION:
        if ([delegate respondsToSelector:@selector(download:decideDestinationWithSuggestedFilename:)]) {
            [delegate download:download decideDestinationWithSuggestedFilename:text];
        }
        break;
    case WKR_DOWNLOAD_CREATED:
        if ([delegate respondsToSelector:@selector(download:didCreateDestination:)]) {
            [delegate download:download didCreateDestination:text];
        }
        break;
    case WKR_DOWNLOAD_DATA:
        if ([delegate respondsToSelector:@selector(download:didReceiveDataOfLength:)]) {
            [delegate download:download didReceiveDataOfLength:(NSUInteger)length];
        }
        break;
    case WKR_DOWNLOAD_FINISHED:
        [download _end];
        if ([delegate respondsToSelector:@selector(downloadDidFinish:)]) {
            [delegate downloadDidFinish:download];
        }
        break;
    case WKR_DOWNLOAD_FAILED:
        [download _end];
        if ([delegate respondsToSelector:@selector(download:didFailWithError:)]) {
            [delegate download:download didFailWithError:error];
        }
        break;
    default:
        break;
    }

    // the delegate may have ended the runner (or it died while the delegate was asked)
    if (!(message->header.flags & WKR_FLAG_WANTS_REPLY) || WKRClientCurrentChannel() != channel) {
        return;
    }
    WKRChannelBeginReply(channel, &w, message, WKR_STATUS_OK);
    if (event == WKR_DOWNLOAD_WILL_SEND) {
        WKRWriteU32(&w, request != nil ? 1 : 0);
        if (request != nil) {
            WKRWriteRequest(&w, request, YES);
        }
    } else if (event == WKR_DOWNLOAD_SHOULD_DECODE) {
        WKRWriteU32(&w, decode ? 1 : 0);
    }
    WKRChannelSend(channel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
}

BOOL WKRDownloadHandleMessage(WKRChannel *channel, WKRMessage *message)
{
    if (message->msgID != WKR_MSG_LEGACY_DOWNLOAD) {
        return NO;
    }
    handleEvent(channel, message);
    return YES;
}

void WKRDownloadRunnerDidDisconnect(void)
{
    NSArray *downloads = [gDownloads allValues];
    NSDictionary *information = [NSDictionary dictionaryWithObject:@"The download was interrupted because the web content process ended."
                                                            forKey:NSLocalizedDescriptionKey];
    NSError *error = [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorNetworkConnectionLost userInfo:information];
    NSMutableArray *delegates = [NSMutableArray array];
    NSUInteger i, count = [downloads count];
    // a delegate may start another runner, so all is put away before any is told
    gGeneration++;
    for (i = 0; i < count; i++) {
        WKRRemoteDownload *download = [downloads objectAtIndex:i];
        [delegates addObject:(download->realDelegate != nil ? download->realDelegate : (id)[NSNull null])];
        [download _end];
    }
    for (i = 0; i < count; i++) {
        WKRRemoteDownload *download = [downloads objectAtIndex:i];
        id delegate = [delegates objectAtIndex:i];
        if ([delegate respondsToSelector:@selector(download:didFailWithError:)]) {
            [delegate download:download didFailWithError:error];
        }
    }
}
