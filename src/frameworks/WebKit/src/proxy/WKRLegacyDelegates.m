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
#import <WebKit/WebPolicyDelegate.h>
#import <objc/message.h>
#import "WKRClient.h"
#import "WKRLegacyCoding.h"
#include <stdlib.h>

#define WKR_SYNC_TIMEOUT_MS 10000u

@interface NSObject (WKRLegacyPreferences)
- (NSDictionary *)_wkr_settings;
@end

@implementation WKRRemoteView (WKRLegacy)

// The channel, if the view exists in a runner, with a message begun in w.
- (WKRChannel *)_legacyBegin:(WKRWriter *)w flags:(uint32_t)flags serial:(uint32_t *)serial {
    WKRChannel *channel = [self viewID] ? WKRClientCurrentChannel() : NULL;
    uint32_t s;
    if (channel != NULL) {
        s = WKRChannelBeginMessage(channel, w, [self viewID], flags);
        if (serial != NULL) {
            *serial = s;
        }
    }
    return channel;
}

- (void)legacyLoadRequest:(NSURLRequest *)request inFrame:(uint32_t)frameID {
    WKRWriter w;
    WKRChannel *channel;
    WKRClientSyncCookies();
    channel = [self _legacyBegin:&w flags:0 serial:NULL];
    if (channel != NULL) {
        WKRWriteU32(&w, frameID);
        WKRWriteRequest(&w, request, YES);
        WKRChannelSend(channel, WKR_MSG_LEGACY_FRAME_LOAD_REQUEST, &w, MACH_PORT_NULL, 0);
    }
}

- (void)legacyLoadData:(NSData *)data MIMEType:(NSString *)MIMEType encodingName:(NSString *)encodingName
               baseURL:(NSURL *)baseURL inFrame:(uint32_t)frameID {
    WKRWriter w;
    WKRChannel *channel;
    WKRClientSyncCookies();
    channel = [self _legacyBegin:&w flags:0 serial:NULL];
    if (channel != NULL) {
        WKRWriteU32(&w, frameID);
        WKRWriteBytes(&w, data ? [data bytes] : "", data ? (uint32_t)[data length] : 0);
        WKRWriteString(&w, MIMEType);
        WKRWriteString(&w, encodingName);
        WKRWriteString(&w, [baseURL absoluteString]);
        WKRChannelSend(channel, WKR_MSG_LEGACY_FRAME_LOAD_DATA, &w, MACH_PORT_NULL, 0);
    }
}

- (void)legacyPerformAction:(uint32_t)action inFrame:(uint32_t)frameID {
    WKRWriter w;
    WKRChannel *channel = [self _legacyBegin:&w flags:0 serial:NULL];
    if (channel != NULL) {
        WKRWriteU32(&w, frameID);
        WKRWriteU32(&w, action);
        WKRChannelSend(channel, WKR_MSG_LEGACY_FRAME_ACTION, &w, MACH_PORT_NULL, 0);
    }
}

// Returns once the runner took up the view.
- (BOOL)legacyAttach {
    WKRWriter w;
    WKRMessage reply;
    uint32_t serial = 0;
    BOOL ok = NO;
    WKRChannel *channel = [self _legacyBegin:&w flags:WKR_FLAG_WANTS_REPLY serial:&serial];
    if (channel != NULL
        && WKRChannelSendSync(channel, WKR_MSG_LEGACY_ATTACH, &w, MACH_PORT_NULL, 0, serial, WKR_SYNC_TIMEOUT_MS, &reply) == 0) {
        ok = WKRReadI32(&reply.body) == WKR_STATUS_OK;
        WKRMessageDispose(&reply);
    }
    return ok;
}

- (NSData *)legacyDataOfFrame:(uint32_t)frameID {
    WKRWriter w;
    WKRMessage reply;
    uint32_t serial = 0;
    NSData *data = nil;
    WKRChannel *channel = [self _legacyBegin:&w flags:WKR_FLAG_WANTS_REPLY serial:&serial];
    if (channel == NULL) {
        return nil;
    }
    WKRWriteU32(&w, frameID);
    if (WKRChannelSendSync(channel, WKR_MSG_LEGACY_GET_DATA, &w, MACH_PORT_NULL, 0, serial, WKR_SYNC_TIMEOUT_MS, &reply) == 0) {
        if (WKRReadI32(&reply.body) == WKR_STATUS_OK) {
            uint32_t length = 0;
            int isNull = 0;
            const uint8_t *bytes = WKRReadBytes(&reply.body, &length, &isNull);
            if (!reply.body.failed && !isNull) {
                data = [NSData dataWithBytes:bytes length:length];
            }
        }
        WKRMessageDispose(&reply);
    }
    return data;
}

