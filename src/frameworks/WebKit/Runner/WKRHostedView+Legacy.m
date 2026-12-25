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

#import "WKRHostedView.h"
#import "WKRLegacyCoding.h"
#import "WKRRunnerDownload.h"
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#import <objc/runtime.h>
#include <stdlib.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

// A question to the client may wait for the user (a dialog). The wait ends with the client's death.
#define WKR_ASK_TIMEOUT_MS (24u * 60u * 60u * 1000u)

// The views with a host, by view ID; the host itself lives as long as its WKRHostedView.
static NSMapTable<NSNumber *, WKRHostedView *> *gViews;
static const char kHostKey;

// What the client can have changed, applied to WebKit's own request, which keeps the rest (the
// main document URL, cookie handling, a body stream the client was not sent).
NSURLRequest *WKRMergedRequest(NSURLRequest *original, NSURLRequest *changed)
{
    NSMutableURLRequest *merged = [original mutableCopy];
    merged.URL = changed.URL;
    merged.HTTPMethod = changed.HTTPMethod;
    for (NSString *name in original.allHTTPHeaderFields) {
        [merged setValue:nil forHTTPHeaderField:name];
    }
    for (NSString *name in changed.allHTTPHeaderFields) {
        [merged setValue:changed.allHTTPHeaderFields[name] forHTTPHeaderField:name];
    }
    if (changed.HTTPBody != nil) {
        merged.HTTPBody = changed.HTTPBody;
    }
    merged.cachePolicy = changed.cachePolicy;
    merged.timeoutInterval = changed.timeoutInterval;
    return merged;
}

// The delegate of one hosted WebView. The frame load events of the main frame go on to the
// WKRHostedView, which reports them.

// SPI of WebView.
@interface WebView (WKRIconURL)
- (NSURL *)mainFrameIconURL;
@end

@interface WKRLegacyHost : NSObject <WebFrameLoadDelegate, WebUIDelegate, WebPolicyDelegate, WebResourceLoadDelegate>
- (instancetype)initWithHostedView:(WKRHostedView *)hostedView;
// NO: not a legacy message.
- (BOOL)_handleMessage:(WKRMessage *)message;
@end

@implementation WKRLegacyHost {
    __unsafe_unretained WKRHostedView *_hostedView;   // it owns this object
    uint32_t _viewID;
    __weak WebView *_webView;

    uint32_t _delegateMask;
    WebPreferences *_preferences;

    NSMapTable<WebFrame *, NSNumber *> *_frameIDs;
    uint32_t _lastFrameID;
    NSMapTable<WebHistoryItem *, NSNumber *> *_historyIDs;
    uint32_t _lastHistoryID;
    NSMutableDictionary<NSNumber *, id<WebPolicyDecisionListener>> *_decisions;
    uint32_t _lastDecisionID;
    uint32_t _lastResourceID;
    WKRRunnerDownloadDelegate *_downloadDelegate;
    NSMutableDictionary<NSNumber *, id<WebOpenPanelResultListener>> *_openPanels;
    uint32_t _lastPanelID;
}

- (instancetype)initWithHostedView:(WKRHostedView *)hostedView
{
    if (!(self = [super init])) {
        return nil;
    }
    _hostedView = hostedView;
    _viewID = hostedView.viewID;
    _webView = hostedView.webView;
    _frameIDs = [NSMapTable weakToStrongObjectsMapTable];
    _historyIDs = [NSMapTable weakToStrongObjectsMapTable];
    _decisions = [NSMutableDictionary new];
    _lastFrameID = WKR_MAIN_FRAME_ID;

    _webView.frameLoadDelegate = self;
    _webView.UIDelegate = self;
    _webView.policyDelegate = self;
    _webView.resourceLoadDelegate = self;
    _downloadDelegate = [[WKRRunnerDownloadDelegate alloc] initWithChannel:hostedView.channel viewID:_viewID];
    _webView.downloadDelegate = (id)_downloadDelegate;
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(_progressChanged:)
                                                 name:WebViewProgressEstimateChangedNotification object:_webView];
    return self;
}

- (void)dealloc
{
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    _webView.frameLoadDelegate = nil;
    _webView.UIDelegate = nil;
    _webView.policyDelegate = nil;
    _webView.resourceLoadDelegate = nil;
    _webView.downloadDelegate = nil;
}

// The WKRHostedView as what reports the main frame's events.
- (id<WebFrameLoadDelegate>)_frameEvents
{
    return (id<WebFrameLoadDelegate>)_hostedView;
}

// NULL once the view is closed.
- (WKRChannel *)_channel
{
    return _hostedView.channel;
}

// WebKit asks once, when a delegate is set, which methods it implements: the delegates are set
// again when the client's mask changes.
- (BOOL)respondsToSelector:(SEL)selector
{
    uint32_t needed = 0;
    if (selector == @selector(webView:decidePolicyForNavigationAction:request:frame:decisionListener:)) {
        needed = WKR_DELEGATE_NAVIGATION_POLICY;
    } else if (selector == @selector(webView:decidePolicyForNewWindowAction:request:newFrameName:decisionListener:)) {
        needed = WKR_DELEGATE_NEW_WINDOW_POLICY;
    } else if (selector == @selector(webView:decidePolicyForMIMEType:request:frame:decisionListener:)) {
        needed = WKR_DELEGATE_MIME_POLICY;
    } else if (selector == @selector(webView:runJavaScriptAlertPanelWithMessage:initiatedByFrame:)) {
        needed = WKR_DELEGATE_ALERT;
    } else if (selector == @selector(webView:runJavaScriptConfirmPanelWithMessage:initiatedByFrame:)) {
        needed = WKR_DELEGATE_CONFIRM;
    } else if (selector == @selector(webView:runJavaScriptTextInputPanelWithPrompt:defaultText:initiatedByFrame:)) {
        needed = WKR_DELEGATE_PROMPT;
    } else if (selector == @selector(webView:createWebViewWithRequest:)) {
        needed = WKR_DELEGATE_CREATE_VIEW;
    } else if (selector == @selector(webView:runOpenPanelForFileButtonWithResultListener:allowMultipleFiles:)) {
        needed = WKR_DELEGATE_OPEN_PANEL;
    } else if (selector == @selector(webView:printFrameView:)) {
        needed = WKR_DELEGATE_PRINT;
    }
    if (needed != 0 && !(_delegateMask & needed)) {
        return NO;
    }
    return [super respondsToSelector:selector];
}

