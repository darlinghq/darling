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

// The WebKit runner: a private helper of WebKit.framework, started by the framework's proxy slices
// (i386, ppc) for a process whose architecture the real WebKit is not built for. It hosts the web
// views of that one process and exits when the process goes away. See WKRProtocol.h.

#import <AppKit/AppKit.h>
#import "WKRHostedView.h"
#import "WKRModernHostedView.h"
#import <WebKit/WKWebsiteDataStore.h>
#import "WKRRunnerDownload.h"
#import "WKRCookies.h"
#include <stdatomic.h>
#include "WKRChannel.h"
#include <stdlib.h>
#include <string.h>

static NSMutableDictionary<NSNumber *, WKRHostedView *> *gViews;

static WKRChannel *gClient;
static atomic_bool gCookiesChanged;

void WKRRunnerSendCookies(void)
{
    if (gClient == NULL || !atomic_exchange(&gCookiesChanged, false)) {
        return;
    }
    NSData *changes = WKRCookiesTakeChanges(NO);
    if (changes != nil) {
        WKRWriter w;
        WKRChannelBeginMessage(gClient, &w, 0, 0);
        WKRWriteBytes(&w, changes.bytes, (uint32_t)changes.length);
        WKRChannelSend(gClient, WKR_MSG_COOKIES, &w, MACH_PORT_NULL, 0);
    }
}

// Many cookies can change together, so they are sent in the next turn, or before the next event.
static void cookiesChanged(void)
{
    if (!atomic_exchange(&gCookiesChanged, true)) {
        dispatch_async(dispatch_get_main_queue(), ^{ WKRRunnerSendCookies(); });
    }
}

static NSString *stringFromReader(WKRReader *r)
{
    char *utf8 = WKRReadCStringCopy(r);
    NSString *string = utf8 ? [NSString stringWithUTF8String:utf8] : nil;
    free(utf8);
    return string;
}

void WKRRunnerAddView(uint32_t viewID, WKRHostedView *view)
{
    gViews[@(viewID)] = view;
}

// Closes the views, so that WebKit writes what it keeps on disk, and quits as an application does
// (posting the termination notifications).
static void quit(void)
{
    static BOOL quitting;
    if (quitting) {
        return;
    }
    quitting = YES;
    for (WKRHostedView *view in gViews.allValues) {
        [view close];
    }
    [gViews removeAllObjects];
    [NSApp terminate:nil];
    exit(0);
}

static WKWebsiteDataStore *dataStoreForCatalyst(NSString *name, BOOL persistent)
{
    if (!name) {
        return persistent ? WKWebsiteDataStore.defaultDataStore : nil;
    }
    NSUUID *identifier = [[NSUUID alloc] initWithUUIDString:name];
    if (!identifier) {
        return nil;
    }
    if (persistent) {
        // Not @available: its runtime helper is not linked into the frameworks.
        if (![WKWebsiteDataStore respondsToSelector:@selector(dataStoreForIdentifier:)]) {
            return nil;
        }
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
        return [WKWebsiteDataStore dataStoreForIdentifier:identifier];
#pragma clang diagnostic pop
    }
    static NSMutableDictionary<NSUUID *, WKWebsiteDataStore *> *transientStores;
    if (!transientStores) {
        transientStores = [NSMutableDictionary new];
    }
    WKWebsiteDataStore *store = transientStores[identifier];
    if (!store) {
        store = [WKWebsiteDataStore nonPersistentDataStore];
        transientStores[identifier] = store;
    }
    return store;
}