- (NSString *)legacyUserAgentForURL:(NSURL *)URL {
    WKRWriter w;
    WKRMessage reply;
    uint32_t serial = 0;
    NSString *agent = nil;
    WKRChannel *channel = [self _legacyBegin:&w flags:WKR_FLAG_WANTS_REPLY serial:&serial];
    if (channel == NULL) {
        return @"";
    }
    WKRWriteString(&w, [URL absoluteString]);
    if (WKRChannelSendSync(channel, WKR_MSG_LEGACY_USER_AGENT, &w, MACH_PORT_NULL, 0, serial, WKR_SYNC_TIMEOUT_MS, &reply) == 0) {
        if (WKRReadI32(&reply.body) == WKR_STATUS_OK) {
            agent = WKRReadString(&reply.body);
        }
        WKRMessageDispose(&reply);
    }
    return agent ? agent : @"";
}

@end

// The listener a policy delegate answers, at once or later.
@interface WKRPolicyListener : NSObject {
@public
    WKRRemoteView *remote;
    uint32_t viewID;
    uint32_t decisionID;
    uint32_t decision;
    BOOL asking;             // the question is not answered yet: the reply carries the decision
}
@end

@implementation WKRPolicyListener
- (void)dealloc {
    [remote release];
    [super dealloc];
}

- (void)_decide:(uint32_t)value {
    WKRChannel *channel;
    WKRWriter w;
    if (decision != WKR_DECISION_PENDING) {
        return;
    }
    decision = value;
    // a view of a runner that died has another ID or none
    if (asking || [remote viewID] != viewID) {
        return;
    }
    channel = WKRClientCurrentChannel();
    if (channel == NULL) {
        return;
    }
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteU32(&w, decisionID);
    WKRWriteU32(&w, value);
    WKRChannelSend(channel, WKR_MSG_LEGACY_POLICY_DECIDED, &w, MACH_PORT_NULL, 0);
}

- (void)use { [self _decide:WKR_DECISION_USE]; }
- (void)ignore { [self _decide:WKR_DECISION_IGNORE]; }
- (void)download { [self _decide:WKR_DECISION_DOWNLOAD]; }
@end

static void sendReply(WKRMessage *message, WKRWriter *w) {
    WKRChannel *channel = WKRClientCurrentChannel();
    (void)message;
    if (channel != NULL) {
        WKRChannelSend(channel, WKR_MSG_REPLY, w, MACH_PORT_NULL, 0);
    } else {
        WKRWriterFree(w);
    }
}

static BOOL beginReply(WKRMessage *message, WKRWriter *w) {
    WKRChannel *channel = WKRClientCurrentChannel();
    if (channel == NULL || !(message->header.flags & WKR_FLAG_WANTS_REPLY)) {
        return NO;
    }
    WKRChannelBeginReply(channel, w, message, WKR_STATUS_OK);
    return YES;
}

@implementation WebViewPrivate (WKRLegacy)