#pragma mark - Sending

- (BOOL)_begin:(WKRWriter *)w
{
    if (self._channel == NULL) {
        return NO;
    }
    WKRRunnerSendCookies();
    WKRChannelBeginMessage(self._channel, w, _viewID, 0);
    return YES;
}

- (void)_send:(uint32_t)msgID writer:(WKRWriter *)w
{
    if (self._channel != NULL) {
        WKRChannelSend(self._channel, msgID, w, MACH_PORT_NULL, 0);
    } else {
        WKRWriterFree(w);
    }
}

- (BOOL)_beginQuestion:(WKRWriter *)w serial:(uint32_t *)serial
{
    if (self._channel == NULL) {
        return NO;
    }
    WKRRunnerSendCookies();
    *serial = WKRChannelBeginMessage(self._channel, w, _viewID, WKR_FLAG_WANTS_REPLY);
    return YES;
}

// YES: reply holds the client's answer, past its status, and must be disposed of.
- (BOOL)_ask:(uint32_t)msgID writer:(WKRWriter *)w serial:(uint32_t)serial reply:(WKRMessage *)reply
{
    if (WKRChannelSendSync(self._channel, msgID, w, MACH_PORT_NULL, 0, serial, WKR_ASK_TIMEOUT_MS, reply) != 0) {
        return NO;
    }
    if (WKRReadI32(&reply->body) != WKR_STATUS_OK) {
        WKRMessageDispose(reply);
        return NO;
    }
    return YES;
}

#pragma mark - Frames

- (uint32_t)_identifierOfFrame:(WebFrame *)frame
{
    if (frame == _webView.mainFrame) {
        return WKR_MAIN_FRAME_ID;
    }
    NSNumber *number = [_frameIDs objectForKey:frame];
    if (number == nil) {
        number = @(++_lastFrameID);
        [_frameIDs setObject:number forKey:frame];
    }
    return number.unsignedIntValue;
}

- (WebFrame *)_frameWithIdentifier:(uint32_t)identifier
{
    if (identifier == WKR_MAIN_FRAME_ID) {
        return _webView.mainFrame;
    }
    for (WebFrame *frame in _frameIDs) {
        if ([_frameIDs objectForKey:frame].unsignedIntValue == identifier) {
            return frame;
        }
    }
    return nil;
}

- (void)_writeFrame:(WebFrame *)frame to:(WKRWriter *)w
{
    if (frame == nil) {
        frame = _webView.mainFrame;
    }
    uint32_t parent = frame.parentFrame ? [self _identifierOfFrame:frame.parentFrame] : 0;
    WKRWriteFrameRef(w, [self _identifierOfFrame:frame], parent, frame.name.UTF8String);
}

static void collectFrames(WebFrame *frame, NSMutableArray<WebFrame *> *frames)
{
    [frames addObject:frame];
    for (WebFrame *child in frame.childFrames) {
        collectFrames(child, frames);
    }
}

- (void)_sendFrameTree
{
    NSMutableArray<WebFrame *> *frames = [NSMutableArray array];
    WKRWriter w;
    if (![self _begin:&w]) {
        return;
    }
    collectFrames(_webView.mainFrame, frames);
    WKRWriteU32(&w, (uint32_t)frames.count);
    for (WebFrame *frame in frames) {
        [self _writeFrame:frame to:&w];
        WKRWriteString(&w, frame.dataSource.request.URL.absoluteString);
    }
    [self _send:WKR_MSG_LEGACY_FRAME_TREE writer:&w];
}

- (void)_sendDataSource:(WebDataSource *)source frame:(WebFrame *)frame provisional:(BOOL)provisional
{
    WKRWriter w;
    if (source == nil || ![self _begin:&w]) {
        return;
    }
    [self _writeFrame:frame to:&w];
    WKRWriteU32(&w, provisional ? 1 : 0);
    WKRWriteRequest(&w, source.request, NO);
    WKRWriteRequest(&w, source.initialRequest, NO);
    WKRWriteResponse(&w, source.response);
    WKRWriteString(&w, source.unreachableURL.absoluteString);
    [self _send:WKR_MSG_LEGACY_DATA_SOURCE writer:&w];
}

- (void)_sendEvent:(uint32_t)event frame:(WebFrame *)frame title:(NSString *)title error:(NSError *)error
{
    WKRWriter w;
    if (![self _begin:&w]) {
        return;
    }
    WKRWriteU32(&w, event);
    [self _writeFrame:frame to:&w];
    WKRWriteString(&w, title);
    WKRWriteError(&w, error);
    [self _send:WKR_MSG_LEGACY_FRAME_EVENT writer:&w];
}

#pragma mark - History

- (void)_writeHistoryItem:(WebHistoryItem *)item to:(WKRWriter *)w
{
    NSNumber *number = [_historyIDs objectForKey:item];
    if (number == nil) {
        number = @(++_lastHistoryID);
        [_historyIDs setObject:number forKey:item];
    }
    WKRWriteU32(w, number.unsignedIntValue);
    WKRWriteString(w, item.URLString);
    WKRWriteString(w, item.originalURLString);
    WKRWriteString(w, item.title);
    WKRWriteF64(w, item.lastVisitedTimeInterval);
}

