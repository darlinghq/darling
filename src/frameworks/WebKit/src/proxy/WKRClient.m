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

#import "WKRClient.h"
#import "WKRRemoteView.h"
#ifndef DARLING_WEBKIT_UIKIT
#import "WKRScript.h"
#import "WKRDownload.h"
#import "WKRCookies.h"
#endif
#include <unistd.h>

static WKRChannel *gChannel;
static NSMutableDictionary *gViews;   // NSNumber view ID -> NSValue of a WKRRemoteView, not retained
static uint32_t gNextViewID;
// A runner that cannot be started is not tried again (each try may block the main thread for the
// handshake timeout), and one that keeps dying is not restarted forever.
#define WKR_MAX_RUNNER_RESTARTS 4
static unsigned gRunnerStarts;
static BOOL gRunnerFailed;

WKRRemoteView *WKRClientViewForID(uint32_t viewID)
{
    NSValue *value = [gViews objectForKey:[NSNumber numberWithUnsignedInt:viewID]];
    return (WKRRemoteView *)[value nonretainedObjectValue];
}

static void handleMessage(WKRChannel *channel, WKRMessage *message, void *context)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    WKRRemoteView *view = message->header.viewID ? WKRClientViewForID(message->header.viewID) : nil;
    (void)context;
    if (view != nil) {
        // the owner may let go of the view while it is told something
        [[view retain] autorelease];
        [view handleMessage:message];
    } else if (message->msgID == WKR_MSG_PING) {
        uint64_t cookie = WKRReadU64(&message->body);
        WKRWriter w;
        WKRChannelBeginReply(channel, &w, message, WKR_STATUS_OK);
        WKRWriteU64(&w, cookie);
        WKRChannelSend(channel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
#ifndef DARLING_WEBKIT_UIKIT
    } else if (message->msgID == WKR_MSG_COOKIES) {
        uint32_t length = 0;
        int isNull = 0;
        const uint8_t *bytes = WKRReadBytes(&message->body, &length, &isNull);
        if (!message->body.failed && !isNull) {
            WKRCookiesApplyChanges([NSData dataWithBytes:bytes length:length]);
        }
    } else if (message->header.viewID != 0 || !WKRDownloadHandleMessage(channel, message)) {
#else
    } else {
#endif
        WKRChannelReplyStatus(channel, message, message->header.viewID ? WKR_STATUS_NO_VIEW : WKR_STATUS_UNSUPPORTED);
    }
    [pool release];
}

// The runner died. Its views are gone with it; the views here learn of it, and the next one that
// is used starts a new runner.
static void handleDisconnect(WKRChannel *channel, void *context)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSArray *values = [gViews allValues];
    NSMutableArray *views = [NSMutableArray arrayWithCapacity:[values count]];
    NSUInteger i, count = [values count];
    (void)context;
    if (channel == gChannel) {
        gChannel = NULL;
    }
    // Held on to: what an owner does when told may release other views, or load again, which
    // starts a new runner. So all views forget the old one before any owner is told.
    for (i = 0; i < count; i++) {
        [views addObject:(id)[[values objectAtIndex:i] nonretainedObjectValue]];
    }
    for (i = 0; i < count; i++) {
        [(WKRRemoteView *)[views objectAtIndex:i] runnerDidDisconnect];
    }
#ifndef DARLING_WEBKIT_UIKIT
    WKRDownloadRunnerDidDisconnect();
#endif
    for (i = 0; i < count; i++) {
        [(WKRRemoteView *)[views objectAtIndex:i] tellOwnerOfDisconnect];
    }
    WKRChannelInvalidate(channel);
    [pool release];
}

#ifndef DARLING_WEBKIT_UIKIT
static void sendCookies(BOOL everything)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSData *changes = gChannel != NULL ? WKRCookiesTakeChanges(everything) : nil;
    WKRWriter w;
    if (changes != nil) {
        WKRChannelBeginMessage(gChannel, &w, 0, 0);
        WKRWriteBytes(&w, [changes bytes], (uint32_t)[changes length]);
        WKRChannelSend(gChannel, WKR_MSG_COOKIES, &w, MACH_PORT_NULL, 0);
    }
    [pool release];
}

void WKRClientSyncCookies(void)
{
    sendCookies(NO);
}

@interface WKRCookieSender : NSObject
@end

@implementation WKRCookieSender
+ (void)send
{
    sendCookies(NO);
}
@end

static void cookiesChanged(void)
{
    if ([NSThread isMainThread]) {
        sendCookies(NO);
    } else {
        [WKRCookieSender performSelectorOnMainThread:@selector(send) withObject:nil waitUntilDone:NO];
    }
}

#else
// Catalyst cookie state belongs to the selected website data store.
void WKRClientSyncCookies(void) {}
#endif

BOOL WKRClientRunnerInstalled(void)
{
    return access(WKR_RUNNER_PATH, X_OK) == 0;
}

WKRChannel *WKRClientChannel(void)
{
    if (gChannel == NULL && !gRunnerFailed && gRunnerStarts <= WKR_MAX_RUNNER_RESTARTS) {
        gRunnerStarts++;
        gChannel = WKRChannelSpawnRunner(WKR_RUNNER_PATH, handleMessage, handleDisconnect, NULL);
        if (gChannel == NULL) {
            gRunnerFailed = YES;
#ifndef DARLING_WEBKIT_UIKIT
        } else {
            WKRCookiesObserve(cookiesChanged);
            sendCookies(YES);
#endif
        }
    }
    return gChannel;
}

WKRChannel *WKRClientCurrentChannel(void)
{
    return gChannel;
}

uint32_t WKRClientRegisterView(WKRRemoteView *view)
{
    uint32_t viewID;
    if (gViews == nil) {
        gViews = [[NSMutableDictionary alloc] init];
    }
    do {
        viewID = ++gNextViewID;
    } while (viewID == 0 || WKRClientViewForID(viewID) != nil);
    [gViews setObject:[NSValue valueWithNonretainedObject:view] forKey:[NSNumber numberWithUnsignedInt:viewID]];
    return viewID;
}

void WKRClientUnregisterView(uint32_t viewID)
{
    [gViews removeObjectForKey:[NSNumber numberWithUnsignedInt:viewID]];
#ifndef DARLING_WEBKIT_UIKIT
    WKRScriptViewWasRemoved(viewID);
#endif
}