- (uint32_t)_delegateMask {
    uint32_t mask = 0;
    if ([policyDelegate respondsToSelector:@selector(webView:decidePolicyForNavigationAction:request:frame:decisionListener:)]) {
        mask |= WKR_DELEGATE_NAVIGATION_POLICY;
    }
    if ([policyDelegate respondsToSelector:@selector(webView:decidePolicyForNewWindowAction:request:newFrameName:decisionListener:)]) {
        mask |= WKR_DELEGATE_NEW_WINDOW_POLICY;
    }
    if ([policyDelegate respondsToSelector:@selector(webView:decidePolicyForMIMEType:request:frame:decisionListener:)]) {
        mask |= WKR_DELEGATE_MIME_POLICY;
    }
    if ([UIDelegate respondsToSelector:@selector(webView:runJavaScriptAlertPanelWithMessage:initiatedByFrame:)]
        || [UIDelegate respondsToSelector:@selector(webView:runJavaScriptAlertPanelWithMessage:)]) {
        mask |= WKR_DELEGATE_ALERT;
    }
    if ([UIDelegate respondsToSelector:@selector(webView:runJavaScriptConfirmPanelWithMessage:initiatedByFrame:)]
        || [UIDelegate respondsToSelector:@selector(webView:runJavaScriptConfirmPanelWithMessage:)]) {
        mask |= WKR_DELEGATE_CONFIRM;
    }
    if ([UIDelegate respondsToSelector:@selector(webView:runJavaScriptTextInputPanelWithPrompt:defaultText:initiatedByFrame:)]
        || [UIDelegate respondsToSelector:@selector(webView:runJavaScriptTextInputPanelWithPrompt:defaultText:)]) {
        mask |= WKR_DELEGATE_PROMPT;
    }
    if ([UIDelegate respondsToSelector:@selector(webView:createWebViewWithRequest:)]) {
        mask |= WKR_DELEGATE_CREATE_VIEW;
    }
    if ([resourceLoadDelegate respondsToSelector:@selector(webView:resource:willSendRequest:redirectResponse:fromDataSource:)]) {
        mask |= WKR_DELEGATE_WILL_SEND;
    }
    if (resourceLoadDelegate != nil) {
        mask |= WKR_DELEGATE_RESOURCES;
    }
    if ([self _wantsOpenPanel]) {
        mask |= WKR_DELEGATE_OPEN_PANEL;
    }
    if ([UIDelegate respondsToSelector:@selector(webView:printFrameView:)]) {
        mask |= WKR_DELEGATE_PRINT;
    }
    return mask;
}

- (void)_syncSettings {
    WKRWriter w;
    WKRChannel *channel;
    uint32_t viewID = [remote viewID];
    NSDictionary *settings;
    NSArray *keys;
    NSUInteger i, count;

    if (viewID == 0 || (channel = WKRClientCurrentChannel()) == NULL) {
        return;
    }
    settings = [[webView preferences] _wkr_settings];
    keys = [settings allKeys];
    count = [keys count];

    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteString(&w, [[NSBundle mainBundle] bundleIdentifier]);
    WKRWriteU32(&w, [self _delegateMask]);
    WKRWriteF64(&w, textSizeMultiplier);
    WKRWriteU32(&w, editable ? 1 : 0);
    WKRWriteString(&w, customUserAgent);
    WKRWriteString(&w, applicationNameForUserAgent);
    WKRWriteString(&w, customTextEncodingName);
    WKRWriteU32(&w, (uint32_t)count);
    for (i = 0; i < count; i++) {
        NSString *key = [keys objectAtIndex:i];
        id value = [settings objectForKey:key];
        WKRWriteString(&w, key);
        if ([value isKindOfClass:[NSNumber class]]) {
            WKRWriteU32(&w, WKR_SETTING_NUMBER);
            WKRWriteI64(&w, [value longLongValue]);
        } else {
            WKRWriteU32(&w, WKR_SETTING_STRING);
            WKRWriteString(&w, [value description]);
        }
    }
    WKRChannelSend(channel, WKR_MSG_LEGACY_SETTINGS, &w, MACH_PORT_NULL, 0);
}

- (uint32_t)_prepareRemoteView {
    uint32_t viewID = [remote ensureViewID];
    if (viewID != 0 && viewID != syncedViewID) {
        syncedViewID = viewID;
        [self _syncSettings];
    }
    return viewID;
}

- (void)_preferencesChanged:(NSNotification *)notification {
    if ([notification object] == [webView preferences]) {
        [self _syncSettings];
    }
}

#pragma mark - Frames