static void handleViewCreate(WKRChannel *channel, WKRMessage *message)
{
    WKRReader *r = &message->body;
    uint32_t kind = WKRReadU32(r);
    double width = WKRReadF64(r);
    double height = WKRReadF64(r);
    double scale = WKRReadF64(r);
    NSString *frameName = stringFromReader(r);
    NSString *groupName = stringFromReader(r);
    NSNumber *key = @(message->header.viewID);

    if (r->failed || message->header.viewID == 0 || gViews[key] != nil) {
        WKRChannelReplyStatus(channel, message, WKR_STATUS_BAD_MESSAGE);
        return;
    }
    if (message->msgID == WKR_MSG_VIEW_CREATE_CATALYST) {
        BOOL persistent = WKRReadU32(r) != 0;
        NSString *identifier = stringFromReader(r);
        WKWebsiteDataStore *store = r->failed ? nil : dataStoreForCatalyst(identifier, persistent);
        if (!store || kind != WKR_VIEW_KIND_MODERN) {
            WKRChannelReplyStatus(channel, message, WKR_STATUS_BAD_MESSAGE);
            return;
        }
        NSMutableArray *schemes = [NSMutableArray array];
        for (uint32_t i = 0, count = WKRReadU32(r); i < count && !r->failed; i++) {
            NSString *scheme = stringFromReader(r);
            if (scheme) {
                [schemes addObject:scheme];
            }
        }
        if (r->failed) {
            WKRChannelReplyStatus(channel, message, WKR_STATUS_BAD_MESSAGE);
            return;
        }
        [WKRModernHostedView prepareWebsiteDataStore:store URLSchemes:schemes];
    }
    // The reply goes first: the view's first surface follows it.
    WKRChannelReplyStatus(channel, message, WKR_STATUS_OK);
    Class viewClass = kind == WKR_VIEW_KIND_MODERN ? [WKRModernHostedView class] : [WKRHostedView class];
    gViews[key] = [[viewClass alloc] initWithChannel:channel viewID:message->header.viewID kind:kind
                                                   width:width height:height scale:scale
                                               frameName:frameName groupName:groupName];
}

static void handleMessage(WKRChannel *channel, WKRMessage *message, void *context)
{
    (void)context;
    @autoreleasepool {
        switch (message->msgID) {
        case WKR_MSG_PING: {
            uint64_t cookie = WKRReadU64(&message->body);
            WKRWriter w;
            WKRChannelBeginReply(channel, &w, message, message->body.failed ? WKR_STATUS_BAD_MESSAGE : WKR_STATUS_OK);
            WKRWriteU64(&w, cookie);
            WKRChannelSend(channel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
            return;
        }
        case WKR_MSG_COOKIES: {
            uint32_t length = 0;
            int isNull = 0;
            const uint8_t *bytes = WKRReadBytes(&message->body, &length, &isNull);
            if (!message->body.failed && !isNull) {
                WKRRunnerSendCookies();
                WKRCookiesApplyChanges([NSData dataWithBytes:bytes length:length]);
            }
            return;
        }
        case WKR_MSG_GOODBYE:
            quit();
            return;
        case WKR_MSG_VIEW_CREATE:
        case WKR_MSG_VIEW_CREATE_CATALYST:
            handleViewCreate(channel, message);
            return;
        case WKR_MSG_VIEW_DESTROY: {
            NSNumber *key = @(message->header.viewID);
            [gViews[key] close];
            [gViews removeObjectForKey:key];
            WKRChannelReplyStatus(channel, message, WKR_STATUS_OK);
            return;
        }
        default:
            break;
        }

        WKRHostedView *view = message->header.viewID ? gViews[@(message->header.viewID)] : nil;
        if (message->header.viewID == 0 && WKRRunnerHandleDownloadMessage(channel, message)) {
            return;
        }
        if (view == nil) {
            WKRChannelReplyStatus(channel, message,
                message->header.viewID ? WKR_STATUS_NO_VIEW : WKR_STATUS_UNSUPPORTED);
            return;
        }
        [view handleMessage:message];
    }
}

// The client is gone, so is everything it had here.
static void handleDisconnect(WKRChannel *channel, void *context)
{
    (void)channel;
    (void)context;
    @autoreleasepool {
        quit();
    }
}

int main(int argc, const char *argv[])
{
    if (argc != 3 || strcmp(argv[1], WKR_RUNNER_CHECKIN_ARG) != 0) {
        fprintf(stderr, "WebKitRunner is started by WebKit.framework; it cannot be run on its own.\n");
        return 64;
    }

    @autoreleasepool {
        NSApplication *application = [NSApplication sharedApplication];
        // no Dock icon, no menu bar: the client presents everything
        [application setActivationPolicy:NSApplicationActivationPolicyProhibited];

        gViews = [NSMutableDictionary new];
        WKRChannel *channel = WKRChannelConnectToClient(argv[2], handleMessage, handleDisconnect, NULL);
        if (channel == NULL) {
            return 1;
        }
        gClient = channel;
        WKRCookiesObserve(cookiesChanged);
        [application run];
    }
    return 0;
}
