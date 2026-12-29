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

#import "WKRLegacyDelegates.h"
#import <WebKit/WebIconDatabase.h>
#import <WebKit/WebUIDelegate.h>
#import <objc/message.h>
#import "WKRClient.h"
#import "WKRLegacyCoding.h"

#define WKR_SYNC_TIMEOUT_MS 10000u
// a long document is laid out and drawn whole
#define WKR_PDF_TIMEOUT_MS 120000u

@implementation WKRRemoteView (WKRLegacyLoading)

- (NSData *)legacyArchive:(uint32_t)kind ofFrame:(uint32_t)frameID {
    WKRChannel *channel = [self viewID] ? WKRClientCurrentChannel() : NULL;
    WKRWriter w;
    WKRMessage reply;
    uint32_t serial, length = 0;
    int isNull = 0;
    const uint8_t *bytes;
    NSData *data = nil;
    if (channel == NULL) {
        return nil;
    }
    serial = WKRChannelBeginMessage(channel, &w, [self viewID], WKR_FLAG_WANTS_REPLY);
    WKRWriteU32(&w, frameID);
    WKRWriteU32(&w, kind);
    if (WKRChannelSendSync(channel, WKR_MSG_LEGACY_GET_ARCHIVE, &w, MACH_PORT_NULL, 0, serial, WKR_SYNC_TIMEOUT_MS, &reply) == 0) {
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

- (NSData *)legacyPDF:(uint32_t)kind rect:(NSRect)rect ofFrame:(uint32_t)frameID documentSize:(NSSize *)size {
    WKRChannel *channel = [self viewID] ? WKRClientCurrentChannel() : NULL;
    WKRWriter w;
    WKRMessage reply;
    uint32_t serial, length = 0;
    int isNull = 0;
    const uint8_t *bytes;
    NSData *data = nil;
    if (channel == NULL) {
        return nil;
    }
    serial = WKRChannelBeginMessage(channel, &w, [self viewID], WKR_FLAG_WANTS_REPLY);
    WKRWriteU32(&w, frameID);
    WKRWriteU32(&w, kind);
    WKRWriteRect(&w, rect.origin.x, rect.origin.y, rect.size.width, rect.size.height);
    if (WKRChannelSendSync(channel, WKR_MSG_LEGACY_GET_PDF, &w, MACH_PORT_NULL, 0, serial, WKR_PDF_TIMEOUT_MS, &reply) == 0) {
        if (WKRReadI32(&reply.body) == WKR_STATUS_OK) {
            double width = WKRReadF64(&reply.body);
            double height = WKRReadF64(&reply.body);
            bytes = WKRReadBytes(&reply.body, &length, &isNull);
            if (!reply.body.failed) {
                if (size != NULL) {
                    *size = NSMakeSize(width, height);
                }
                if (!isNull) {
                    data = [NSData dataWithBytes:bytes length:length];
                }
            }
        }
        WKRMessageDispose(&reply);
    }
    return data;
}

- (void)legacySendArchive:(NSData *)data action:(uint32_t)action toFrame:(uint32_t)frameID {
    WKRChannel *channel = [self viewID] ? WKRClientCurrentChannel() : NULL;
    WKRWriter w;
    if (channel == NULL || [data length] >= WKR_BODY_MAX - 1024) {
        return;
    }
    WKRChannelBeginMessage(channel, &w, [self viewID], 0);
    WKRWriteU32(&w, frameID);
    WKRWriteU32(&w, action);
    WKRWriteBytes(&w, [data bytes], (uint32_t)[data length]);
    WKRChannelSend(channel, WKR_MSG_LEGACY_SEND_ARCHIVE, &w, MACH_PORT_NULL, 0);
}

@end

// What a UI delegate answers with the files chosen. Only the first answer counts.
@interface WKROpenPanelListener : NSObject <WebOpenPanelResultListener> {
@public
    WKRRemoteView *remote;
    uint32_t viewID;
    uint32_t panelID;
    BOOL answered;
}
@end

@implementation WKROpenPanelListener
- (void)dealloc {
    [remote release];
    [super dealloc];
}

- (void)chooseFilenames:(NSArray *)fileNames {
    WKRChannel *channel = WKRClientCurrentChannel();
    WKRWriter w;
    NSUInteger i, count = [fileNames count];
    // a view of a runner that died has another ID or none
    if (answered || channel == NULL || [remote viewID] != viewID) {
        return;
    }
    answered = YES;
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteU32(&w, panelID);
    WKRWriteU32(&w, (uint32_t)count);
    for (i = 0; i < count; i++) {
        WKRWriteString(&w, [fileNames objectAtIndex:i]);
    }
    WKRChannelSend(channel, WKR_MSG_LEGACY_OPEN_PANEL_RESULT, &w, MACH_PORT_NULL, 0);
}

- (void)chooseFilename:(NSString *)fileName {
    [self chooseFilenames:(fileName != nil ? [NSArray arrayWithObject:fileName] : nil)];
}

- (void)cancel {
    [self chooseFilenames:nil];
}
@end

// WKRLegacyDelegates.m
@interface WebViewPrivate (WKRLegacyFrames)
- (WebFrame *)_readFrame:(WKRReader *)r;
@end

@implementation WebViewPrivate (WKRLegacyLoading)

- (BOOL)_wantsOpenPanel {
    return [UIDelegate respondsToSelector:@selector(webView:runOpenPanelForFileButtonWithResultListener:allowMultipleFiles:)]
        || [UIDelegate respondsToSelector:@selector(webView:runOpenPanelForFileButtonWithResultListener:)];
}

- (void)_handleOpenPanel:(WKRMessage *)message {
    WKRReader *r = &message->body;
    uint32_t panelID = WKRReadU32(r);
    BOOL multiple = WKRReadU32(r) != 0;
    SEL withFlag = @selector(webView:runOpenPanelForFileButtonWithResultListener:allowMultipleFiles:);
    SEL plain = @selector(webView:runOpenPanelForFileButtonWithResultListener:);
    WKROpenPanelListener *listener;
    if (r->failed) {
        return;
    }
    listener = [[WKROpenPanelListener alloc] init];
    listener->remote = [remote retain];
    listener->viewID = message->header.viewID;
    listener->panelID = panelID;
    if ([UIDelegate respondsToSelector:withFlag]) {
        ((void (*)(id, SEL, id, id, BOOL))objc_msgSend)(UIDelegate, withFlag, webView, listener, multiple);
    } else if ([UIDelegate respondsToSelector:plain]) {
        ((void (*)(id, SEL, id, id))objc_msgSend)(UIDelegate, plain, webView, listener);
    } else {
        [listener cancel];
    }
    [listener release];
}

- (void)_setMainFrameIcon:(NSImage *)icon {
    if (icon == mainFrameIcon) {
        return;
    }
    [webView willChangeValueForKey:@"mainFrameIcon"];
    [mainFrameIcon release];
    mainFrameIcon = [icon retain];
    [self _tellDelegate:@selector(webView:didReceiveIcon:forFrame:) object:icon object:[webView mainFrame]];
    [webView didChangeValueForKey:@"mainFrameIcon"];
}

- (void)_handleIcon:(WKRReader *)r {
    NSString *pageURL = WKRReadString(r);
    NSString *iconURL = WKRReadString(r);
    uint32_t length = 0;
    int isNull = 0;
    const uint8_t *bytes = WKRReadBytes(r, &length, &isNull);
    NSImage *icon;
    if (r->failed || isNull) {
        return;
    }
    icon = [[[NSImage alloc] initWithData:[NSData dataWithBytes:bytes length:length]] autorelease];
    if (icon == nil) {
        return;
    }
    [[WebIconDatabase sharedIconDatabase] _setIcon:icon iconURL:iconURL forURL:pageURL];
    [self _setMainFrameIcon:icon];
}

- (BOOL)_handleLoadingMessage:(WKRMessage *)message {
    switch (message->msgID) {
    case WKR_MSG_LEGACY_OPEN_PANEL:
        [self _handleOpenPanel:message];
        return YES;
    case WKR_MSG_LEGACY_PRINT_FRAME: {
        SEL print = @selector(webView:printFrameView:);
        WebFrame *frame = [self _readFrame:&message->body];
        if (frame != nil && [UIDelegate respondsToSelector:print]) {
            ((void (*)(id, SEL, id, id))objc_msgSend)(UIDelegate, print, webView, [frame frameView]);
        }
        return YES;
    }
    case WKR_MSG_LEGACY_ICON:
        [self _handleIcon:&message->body];
        return YES;
    default:
        return NO;
    }
}

@end