// The frame of a frame ref, made if this is the first news of it.
- (WebFrame *)_frameForRef:(const WKRFrameRef *)ref {
    NSNumber *key = [NSNumber numberWithUnsignedInt:ref->frameID];
    NSString *name = ref->name ? [NSString stringWithUTF8String:ref->name] : nil;
    WebFrame *frame, *parent;

    if (ref->frameID == WKR_MAIN_FRAME_ID) {
        return [webView mainFrame];
    }
    frame = [frames objectForKey:key];
    if (frame == nil) {
        if (frames == nil) {
            frames = [[NSMutableDictionary alloc] init];
        }
        frame = [[WebFrame alloc] _initWithWebView:webView name:name frameID:ref->frameID];
        [frames setObject:frame forKey:key];
        [frame release];
        parent = ref->parentID == WKR_MAIN_FRAME_ID ? [webView mainFrame]
                 : [frames objectForKey:[NSNumber numberWithUnsignedInt:ref->parentID]];
        [frame _setParent:parent];
    } else {
        [frame _setName:name];
    }
    return frame;
}

- (WebFrame *)_readFrame:(WKRReader *)r {
    WKRFrameRef ref;
    WebFrame *frame = nil;
    WKRReadFrameRef(r, &ref);
    if (!r->failed) {
        frame = [self _frameForRef:&ref];
    }
    free(ref.name);
    return frame;
}

- (void)_handleFrameTree:(WKRReader *)r {
    NSMutableSet *listed = [NSMutableSet set];
    uint32_t i, count = WKRReadCount(r, 16);
    NSArray *known;
    NSUInteger j;

    for (i = 0; i < count && !r->failed; i++) {
        WebFrame *frame = [self _readFrame:r];
        (void)WKRReadString(r);
        if (frame != nil) {
            [listed addObject:[NSNumber numberWithUnsignedInt:[frame _frameID]]];
        }
    }
    if (r->failed) {
        return;
    }
    known = [frames allKeys];
    for (j = 0; j < [known count]; j++) {
        NSNumber *key = [known objectAtIndex:j];
        if (![listed containsObject:key]) {
            WebFrame *frame = [frames objectForKey:key];
            WebFrame *parent = [frame parentFrame];
            [frame retain];
            [frame _detachFromWebView];
            [frames removeObjectForKey:key];
            [parent _removeChild:frame];
            [frame release];
        }
    }
}

- (void)_handleDataSource:(WKRReader *)r {
    WebFrame *frame = [self _readFrame:r];
    uint32_t provisional = WKRReadU32(r);
    NSMutableURLRequest *request = WKRReadRequest(r);
    NSMutableURLRequest *initial = WKRReadRequest(r);
    NSURLResponse *response = WKRReadResponse(r);
    NSString *unreachable = WKRReadString(r);
    WebDataSource *source;

    if (r->failed || frame == nil || request == nil) {
        return;
    }
    if (provisional) {
        source = [frame _provisionalDataSourceCreating:request];
    } else {
        source = [frame provisionalDataSource];
        if (source == nil) {
            source = [frame dataSource];
        }
        if (source == nil) {
            source = [frame _provisionalDataSourceCreating:request];
        }
    }
    [source _setRequest:request initialRequest:initial response:response
         unreachableURL:(unreachable ? [NSURL URLWithString:unreachable] : nil)];
}

- (void)_handleFrameEvent:(WKRReader *)r {
    uint32_t event = WKRReadU32(r);
    WebFrame *frame = [self _readFrame:r];
    NSString *title = WKRReadString(r);
    NSError *error = WKRReadError(r);

    if (r->failed || frame == nil) {
        return;
    }
    switch (event) {
    case WKR_FRAME_EVENT_START:
        [self _tellDelegate:@selector(webView:didStartProvisionalLoadForFrame:) object:frame];
        break;
    case WKR_FRAME_EVENT_REDIRECT:
        [self _tellDelegate:@selector(webView:didReceiveServerRedirectForProvisionalLoadForFrame:) object:frame];
        break;
    case WKR_FRAME_EVENT_COMMIT:
        [frame _commitDataSource];
        [self _tellDelegate:@selector(webView:didCommitLoadForFrame:) object:frame];
        break;
    case WKR_FRAME_EVENT_FINISH:
        [[frame dataSource] _setLoading:NO];
        [self _tellDelegate:@selector(webView:didFinishLoadForFrame:) object:frame];
        break;
    case WKR_FRAME_EVENT_FAIL_PROVISIONAL:
        [frame _endProvisionalDataSource];
        [self _tellDelegate:@selector(webView:didFailProvisionalLoadWithError:forFrame:) object:error object:frame];
        break;
    case WKR_FRAME_EVENT_FAIL:
        [[frame dataSource] _setLoading:NO];
        [self _tellDelegate:@selector(webView:didFailLoadWithError:forFrame:) object:error object:frame];
        break;
    case WKR_FRAME_EVENT_LOCATION:
        if ([frame parentFrame] == nil) {
            [mainFrameURL release];
            mainFrameURL = [[[[[frame dataSource] request] URL] absoluteString] copy];
        }
        [self _tellDelegate:@selector(webView:didChangeLocationWithinPageForFrame:) object:frame];
        break;
    case WKR_FRAME_EVENT_TITLE:
        [[frame dataSource] _setTitle:title];
        [self _tellDelegate:@selector(webView:didReceiveTitle:forFrame:) object:title object:frame];
        break;
    }
}