- (void)_sendHistory
{
    WebBackForwardList *list = _webView.backForwardList;
    NSMutableArray<WebHistoryItem *> *items = [NSMutableArray array];
    uint32_t current = 0xFFFFFFFFu;
    WKRWriter w;
    if (![self _begin:&w]) {
        return;
    }
    [items addObjectsFromArray:[list backListWithLimit:list.backListCount]];
    if (list.currentItem != nil) {
        current = (uint32_t)items.count;
        [items addObject:list.currentItem];
        [items addObjectsFromArray:[list forwardListWithLimit:list.forwardListCount]];
    }
    WKRWriteU32(&w, (uint32_t)items.count);
    WKRWriteU32(&w, current);
    for (WebHistoryItem *item in items) {
        [self _writeHistoryItem:item to:&w];
    }
    [self _send:WKR_MSG_LEGACY_HISTORY writer:&w];
}

- (void)_progressChanged:(NSNotification *)notification
{
    WKRWriter w;
    if ([self _begin:&w]) {
        WKRWriteF64(&w, _webView.estimatedProgress);
        [self _send:WKR_MSG_LEGACY_PROGRESS writer:&w];
    }
}

#pragma mark - Frame load delegate

- (void)webView:(WebView *)sender didStartProvisionalLoadForFrame:(WebFrame *)frame
{
    [self _sendDataSource:frame.provisionalDataSource frame:frame provisional:YES];
    if (frame == sender.mainFrame) {
        [self._frameEvents webView:sender didStartProvisionalLoadForFrame:frame];
    } else {
        [self _sendEvent:WKR_FRAME_EVENT_START frame:frame title:nil error:nil];
    }
}

- (void)webView:(WebView *)sender didReceiveServerRedirectForProvisionalLoadForFrame:(WebFrame *)frame
{
    [self _sendDataSource:frame.provisionalDataSource frame:frame provisional:YES];
    [self _sendEvent:WKR_FRAME_EVENT_REDIRECT frame:frame title:nil error:nil];
}

- (void)webView:(WebView *)sender didCommitLoadForFrame:(WebFrame *)frame
{
    [self _sendDataSource:frame.dataSource frame:frame provisional:NO];
    if (frame == sender.mainFrame) {
        [self _sendHistory];
        [self _sendFrameTree];
        [self._frameEvents webView:sender didCommitLoadForFrame:frame];
    } else {
        [self _sendEvent:WKR_FRAME_EVENT_COMMIT frame:frame title:nil error:nil];
    }
}

- (void)webView:(WebView *)sender didFinishLoadForFrame:(WebFrame *)frame
{
    [self _sendFrameTree];
    if (frame == sender.mainFrame) {
        [self _sendHistory];
        [self._frameEvents webView:sender didFinishLoadForFrame:frame];
    } else {
        [self _sendEvent:WKR_FRAME_EVENT_FINISH frame:frame title:nil error:nil];
    }
}

- (void)webView:(WebView *)sender didFailProvisionalLoadWithError:(NSError *)error forFrame:(WebFrame *)frame
{
    if (frame == sender.mainFrame) {
        [self._frameEvents webView:sender didFailProvisionalLoadWithError:error forFrame:frame];
    } else {
        [self _sendEvent:WKR_FRAME_EVENT_FAIL_PROVISIONAL frame:frame title:nil error:error];
    }
}

- (void)webView:(WebView *)sender didFailLoadWithError:(NSError *)error forFrame:(WebFrame *)frame
{
    if (frame == sender.mainFrame) {
        [self._frameEvents webView:sender didFailLoadWithError:error forFrame:frame];
    } else {
        [self _sendEvent:WKR_FRAME_EVENT_FAIL frame:frame title:nil error:error];
    }
}

- (void)webView:(WebView *)sender didReceiveTitle:(NSString *)title forFrame:(WebFrame *)frame
{
    if (frame == sender.mainFrame) {
        [self._frameEvents webView:sender didReceiveTitle:title forFrame:frame];
        [self _sendHistory];
    } else {
        [self _sendEvent:WKR_FRAME_EVENT_TITLE frame:frame title:title error:nil];
    }
}

// WebKit loads the icon of the main frame's page (http and https pages only).
- (void)webView:(WebView *)sender didReceiveIcon:(NSImage *)image forFrame:(WebFrame *)frame
{
    NSData *data = image.TIFFRepresentation;
    WKRWriter w;
    if (data == nil || ![self _begin:&w]) {
        return;
    }
    WKRWriteString(&w, frame.dataSource.request.URL.absoluteString);
    WKRWriteString(&w, [sender respondsToSelector:@selector(mainFrameIconURL)] ? [sender mainFrameIconURL].absoluteString : nil);
    WKRWriteBytes(&w, data.bytes, (uint32_t)data.length);
    [self _send:WKR_MSG_LEGACY_ICON writer:&w];
}

// The script area of the hosted view (WKRHostedView+Script.m) lets the client add its objects.
- (void)webView:(WebView *)sender didClearWindowObject:(WebScriptObject *)windowObject forFrame:(WebFrame *)frame
{
    id<WebFrameLoadDelegate> events = self._frameEvents;
    if ([events respondsToSelector:_cmd]) {
        [events webView:sender didClearWindowObject:windowObject forFrame:frame];
    }
}

- (void)webView:(WebView *)sender didChangeLocationWithinPageForFrame:(WebFrame *)frame
{
    [self _sendDataSource:frame.dataSource frame:frame provisional:NO];
    [self _sendHistory];
    [self _sendEvent:WKR_FRAME_EVENT_LOCATION frame:frame title:nil error:nil];
}