- (void)_handleHistory:(WKRReader *)r {
    uint32_t i, count = WKRReadCount(r, 24);
    uint32_t current = WKRReadU32(r);
    NSMutableArray *items = [NSMutableArray array];
    NSMutableDictionary *byID = [NSMutableDictionary dictionary];

    for (i = 0; i < count && !r->failed; i++) {
        NSNumber *itemID = [NSNumber numberWithUnsignedInt:WKRReadU32(r)];
        NSString *URL = WKRReadString(r);
        NSString *original = WKRReadString(r);
        NSString *title = WKRReadString(r);
        double time = WKRReadF64(r);
        // items the application holds stay the same objects while they are unchanged
        WebHistoryItem *item = [historyItems objectForKey:itemID];
        if (item == nil || ![[item URLString] isEqualToString:URL] || (title != nil && ![title isEqualToString:[item title]])) {
            item = [[[WebHistoryItem alloc] initWithURLString:URL title:title lastVisitedTimeInterval:time] autorelease];
            [item _setOriginalURLString:original];
        }
        [items addObject:item];
        [byID setObject:item forKey:itemID];
    }
    if (r->failed) {
        return;
    }
    [byID retain];
    [historyItems release];
    historyItems = byID;
    [[webView backForwardList] _setItems:items currentIndex:(current == 0xFFFFFFFFu ? -1 : (NSInteger)current)];
}

#pragma mark - Policy and UI

- (void)_handlePolicy:(WKRMessage *)message {
    WKRReader *r = &message->body;
    uint32_t decisionID = WKRReadU32(r);
    uint32_t kind = WKRReadU32(r);
    WebFrame *frame = [self _readFrame:r];
    NSMutableURLRequest *request = WKRReadRequest(r);
    uint32_t type = WKRReadU32(r);
    uint32_t modifiers = WKRReadU32(r);
    NSString *original = WKRReadString(r);
    NSString *link = WKRReadString(r);
    NSString *frameNameArgument = WKRReadString(r);
    NSString *MIMEType = WKRReadString(r);
    NSMutableDictionary *information = [NSMutableDictionary dictionary];
    WKRPolicyListener *listener;
    uint32_t decision;
    WKRWriter w;

    listener = [[WKRPolicyListener alloc] init];
    listener->remote = [remote retain];
    listener->viewID = message->header.viewID;
    listener->decisionID = decisionID;
    listener->asking = YES;

    [information setObject:[NSNumber numberWithInt:(int)type] forKey:WebActionNavigationTypeKey];
    [information setObject:[NSNumber numberWithUnsignedInt:modifiers] forKey:WebActionModifierFlagsKey];
    if (original != nil && [NSURL URLWithString:original] != nil) {
        [information setObject:[NSURL URLWithString:original] forKey:WebActionOriginalURLKey];
    }
    if (link != nil && [NSURL URLWithString:link] != nil) {
        [information setObject:[NSDictionary dictionaryWithObject:[NSURL URLWithString:link] forKey:WebElementLinkURLKey]
                        forKey:WebActionElementKey];
    }

    if (r->failed || request == nil) {
        [listener use];
    } else if (kind == WKR_POLICY_NAVIGATION
               && [policyDelegate respondsToSelector:@selector(webView:decidePolicyForNavigationAction:request:frame:decisionListener:)]) {
        ((void (*)(id, SEL, id, id, id, id, id))objc_msgSend)(policyDelegate,
            @selector(webView:decidePolicyForNavigationAction:request:frame:decisionListener:),
            webView, information, request, frame, listener);
    } else if (kind == WKR_POLICY_NEW_WINDOW
               && [policyDelegate respondsToSelector:@selector(webView:decidePolicyForNewWindowAction:request:newFrameName:decisionListener:)]) {
        ((void (*)(id, SEL, id, id, id, id, id))objc_msgSend)(policyDelegate,
            @selector(webView:decidePolicyForNewWindowAction:request:newFrameName:decisionListener:),
            webView, information, request, frameNameArgument, listener);
    } else if (kind == WKR_POLICY_MIME_TYPE
               && [policyDelegate respondsToSelector:@selector(webView:decidePolicyForMIMEType:request:frame:decisionListener:)]) {
        ((void (*)(id, SEL, id, id, id, id, id))objc_msgSend)(policyDelegate,
            @selector(webView:decidePolicyForMIMEType:request:frame:decisionListener:),
            webView, MIMEType, request, frame, listener);
    } else {
        [listener use];
    }

    decision = listener->decision;
    listener->asking = NO;
    if (beginReply(message, &w)) {
        WKRWriteU32(&w, decision);
        sendReply(message, &w);
    }
    [listener release];
}