#pragma mark - Policy delegate

static void decide(id<WebPolicyDecisionListener> listener, uint32_t decision)
{
    if (decision == WKR_DECISION_USE) {
        [listener use];
    } else if (decision == WKR_DECISION_DOWNLOAD) {
        [listener download];
    } else {
        [listener ignore];
    }
}

- (void)_askPolicy:(uint32_t)kind information:(NSDictionary *)information request:(NSURLRequest *)request
             frame:(WebFrame *)frame newFrameName:(NSString *)newFrameName MIMEType:(NSString *)MIMEType
          listener:(id<WebPolicyDecisionListener>)listener
{
    WKRWriter w;
    WKRMessage reply;
    uint32_t serial = 0;
    uint32_t decisionID = ++_lastDecisionID;
    uint32_t decision = WKR_DECISION_IGNORE;
    id original = information[WebActionOriginalURLKey];
    id element = information[WebActionElementKey];
    NSURL *link = [element isKindOfClass:[NSDictionary class]] ? element[WebElementLinkURLKey] : nil;

    if (![self _beginQuestion:&w serial:&serial]) {
        [listener ignore];
        return;
    }
    WKRWriteU32(&w, decisionID);
    WKRWriteU32(&w, kind);
    [self _writeFrame:frame to:&w];
    WKRWriteRequest(&w, request, NO);
    WKRWriteU32(&w, (uint32_t)[information[WebActionNavigationTypeKey] intValue]);
    WKRWriteU32(&w, (uint32_t)[information[WebActionModifierFlagsKey] unsignedIntValue]);
    WKRWriteString(&w, [original isKindOfClass:[NSURL class]] ? [original absoluteString] : nil);
    WKRWriteString(&w, link.absoluteString);
    WKRWriteString(&w, newFrameName);
    WKRWriteString(&w, MIMEType);

    // a decision that comes later must find the listener
    _decisions[@(decisionID)] = listener;
    if ([self _ask:WKR_MSG_LEGACY_POLICY writer:&w serial:serial reply:&reply]) {
        decision = WKRReadU32(&reply.body);
        WKRMessageDispose(&reply);
    }
    if (decision != WKR_DECISION_PENDING && _decisions[@(decisionID)] != nil) {
        [_decisions removeObjectForKey:@(decisionID)];
        decide(listener, decision);
    }
}

- (void)webView:(WebView *)webView decidePolicyForNavigationAction:(NSDictionary *)actionInformation
        request:(NSURLRequest *)request frame:(WebFrame *)frame decisionListener:(id<WebPolicyDecisionListener>)listener
{
    [self _askPolicy:WKR_POLICY_NAVIGATION information:actionInformation request:request frame:frame
        newFrameName:nil MIMEType:nil listener:listener];
}

- (void)webView:(WebView *)webView decidePolicyForNewWindowAction:(NSDictionary *)actionInformation
        request:(NSURLRequest *)request newFrameName:(NSString *)frameName decisionListener:(id<WebPolicyDecisionListener>)listener
{
    [self _askPolicy:WKR_POLICY_NEW_WINDOW information:actionInformation request:request frame:nil
        newFrameName:frameName MIMEType:nil listener:listener];
}

- (void)webView:(WebView *)webView decidePolicyForMIMEType:(NSString *)type request:(NSURLRequest *)request
          frame:(WebFrame *)frame decisionListener:(id<WebPolicyDecisionListener>)listener
{
    [self _askPolicy:WKR_POLICY_MIME_TYPE information:nil request:request frame:frame
        newFrameName:nil MIMEType:type listener:listener];
}

#pragma mark - UI delegate

- (BOOL)_askPanel:(uint32_t)panel message:(NSString *)message defaultText:(NSString *)defaultText
            frame:(WebFrame *)frame text:(NSString **)text
{
    WKRWriter w;
    WKRMessage reply;
    uint32_t serial = 0;
    BOOL confirmed = NO;

    if (![self _beginQuestion:&w serial:&serial]) {
        return NO;
    }
    WKRWriteU32(&w, panel);
    [self _writeFrame:frame to:&w];
    WKRWriteString(&w, message);
    WKRWriteString(&w, defaultText);
    if ([self _ask:WKR_MSG_LEGACY_PANEL writer:&w serial:serial reply:&reply]) {
        confirmed = WKRReadU32(&reply.body) != 0;
        NSString *answer = WKRReadString(&reply.body);
        if (text != NULL) {
            *text = answer;
        }
        WKRMessageDispose(&reply);
    }
    return confirmed;
}

- (void)webView:(WebView *)sender runJavaScriptAlertPanelWithMessage:(NSString *)message initiatedByFrame:(WebFrame *)frame
{
    [self _askPanel:WKR_PANEL_ALERT message:message defaultText:nil frame:frame text:NULL];
}

- (BOOL)webView:(WebView *)sender runJavaScriptConfirmPanelWithMessage:(NSString *)message initiatedByFrame:(WebFrame *)frame
{
    return [self _askPanel:WKR_PANEL_CONFIRM message:message defaultText:nil frame:frame text:NULL];
}

- (NSString *)webView:(WebView *)sender runJavaScriptTextInputPanelWithPrompt:(NSString *)prompt
          defaultText:(NSString *)defaultText initiatedByFrame:(WebFrame *)frame
{
    NSString *text = nil;
    [self _askPanel:WKR_PANEL_PROMPT message:prompt defaultText:defaultText frame:frame text:&text];
    return text;
}

- (WebView *)webView:(WebView *)sender createWebViewWithRequest:(NSURLRequest *)request
{
    WKRWriter w;
    WKRMessage reply;
    uint32_t serial = 0;
    uint32_t viewID = 0;

    if (![self _beginQuestion:&w serial:&serial]) {
        return nil;
    }
    WKRWriteRequest(&w, request, NO);
    // the client creates its view (VIEW_CREATE) while this waits
    if ([self _ask:WKR_MSG_LEGACY_CREATE_VIEW writer:&w serial:serial reply:&reply]) {
        viewID = WKRReadU32(&reply.body);
        WKRMessageDispose(&reply);
    }
    return viewID ? [gViews objectForKey:@(viewID)].webView : nil;
}

- (void)webView:(WebView *)sender runOpenPanelForFileButtonWithResultListener:(id<WebOpenPanelResultListener>)listener
 allowMultipleFiles:(BOOL)allowMultipleFiles
{
    WKRWriter w;
    if (![self _begin:&w]) {
        [listener cancel];
        return;
    }
    if (_openPanels == nil) {
        _openPanels = [NSMutableDictionary new];
    }
    _openPanels[@(++_lastPanelID)] = listener;
    WKRWriteU32(&w, _lastPanelID);
    WKRWriteU32(&w, allowMultipleFiles ? 1 : 0);
    [self _send:WKR_MSG_LEGACY_OPEN_PANEL writer:&w];
}

- (void)_answerOpenPanel:(WKRReader *)r
{
    NSNumber *key = @(WKRReadU32(r));
    uint32_t i, count = WKRReadCount(r, 4);
    NSMutableArray<NSString *> *names = [NSMutableArray array];
    for (i = 0; i < count && !r->failed; i++) {
        NSString *name = WKRReadString(r);
        if (name != nil) {
            [names addObject:name];
        }
    }
    id<WebOpenPanelResultListener> listener = _openPanels[key];
    [_openPanels removeObjectForKey:key];
    if (r->failed || names.count == 0) {
        [listener cancel];
    } else {
        [listener chooseFilenames:names];
    }
}

#pragma mark - Archives