- (void)_handlePanel:(WKRMessage *)message {
    WKRReader *r = &message->body;
    uint32_t panel = WKRReadU32(r);
    WebFrame *frame = [self _readFrame:r];
    NSString *text = WKRReadString(r);
    NSString *defaultText = WKRReadString(r);
    NSString *answer = nil;
    BOOL confirmed = NO;
    WKRWriter w;
    SEL with, without;

    if (!r->failed && panel == WKR_PANEL_ALERT) {
        with = @selector(webView:runJavaScriptAlertPanelWithMessage:initiatedByFrame:);
        without = @selector(webView:runJavaScriptAlertPanelWithMessage:);
        if ([UIDelegate respondsToSelector:with]) {
            ((void (*)(id, SEL, id, id, id))objc_msgSend)(UIDelegate, with, webView, text, frame);
        } else if ([UIDelegate respondsToSelector:without]) {
            ((void (*)(id, SEL, id, id))objc_msgSend)(UIDelegate, without, webView, text);
        }
    } else if (!r->failed && panel == WKR_PANEL_CONFIRM) {
        with = @selector(webView:runJavaScriptConfirmPanelWithMessage:initiatedByFrame:);
        without = @selector(webView:runJavaScriptConfirmPanelWithMessage:);
        if ([UIDelegate respondsToSelector:with]) {
            confirmed = ((BOOL (*)(id, SEL, id, id, id))objc_msgSend)(UIDelegate, with, webView, text, frame);
        } else if ([UIDelegate respondsToSelector:without]) {
            confirmed = ((BOOL (*)(id, SEL, id, id))objc_msgSend)(UIDelegate, without, webView, text);
        }
    } else if (!r->failed && panel == WKR_PANEL_PROMPT) {
        with = @selector(webView:runJavaScriptTextInputPanelWithPrompt:defaultText:initiatedByFrame:);
        without = @selector(webView:runJavaScriptTextInputPanelWithPrompt:defaultText:);
        if ([UIDelegate respondsToSelector:with]) {
            answer = ((id (*)(id, SEL, id, id, id, id))objc_msgSend)(UIDelegate, with, webView, text, defaultText, frame);
        } else if ([UIDelegate respondsToSelector:without]) {
            answer = ((id (*)(id, SEL, id, id, id))objc_msgSend)(UIDelegate, without, webView, text, defaultText);
        }
        confirmed = answer != nil;
    }
    if (beginReply(message, &w)) {
        WKRWriteU32(&w, confirmed ? 1 : 0);
        WKRWriteString(&w, answer);
        sendReply(message, &w);
    }
}

- (void)_handleCreateView:(WKRMessage *)message {
    NSMutableURLRequest *request = WKRReadRequest(&message->body);
    uint32_t newViewID = 0;
    WKRWriter w;

    if ([UIDelegate respondsToSelector:@selector(webView:createWebViewWithRequest:)]) {
        id created = ((id (*)(id, SEL, id, id))objc_msgSend)(UIDelegate, @selector(webView:createWebViewWithRequest:),
                                                             webView, request);
        if ([created isKindOfClass:[WebView class]] && created != webView) {
            [(WebView *)created _remoteView];
            newViewID = [[(WebView *)created webViewState] _prepareRemoteView];
            if (newViewID != 0 && ![[(WebView *)created _remoteView] legacyAttach]) {
                newViewID = 0;
            }
        }
    }
    if (beginReply(message, &w)) {
        WKRWriteU32(&w, newViewID);
        sendReply(message, &w);
    }
}

- (void)_handleUIEvent:(WKRReader *)r {
    uint32_t event = WKRReadU32(r);
    NSString *text = WKRReadString(r);
    if (r->failed) {
        return;
    }
    if (event == WKR_UI_SHOW && [UIDelegate respondsToSelector:@selector(webViewShow:)]) {
        ((void (*)(id, SEL, id))objc_msgSend)(UIDelegate, @selector(webViewShow:), webView);
    } else if (event == WKR_UI_CLOSE && [UIDelegate respondsToSelector:@selector(webViewClose:)]) {
        ((void (*)(id, SEL, id))objc_msgSend)(UIDelegate, @selector(webViewClose:), webView);
    } else if (event == WKR_UI_STATUS && [UIDelegate respondsToSelector:@selector(webView:setStatusText:)]) {
        ((void (*)(id, SEL, id, id))objc_msgSend)(UIDelegate, @selector(webView:setStatusText:), webView, text);
    }
}

#pragma mark - Resources

// The delegate's identifier of a resource, asked for when the resource is first heard of.
- (id)_identifierOfResource:(uint32_t)resourceID request:(NSURLRequest *)request frame:(WebFrame *)frame {
    NSNumber *key = [NSNumber numberWithUnsignedInt:resourceID];
    id identifier = [resources objectForKey:key];
    if (identifier != nil) {
        return identifier;
    }
    if ([resourceLoadDelegate respondsToSelector:@selector(webView:identifierForInitialRequest:fromDataSource:)]) {
        WebDataSource *source = [frame provisionalDataSource] ? [frame provisionalDataSource] : [frame dataSource];
        identifier = ((id (*)(id, SEL, id, id, id))objc_msgSend)(resourceLoadDelegate,
            @selector(webView:identifierForInitialRequest:fromDataSource:), webView, request, source);
    }
    if (identifier == nil) {
        identifier = key;
    }
    if (resources == nil) {
        resources = [[NSMutableDictionary alloc] init];
    }
    [resources setObject:identifier forKey:key];
    return identifier;
}

- (void)_handleWillSend:(WKRMessage *)message {
    WKRReader *r = &message->body;
    uint32_t resourceID = WKRReadU32(r);
    WebFrame *frame = [self _readFrame:r];
    NSURLRequest *request = WKRReadRequest(r);
    NSURLResponse *redirect = WKRReadResponse(r);
    WKRWriter w;

    if (!r->failed && request != nil) {
        id identifier = [self _identifierOfResource:resourceID request:request frame:frame];
        if ([resourceLoadDelegate respondsToSelector:@selector(webView:resource:willSendRequest:redirectResponse:fromDataSource:)]) {
            WebDataSource *source = [frame provisionalDataSource] ? [frame provisionalDataSource] : [frame dataSource];
            request = ((id (*)(id, SEL, id, id, id, id, id))objc_msgSend)(resourceLoadDelegate,
                @selector(webView:resource:willSendRequest:redirectResponse:fromDataSource:),
                webView, identifier, request, redirect, source);
        }
    }
    if (beginReply(message, &w)) {
        WKRWriteU32(&w, request != nil ? 1 : 0);
        if (request != nil) {
            WKRWriteRequest(&w, request, YES);
        }
        sendReply(message, &w);
    }
}