- (void)_replyArchive:(uint32_t)kind ofFrame:(WebFrame *)frame to:(WKRMessage *)message
{
    WebDataSource *source = frame.dataSource;
    WebArchive *archive = nil;
    WKRWriter w;
    if (kind == WKR_ARCHIVE_PAGE) {
        archive = source.webArchive;
    } else if (source.mainResource != nil) {
        archive = [[WebArchive alloc] initWithMainResource:source.mainResource subresources:source.subresources subframeArchives:nil];
    }
    NSData *data = archive.data;
    WKRChannelBeginReply(self._channel, &w, message, WKR_STATUS_OK);
    if (data != nil && data.length < WKR_BODY_MAX - 1024) {
        WKRWriteBytes(&w, data.bytes, (uint32_t)data.length);
    } else {
        WKRWriteNullBytes(&w);
    }
    WKRChannelSend(self._channel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
}

// Of the client's frame view, which prints what the runner makes of the frame.
- (void)webView:(WebView *)sender printFrameView:(WebFrameView *)frameView
{
    WKRWriter w;
    if ([self _begin:&w]) {
        [self _writeFrame:frameView.webFrame to:&w];
        [self _send:WKR_MSG_LEGACY_PRINT_FRAME writer:&w];
    }
}

// The document of the frame on pages of the size, without margins: a printing operation to a file, without panels.
- (NSData *)_printedPagesOf:(WebFrameView *)frameView size:(NSSize)size
{
    char path[PATH_MAX];
    NSString *name = [NSTemporaryDirectory() stringByAppendingPathComponent:@"WebKitRunner.XXXXXX"];
    if (![name getFileSystemRepresentation:path maxLength:sizeof(path)]) {
        return nil;
    }
    int file = mkstemp(path);
    if (file < 0) {
        return nil;
    }
    close(file);
    name = [NSFileManager.defaultManager stringWithFileSystemRepresentation:path length:strlen(path)];
    NSPrintInfo *printInfo = [[NSPrintInfo alloc] initWithDictionary:@{
        NSPrintJobDisposition : NSPrintSaveJob,
        NSPrintJobSavingURL : [NSURL fileURLWithPath:name],
    }];
    printInfo.paperSize = size;
    printInfo.orientation = size.width > size.height ? NSLandscapeOrientation : NSPortraitOrientation;
    printInfo.paperSize = size;
    printInfo.leftMargin = printInfo.rightMargin = printInfo.topMargin = printInfo.bottomMargin = 0;
    printInfo.horizontallyCentered = NO;
    printInfo.verticallyCentered = NO;
    NSPrintOperation *operation = [frameView printOperationWithPrintInfo:printInfo];
    operation.showsPrintPanel = NO;
    operation.showsProgressPanel = NO;
    NSData *data = [operation runOperation] ? [NSData dataWithContentsOfFile:name] : nil;
    unlink(path);
    return data;
}

- (void)_replyPDF:(WKRMessage *)message
{
    WKRReader *r = &message->body;
    WebFrameView *frameView = [self _frameWithIdentifier:WKRReadU32(r)].frameView;
    uint32_t kind = WKRReadU32(r);
    double x, y, width, height;
    WKRReadRect(r, &x, &y, &width, &height);
    NSView *documentView = frameView.documentView;
    NSSize size = documentView.bounds.size;
    NSData *data = nil;
    if (!r->failed && width > 0 && height > 0) {
        if (kind == WKR_PDF_RECT) {
            data = [documentView dataWithPDFInsideRect:NSMakeRect(x, y, width, height)];
        } else if (kind == WKR_PDF_VIEW) {
            data = [_webView dataWithPDFInsideRect:NSMakeRect(x, y, width, height)];
        } else if (kind == WKR_PDF_PAGES && documentView != nil) {
            data = [self _printedPagesOf:frameView size:NSMakeSize(width, height)];
        }
    }
    WKRWriter w;
    WKRChannelBeginReply(self._channel, &w, message, WKR_STATUS_OK);
    WKRWriteF64(&w, size.width);
    WKRWriteF64(&w, size.height);
    if (data.length != 0 && data.length < WKR_BODY_MAX - 1024) {
        WKRWriteBytes(&w, data.bytes, (uint32_t)data.length);
    } else {
        WKRWriteNullBytes(&w);
    }
    WKRChannelSend(self._channel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
}

- (void)_takeArchive:(WKRReader *)r
{
    WebFrame *frame = [self _frameWithIdentifier:WKRReadU32(r)];
    uint32_t action = WKRReadU32(r);
    uint32_t length = 0;
    int isNull = 0;
    const uint8_t *bytes = WKRReadBytes(r, &length, &isNull);
    if (r->failed || isNull) {
        return;
    }
    WebArchive *archive = [[WebArchive alloc] initWithData:[NSData dataWithBytes:bytes length:length]];
    if (archive == nil) {
        return;
    }
    if (action == WKR_ARCHIVE_LOAD) {
        [frame loadArchive:archive];
    } else if (action == WKR_ARCHIVE_ADD_SUBRESOURCE && archive.mainResource != nil) {
        [(frame.provisionalDataSource ?: frame.dataSource) addSubresource:archive.mainResource];
    }
}

- (void)_sendUIEvent:(uint32_t)event text:(NSString *)text
{
    WKRWriter w;
    if ([self _begin:&w]) {
        WKRWriteU32(&w, event);
        WKRWriteString(&w, text);
        [self _send:WKR_MSG_LEGACY_UI_EVENT writer:&w];
    }
}

- (void)webViewShow:(WebView *)sender
{
    [self _sendUIEvent:WKR_UI_SHOW text:nil];
}

- (void)webViewClose:(WebView *)sender
{
    [self _sendUIEvent:WKR_UI_CLOSE text:nil];
}

- (void)webView:(WebView *)sender setStatusText:(NSString *)text
{
    [self _sendUIEvent:WKR_UI_STATUS text:text];
}

#pragma mark - Resource load delegate

- (id)webView:(WebView *)sender identifierForInitialRequest:(NSURLRequest *)request fromDataSource:(WebDataSource *)dataSource
{
    return @(++_lastResourceID);
}

- (NSURLRequest *)webView:(WebView *)sender resource:(id)identifier willSendRequest:(NSURLRequest *)request
         redirectResponse:(NSURLResponse *)redirectResponse fromDataSource:(WebDataSource *)dataSource
{
    BOOL ask = (_delegateMask & WKR_DELEGATE_WILL_SEND) != 0;
    WKRWriter w;
    WKRMessage reply;
    uint32_t serial = 0;

    if (!(_delegateMask & WKR_DELEGATE_RESOURCES)) {
        return request;
    }
    if (!(ask ? [self _beginQuestion:&w serial:&serial] : [self _begin:&w])) {
        return request;
    }
    WKRWriteU32(&w, [identifier unsignedIntValue]);
    [self _writeFrame:dataSource.webFrame to:&w];
    WKRWriteRequest(&w, request, NO);
    WKRWriteResponse(&w, redirectResponse);
    if (!ask) {
        [self _send:WKR_MSG_LEGACY_WILL_SEND writer:&w];
        return request;
    }
    if ([self _ask:WKR_MSG_LEGACY_WILL_SEND writer:&w serial:serial reply:&reply]) {
        if (WKRReadU32(&reply.body) != 0) {
            NSURLRequest *changed = WKRReadRequest(&reply.body);
            if (changed != nil) {
                request = WKRMergedRequest(request, changed);
            }
        } else {
            request = nil;
        }
        WKRMessageDispose(&reply);
    }
    return request;
}

- (void)_sendResourceEvent:(uint32_t)event identifier:(id)identifier dataSource:(WebDataSource *)dataSource
                  response:(NSURLResponse *)response length:(uint64_t)length error:(NSError *)error
{
    WKRWriter w;
    if (!(_delegateMask & WKR_DELEGATE_RESOURCES) || ![self _begin:&w]) {
        return;
    }
    WKRWriteU32(&w, event);
    WKRWriteU32(&w, [identifier unsignedIntValue]);
    [self _writeFrame:dataSource.webFrame to:&w];
    WKRWriteResponse(&w, response);
    WKRWriteU64(&w, length);
    WKRWriteError(&w, error);
    [self _send:WKR_MSG_LEGACY_RESOURCE_EVENT writer:&w];
}

- (void)webView:(WebView *)sender resource:(id)identifier didReceiveResponse:(NSURLResponse *)response
 fromDataSource:(WebDataSource *)dataSource
{
    [self _sendResourceEvent:WKR_RESOURCE_RESPONSE identifier:identifier dataSource:dataSource response:response length:0 error:nil];
}

- (void)webView:(WebView *)sender resource:(id)identifier didReceiveContentLength:(NSInteger)length
 fromDataSource:(WebDataSource *)dataSource
{
    [self _sendResourceEvent:WKR_RESOURCE_DATA identifier:identifier dataSource:dataSource response:nil length:(uint64_t)length error:nil];
}

- (void)webView:(WebView *)sender resource:(id)identifier didFinishLoadingFromDataSource:(WebDataSource *)dataSource
{
    [self _sendResourceEvent:WKR_RESOURCE_FINISHED identifier:identifier dataSource:dataSource response:nil length:0 error:nil];
}

- (void)webView:(WebView *)sender resource:(id)identifier didFailLoadingWithError:(NSError *)error
 fromDataSource:(WebDataSource *)dataSource
{
    [self _sendResourceEvent:WKR_RESOURCE_FAILED identifier:identifier dataSource:dataSource response:nil length:0 error:error];
}

#pragma mark - Settings

// The client's identity names its data directories, the ones a 64-bit build of the same client
// would use. It changes nothing else. Cookies stay where the runner's CFNetwork keeps them.
static void applyIdentity(NSString *identifier)
{
    static BOOL applied;
    NSCharacterSet *other = [[NSCharacterSet characterSetWithCharactersInString:
        @"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_"] invertedSet];
    if (applied || identifier.length == 0 || [identifier hasPrefix:@"."]
        || [identifier rangeOfCharacterFromSet:other].location != NSNotFound) {
        return;
    }
    applied = YES;

    NSString *library = NSSearchPathForDirectoriesInDomains(NSLibraryDirectory, NSUserDomainMask, YES).firstObject;
    NSString *webKit = [[library stringByAppendingPathComponent:@"WebKit"] stringByAppendingPathComponent:identifier];
    NSString *caches = [[library stringByAppendingPathComponent:@"Caches"] stringByAppendingPathComponent:identifier];

    // in memory only, for this process: the keys WebKit reads its storage directories from
    NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
    NSMutableDictionary *arguments = [NSMutableDictionary dictionaryWithDictionary:[defaults volatileDomainForName:NSArgumentDomain]];
    arguments[@"WebDatabaseDirectory"] = [webKit stringByAppendingPathComponent:@"Databases"];
    arguments[@"WebKitLocalStorageDatabasePathPreferenceKey"] = [webKit stringByAppendingPathComponent:@"LocalStorage"];
    [defaults removeVolatileDomainForName:NSArgumentDomain];
    [defaults setVolatileDomain:arguments forName:NSArgumentDomain];

    NSURLCache *cache = [[NSURLCache alloc] initWithMemoryCapacity:4 * 1024 * 1024 diskCapacity:20 * 1024 * 1024 diskPath:caches];
    [NSURLCache setSharedURLCache:cache];
}

- (void)_applyPreference:(NSString *)key value:(id)value
{
    static NSSet<NSString *> *keys;
    if (keys == nil) {
        keys = [NSSet setWithObjects:@"standardFontFamily", @"fixedFontFamily", @"sansSerifFontFamily", @"serifFontFamily",
            @"cursiveFontFamily", @"fantasyFontFamily", @"defaultTextEncodingName", @"defaultFontSize", @"defaultFixedFontSize",
            @"minimumFontSize", @"minimumLogicalFontSize", @"javaScriptEnabled", @"javaScriptCanOpenWindowsAutomatically",
            @"javaEnabled", @"loadsImagesAutomatically", @"allowsAnimatedImages", @"allowsAnimatedImageLooping",
            @"plugInsEnabled", @"privateBrowsingEnabled", @"shouldPrintBackgrounds", @"tabsToLinks", @"usesPageCache",
            @"userStyleSheetEnabled", @"userStyleSheetLocation", nil];
    }
    if (![keys containsObject:key]) {
        return;
    }
    if ([key isEqualToString:@"userStyleSheetLocation"]) {
        value = [value isKindOfClass:[NSString class]] ? [NSURL URLWithString:value] : nil;
    }
    NSString *setter = [NSString stringWithFormat:@"set%@%@:", [key substringToIndex:1].uppercaseString, [key substringFromIndex:1]];
    if (value != nil && [_preferences respondsToSelector:NSSelectorFromString(setter)]) {
        [_preferences setValue:value forKey:key];
    }
}

- (void)_applySettings:(WKRReader *)r
{
    NSString *identifier = WKRReadString(r);
    uint32_t mask = WKRReadU32(r);
    double textSize = WKRReadF64(r);
    uint32_t editable = WKRReadU32(r);
    NSString *userAgent = WKRReadString(r);
    NSString *applicationName = WKRReadString(r);
    NSString *encoding = WKRReadString(r);
    uint32_t i, count = WKRReadCount(r, 12);
    if (r->failed) {
        return;
    }
    applyIdentity(identifier);

    if (_preferences == nil) {
        _preferences = [[WebPreferences alloc] initWithIdentifier:[NSString stringWithFormat:@"WKRView%u", _viewID]];
        _preferences.autosaves = NO;
        _webView.preferences = _preferences;
    }
    for (i = 0; i < count && !r->failed; i++) {
        NSString *key = WKRReadString(r);
        uint32_t type = WKRReadU32(r);
        id value = type == WKR_SETTING_NUMBER ? (id)@(WKRReadI64(r)) : (id)WKRReadString(r);
        if (key != nil && !r->failed) {
            [self _applyPreference:key value:value];
        }
    }
    if (textSize > 0) {
        _webView.textSizeMultiplier = (float)textSize;
    }
    _webView.editable = editable != 0;
    _webView.customUserAgent = userAgent;
    _webView.applicationNameForUserAgent = applicationName;
    _webView.customTextEncodingName = encoding;

    if (mask != _delegateMask) {
        _delegateMask = mask;
        _webView.UIDelegate = nil;
        _webView.policyDelegate = nil;
        _webView.UIDelegate = self;
        _webView.policyDelegate = self;
    }
}

#pragma mark - Messages

- (BOOL)_handleMessage:(WKRMessage *)message
{
    WKRReader *r = &message->body;
    WKRWriter w;

    switch (message->msgID) {
    case WKR_MSG_GO: {
        // more than one step (-goToBackForwardItem:); single steps are WKRHostedView's
        WKRReader start = *r;
        (void)WKRReadU32(r);
        int32_t steps = WKRReadI32(r);
        if (r->failed || (steps >= -1 && steps <= 1)) {
            *r = start;
            return NO;
        }
        WebHistoryItem *item = [_webView.backForwardList itemAtIndex:steps];
        if (item != nil) {
            [_webView goToBackForwardItem:item];
        }
        return YES;
    }
    case WKR_MSG_LEGACY_ATTACH:
        WKRChannelReplyStatus(self._channel, message, WKR_STATUS_OK);
        return YES;
    case WKR_MSG_LEGACY_SETTINGS:
        [self _applySettings:r];
        return YES;
    case WKR_MSG_LEGACY_FRAME_LOAD_REQUEST: {
        uint32_t frameID = WKRReadU32(r);
        NSURLRequest *request = WKRReadRequest(r);
        if (!r->failed && request != nil) {
            [[self _frameWithIdentifier:frameID] loadRequest:request];
        }
        return YES;
    }
    case WKR_MSG_LEGACY_FRAME_LOAD_DATA: {
        uint32_t frameID = WKRReadU32(r);
        uint32_t length = 0;
        int isNull = 0;
        const uint8_t *bytes = WKRReadBytes(r, &length, &isNull);
        NSString *MIMEType = WKRReadString(r);
        NSString *encoding = WKRReadString(r);
        NSString *base = WKRReadString(r);
        if (!r->failed) {
            NSData *data = isNull ? [NSData data] : [NSData dataWithBytes:bytes length:length];
            [[self _frameWithIdentifier:frameID] loadData:data MIMEType:MIMEType ?: @"text/html" textEncodingName:encoding
                                                  baseURL:base ? [NSURL URLWithString:base] : nil];
        }
        return YES;
    }
    case WKR_MSG_LEGACY_FRAME_ACTION: {
        uint32_t frameID = WKRReadU32(r);
        uint32_t action = WKRReadU32(r);
        WebFrame *frame = r->failed ? nil : [self _frameWithIdentifier:frameID];
        if (action == WKR_FRAME_ACTION_STOP) {
            [frame stopLoading];
        } else if (action == WKR_FRAME_ACTION_RELOAD) {
            [frame reload];
        } else if (action == WKR_FRAME_ACTION_RELOAD_FROM_ORIGIN) {
            [frame reloadFromOrigin];
        }
        return YES;
    }
    case WKR_MSG_LEGACY_POLICY_DECIDED: {
        uint32_t decisionID = WKRReadU32(r);
        uint32_t decision = WKRReadU32(r);
        id<WebPolicyDecisionListener> listener = r->failed ? nil : _decisions[@(decisionID)];
        if (listener != nil && decision != WKR_DECISION_PENDING) {
            [_decisions removeObjectForKey:@(decisionID)];
            decide(listener, decision);
        }
        return YES;
    }
    case WKR_MSG_LEGACY_GET_DATA: {
        uint32_t frameID = WKRReadU32(r);
        NSData *data = r->failed ? nil : [self _frameWithIdentifier:frameID].dataSource.data;
        WKRChannelBeginReply(self._channel, &w, message, WKR_STATUS_OK);
        if (data != nil && data.length < WKR_BODY_MAX - 1024) {
            WKRWriteBytes(&w, data.bytes ?: "", (uint32_t)data.length);
        } else {
            WKRWriteNullBytes(&w);
        }
        WKRChannelSend(self._channel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
        return YES;
    }
    case WKR_MSG_LEGACY_OPEN_PANEL_RESULT:
        [self _answerOpenPanel:r];
        return YES;
    case WKR_MSG_LEGACY_GET_ARCHIVE: {
        uint32_t frameID = WKRReadU32(r);
        uint32_t kind = WKRReadU32(r);
        [self _replyArchive:kind ofFrame:(r->failed ? nil : [self _frameWithIdentifier:frameID]) to:message];
        return YES;
    }
    case WKR_MSG_LEGACY_GET_PDF:
        [self _replyPDF:message];
        return YES;
    case WKR_MSG_LEGACY_SEND_ARCHIVE:
        [self _takeArchive:r];
        return YES;
    case WKR_MSG_LEGACY_USER_AGENT: {
        NSString *URLString = WKRReadString(r);
        NSURL *URL = URLString ? [NSURL URLWithString:URLString] : nil;
        WKRChannelBeginReply(self._channel, &w, message, WKR_STATUS_OK);
        WKRWriteString(&w, [_webView userAgentForURL:URL]);
        WKRChannelSend(self._channel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
        return YES;
    }
    default:
        return NO;
    }
}

@end

// Every message of a view is offered here first: the first one gives a WebView its host.
@implementation WKRHostedView (Legacy)

- (BOOL)handleLegacyMessage:(WKRMessage *)message
{
    WKRLegacyHost *host = objc_getAssociatedObject(self, &kHostKey);
    if (host == nil) {
        if (self.webView == nil) {
            return NO;   // a view of the modern kind
        }
        host = [[WKRLegacyHost alloc] initWithHostedView:self];
        objc_setAssociatedObject(self, &kHostKey, host, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        if (gViews == nil) {
            gViews = [NSMapTable strongToWeakObjectsMapTable];
        }
        [gViews setObject:self forKey:@(self.viewID)];
    }
    return [host _handleMessage:message];
}

@end

@implementation WKRHostedView (Frames)

- (WebFrame *)frameWithIdentifier:(uint32_t)identifier
{
    return [objc_getAssociatedObject(self, &kHostKey) _frameWithIdentifier:identifier];
}

- (void)writeFrame:(WebFrame *)frame to:(WKRWriter *)w
{
    [objc_getAssociatedObject(self, &kHostKey) _writeFrame:frame to:w];
}

- (NSArray *)packedFrame:(WebFrame *)frame
{
    WKRLegacyHost *host = objc_getAssociatedObject(self, &kHostKey);
    WebFrame *parent = frame.parentFrame;
    return @[ @([host _identifierOfFrame:frame]), @(parent ? [host _identifierOfFrame:parent] : 0), frame.name ?: @"" ];
}

@end