- (void)_handleResourceEvent:(WKRReader *)r {
    uint32_t event = WKRReadU32(r);
    uint32_t resourceID = WKRReadU32(r);
    WebFrame *frame = [self _readFrame:r];
    NSURLResponse *response = WKRReadResponse(r);
    uint64_t length = WKRReadU64(r);
    NSError *error = WKRReadError(r);
    WebDataSource *source;
    id identifier;

    if (r->failed || resourceLoadDelegate == nil) {
        return;
    }
    identifier = [self _identifierOfResource:resourceID request:nil frame:frame];
    source = [frame provisionalDataSource] ? [frame provisionalDataSource] : [frame dataSource];
    if (event == WKR_RESOURCE_RESPONSE
        && [resourceLoadDelegate respondsToSelector:@selector(webView:resource:didReceiveResponse:fromDataSource:)]) {
        ((void (*)(id, SEL, id, id, id, id))objc_msgSend)(resourceLoadDelegate,
            @selector(webView:resource:didReceiveResponse:fromDataSource:), webView, identifier, response, source);
    } else if (event == WKR_RESOURCE_DATA
        && [resourceLoadDelegate respondsToSelector:@selector(webView:resource:didReceiveContentLength:fromDataSource:)]) {
        ((void (*)(id, SEL, id, id, NSInteger, id))objc_msgSend)(resourceLoadDelegate,
            @selector(webView:resource:didReceiveContentLength:fromDataSource:), webView, identifier, (NSInteger)length, source);
    } else if (event == WKR_RESOURCE_FINISHED) {
        if ([resourceLoadDelegate respondsToSelector:@selector(webView:resource:didFinishLoadingFromDataSource:)]) {
            ((void (*)(id, SEL, id, id, id))objc_msgSend)(resourceLoadDelegate,
                @selector(webView:resource:didFinishLoadingFromDataSource:), webView, identifier, source);
        }
    } else if (event == WKR_RESOURCE_FAILED) {
        if ([resourceLoadDelegate respondsToSelector:@selector(webView:resource:didFailLoadingWithError:fromDataSource:)]) {
            ((void (*)(id, SEL, id, id, id, id))objc_msgSend)(resourceLoadDelegate,
                @selector(webView:resource:didFailLoadingWithError:fromDataSource:), webView, identifier, error, source);
        }
    }
    if (event == WKR_RESOURCE_FINISHED || event == WKR_RESOURCE_FAILED) {
        [resources removeObjectForKey:[NSNumber numberWithUnsignedInt:resourceID]];
    }
}

#pragma mark - Messages

- (BOOL)remoteView:(WKRRemoteView *)view handleMessage:(WKRMessage *)message {
    WKRReader *r = &message->body;
    // the delegate may release the web view while it is asked
    WebView *keep = [webView retain];
    BOOL handled = YES;
    (void)view;

    switch (message->msgID) {
    case WKR_MSG_LEGACY_FRAME_TREE:
        [self _handleFrameTree:r];
        break;
    case WKR_MSG_LEGACY_DATA_SOURCE:
        [self _handleDataSource:r];
        break;
    case WKR_MSG_LEGACY_FRAME_EVENT:
        [self _handleFrameEvent:r];
        break;
    case WKR_MSG_LEGACY_HISTORY:
        [self _handleHistory:r];
        break;
    case WKR_MSG_LEGACY_POLICY:
        [self _handlePolicy:message];
        break;
    case WKR_MSG_LEGACY_PANEL:
        [self _handlePanel:message];
        break;
    case WKR_MSG_LEGACY_CREATE_VIEW:
        [self _handleCreateView:message];
        break;
    case WKR_MSG_LEGACY_UI_EVENT:
        [self _handleUIEvent:r];
        break;
    case WKR_MSG_LEGACY_WILL_SEND:
        [self _handleWillSend:message];
        break;
    case WKR_MSG_LEGACY_RESOURCE_EVENT:
        [self _handleResourceEvent:r];
        break;
    case WKR_MSG_LEGACY_PROGRESS: {
        double progress = WKRReadF64(r);
        if (!r->failed) {
            estimatedProgress = progress;
            [[NSNotificationCenter defaultCenter] postNotificationName:WebViewProgressEstimateChangedNotification object:webView];
        }
        break;
    }
    default:
        handled = [self _handleLoadingMessage:message];
        break;
    }
    [keep release];
    return handled;
}

@end
