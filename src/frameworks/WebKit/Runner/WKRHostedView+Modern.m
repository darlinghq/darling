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


#import "WKRModernHostedView.h"
#import <WebKit/WebKit.h>
#import "WKRWebViewValue.h"

// How often a view that has not announced a change is captured again (animations).
static const NSTimeInterval WKRModernFrameInterval = 0.1;
// How long the client may take to answer with the view for a new window.
static const unsigned WKRCreateViewTimeoutMS = 30000;

// The configuration WebKit gave for a new window, while the view for it is being made.
static WKWebViewConfiguration *gPendingConfiguration;
static uint32_t gNextQuestionID;

typedef void (^WKRPanelHandler)(BOOL ok, NSString *text);

@interface WKRModernHostedView () <WKNavigationDelegate, WKUIDelegate, WKScriptMessageHandler>
@end

// WKUserContentController keeps its handlers alive; this one does not keep the view alive.
@interface WKRScriptMessageForwarder : NSObject <WKScriptMessageHandler>
@property (nonatomic, weak) id <WKScriptMessageHandler> target;
@end

@implementation WKRScriptMessageForwarder

- (void)userContentController:(WKUserContentController *)controller didReceiveScriptMessage:(WKScriptMessage *)message
{
    [self.target userContentController:controller didReceiveScriptMessage:message];
}

@end

@implementation WKRModernHostedView {
    WKWebView *_modern;
    NSMapTable<WKNavigation *, NSNumber *> *_navigationIDs;
    NSMutableDictionary<NSNumber *, void (^)(BOOL)> *_policyQuestions;
    NSMutableDictionary<NSNumber *, WKRPanelHandler> *_panelQuestions;
    NSMutableSet<NSString *> *_handlerNames;
    BOOL _observing;
    BOOL _capturing;
    NSTimeInterval _lastCapture;
}

static NSArray<NSString *> *observedKeys(void)
{
    return @[ @"title", @"URL", @"loading", @"estimatedProgress", @"canGoBack", @"canGoForward" ];
}

- (NSView *)makeContentViewWithFrame:(NSRect)frame frameName:(NSString *)frameName groupName:(NSString *)groupName
{
    _navigationIDs = [NSMapTable strongToStrongObjectsMapTable];
    _policyQuestions = [NSMutableDictionary new];
    _panelQuestions = [NSMutableDictionary new];
    _handlerNames = [NSMutableSet new];

    WKWebViewConfiguration *configuration = gPendingConfiguration ?: [WKWebViewConfiguration new];
    gPendingConfiguration = nil;
    _modern = [[WKWebView alloc] initWithFrame:frame configuration:configuration];
    _modern.navigationDelegate = self;
    _modern.UIDelegate = self;
    for (NSString *key in observedKeys()) {
        [_modern addObserver:self forKeyPath:key options:0 context:NULL];
    }
    _observing = YES;
    return _modern;
}

- (void)closeContentView
{
    if (_observing) {
        for (NSString *key in observedKeys()) {
            [_modern removeObserver:self forKeyPath:key];
        }
        _observing = NO;
    }
    _modern.navigationDelegate = nil;
    _modern.UIDelegate = nil;
    [_modern stopLoading];
    // WebKit requires every handler it gave out to be called
    for (void (^handler)(BOOL) in _policyQuestions.allValues) {
        handler(NO);
    }
    for (WKRPanelHandler handler in _panelQuestions.allValues) {
        handler(NO, nil);
    }
    [_policyQuestions removeAllObjects];
    [_panelQuestions removeAllObjects];
    _modern = nil;
}

#pragma mark - Frames

- (BOOL)contentNeedsFrame
{
    if (_capturing) {
        return NO;
    }
    return [super contentNeedsFrame]
        || NSDate.timeIntervalSinceReferenceDate - _lastCapture >= WKRModernFrameInterval;
}

// The page is composited outside this process, so drawing the view would not show it; WebKit's
// snapshot does.
- (void)captureContentImage:(void (^)(CGImageRef image))completion
{
    _capturing = YES;
    [_modern takeSnapshotWithConfiguration:nil completionHandler:^(NSImage *snapshot, NSError *error) {
        self->_capturing = NO;
        self->_lastCapture = NSDate.timeIntervalSinceReferenceDate;
        completion([snapshot CGImageForProposedRect:NULL context:nil hints:nil]);
    }];
}

#pragma mark - Sending

- (BOOL)_begin:(WKRWriter *)w
{
    if (self.channel == NULL) {
        return NO;
    }
    WKRChannelBeginMessage(self.channel, w, self.viewID, 0);
    return YES;
}

- (void)_send:(uint32_t)msgID writer:(WKRWriter *)w
{
    WKRChannelSend(self.channel, msgID, w, MACH_PORT_NULL, 0);
}

- (void)observeValueForKeyPath:(NSString *)keyPath ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
    WKRWriter w;
    [self setNeedsFrame];
    if (![self _begin:&w]) {
        return;
    }
    if ([keyPath isEqualToString:@"title"]) {
        WKRWriteU32(&w, WKR_MAIN_FRAME_ID);
        WKRWriteString(&w, _modern.title);
        [self _send:WKR_MSG_DID_RECEIVE_TITLE writer:&w];
    } else if ([keyPath isEqualToString:@"estimatedProgress"]) {
        WKRWriteF64(&w, _modern.estimatedProgress);
        WKRWriteU32(&w, WKR_PROGRESS_CHANGED);
        [self _send:WKR_MSG_PROGRESS writer:&w];
    } else if ([keyPath hasPrefix:@"canGo"]) {
        WKRWriteU32(&w, _modern.canGoBack ? 1 : 0);
        WKRWriteU32(&w, _modern.canGoForward ? 1 : 0);
        [self _send:WKR_MSG_BACK_FORWARD_STATE writer:&w];
    } else {
        WKRWriteString(&w, _modern.URL.absoluteString);
        WKRWriteU32(&w, _modern.loading ? 1 : 0);
        [self _send:WKR_MSG_MODERN_STATE writer:&w];
    }
}

#pragma mark - Messages

// Remembers the ID the client gave the load that returned navigation.
- (void)_navigation:(WKNavigation *)navigation hasID:(uint32_t)navigationID
{
    if (navigation != nil) {
        [_navigationIDs setObject:@(navigationID) forKey:navigation];
    }
}

- (void)_configureFrom:(WKRReader *)r
{
    BOOL javaScript = WKRReadU32(r) != 0;
    BOOL opensWindows = WKRReadU32(r) != 0;
    double minimumFontSize = WKRReadF64(r);
    NSString *userAgent = WKRReadString(r);
    double pageZoom = WKRReadF64(r);
    NSMutableArray<WKUserScript *> *scripts = [NSMutableArray array];
    NSMutableArray<NSString *> *names = [NSMutableArray array];
    uint32_t count = WKRReadCount(r);
    for (uint32_t i = 0; i < count && !r->failed; i++) {
        NSString *source = WKRReadString(r);
        uint32_t time = WKRReadU32(r);
        BOOL mainFrameOnly = WKRReadU32(r) != 0;
        if (source != nil) {
            [scripts addObject:[[WKUserScript alloc] initWithSource:source
                injectionTime:(time ? WKUserScriptInjectionTimeAtDocumentEnd : WKUserScriptInjectionTimeAtDocumentStart)
                forMainFrameOnly:mainFrameOnly]];
        }
    }
    count = WKRReadCount(r);
    for (uint32_t i = 0; i < count && !r->failed; i++) {
        NSString *name = WKRReadString(r);
        if (name != nil) {
            [names addObject:name];
        }
    }
    if (r->failed) {
        return;
    }

    WKPreferences *preferences = _modern.configuration.preferences;
    preferences.javaScriptEnabled = javaScript;
    preferences.javaScriptCanOpenWindowsAutomatically = opensWindows;
    preferences.minimumFontSize = minimumFontSize;
    _modern.customUserAgent = userAgent;
    if (pageZoom > 0) {
        _modern.pageZoom = pageZoom;
    }

    WKUserContentController *controller = _modern.configuration.userContentController;
    [controller removeAllUserScripts];
    for (WKUserScript *script in scripts) {
        [controller addUserScript:script];
    }
    WKRScriptMessageForwarder *forwarder = [WKRScriptMessageForwarder new];
    forwarder.target = self;
    // the controller may be shared with the window that opened this one: replace by name
    for (NSString *name in _handlerNames) {
        [controller removeScriptMessageHandlerForName:name];
    }
    [_handlerNames removeAllObjects];
    for (NSString *name in names) {
        [controller removeScriptMessageHandlerForName:name];
        [controller addScriptMessageHandler:forwarder name:name];
        [_handlerNames addObject:name];
    }
}

- (void)_loadRequestFrom:(WKRReader *)r
{
    uint32_t navigationID = WKRReadU32(r);
    NSString *URLString = WKRReadString(r);
    NSString *method = WKRReadString(r);
    uint32_t bodyLength = 0;
    int noBody = 0;
    const uint8_t *body = WKRReadBytes(r, &bodyLength, &noBody);
    NSDictionary *headers = WKRReadHeaderFields(r);
    uint32_t cachePolicy = WKRReadU32(r);
    double timeout = WKRReadF64(r);
    NSURL *URL = URLString ? [NSURL URLWithString:URLString] : nil;
    if (r->failed || URL == nil) {
        return;
    }
    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:URL];
    if (method != nil) {
        request.HTTPMethod = method;
    }
    if (!noBody) {
        request.HTTPBody = [NSData dataWithBytes:body length:bodyLength];
    }
    request.allHTTPHeaderFields = headers;
    request.cachePolicy = (NSURLRequestCachePolicy)cachePolicy;
    if (timeout > 0) {
        request.timeoutInterval = timeout;
    }
    [self _navigation:[_modern loadRequest:request] hasID:navigationID];
}

- (void)_evaluateFrom:(WKRReader *)r
{
    uint32_t requestID = WKRReadU32(r);
    NSString *script = WKRReadString(r);
    if (r->failed || script == nil) {
        return;
    }
    [_modern evaluateJavaScript:script completionHandler:^(id result, NSError *error) {
        WKRWriter w;
        if (![self _begin:&w]) {
            return;
        }
        WKRWriteU32(&w, requestID);
        WKRWriteU32(&w, error ? 0 : 1);
        if (error) {
            WKRWriteString(&w, error.domain);
            WKRWriteI64(&w, error.code);
            WKRWriteString(&w, error.localizedDescription);
        } else {
            WKRWriteValue(&w, result);
        }
        [self _send:WKR_MSG_MODERN_EVALUATE_RESULT writer:&w];
    }];
}

- (void)handleMessage:(WKRMessage *)message
{
    WKRReader *r = &message->body;
    switch (message->msgID) {
    case WKR_MSG_VIEW_RESIZE:
    case WKR_MSG_FRAME_ACK:
    case WKR_MSG_VIEW_STATE:
        [super handleMessage:message];
        break;
    case WKR_MSG_MODERN_CONFIGURE:
        [self _configureFrom:r];
        break;
    case WKR_MSG_LOAD_REQUEST:
        [self _loadRequestFrom:r];
        break;
    case WKR_MSG_MODERN_LOAD_FILE: {
        uint32_t navigationID = WKRReadU32(r);
        NSString *file = WKRReadString(r);
        NSString *access = WKRReadString(r);
        NSURL *URL = file ? [NSURL URLWithString:file] : nil;
        NSURL *accessURL = access ? [NSURL URLWithString:access] : nil;
        if (!r->failed && URL.fileURL && accessURL.fileURL) {
            [self _navigation:[_modern loadFileURL:URL allowingReadAccessToURL:accessURL] hasID:navigationID];
        }
        break;
    }
    case WKR_MSG_LOAD_DATA: {
        uint32_t navigationID = WKRReadU32(r);
        uint32_t length = 0;
        int isNull = 0;
        const uint8_t *bytes = WKRReadBytes(r, &length, &isNull);
        NSString *MIMEType = WKRReadString(r);
        NSString *encodingName = WKRReadString(r);
        NSString *base = WKRReadString(r);
        if (r->failed) {
            break;
        }
        NSData *data = isNull ? [NSData data] : [NSData dataWithBytes:bytes length:length];
        [self _navigation:[_modern loadData:data MIMEType:MIMEType ?: @"text/html" characterEncodingName:encodingName ?: @"UTF-8"
                                    baseURL:[NSURL URLWithString:base ?: @"about:blank"]]
                    hasID:navigationID];
        break;
    }
    case WKR_MSG_STOP_LOADING:
        [_modern stopLoading];
        break;
    case WKR_MSG_RELOAD: {
        uint32_t navigationID = WKRReadU32(r);
        uint32_t fromOrigin = WKRReadU32(r);
        if (!r->failed) {
            [self _navigation:(fromOrigin ? [_modern reloadFromOrigin] : [_modern reload]) hasID:navigationID];
        }
        break;
    }
    case WKR_MSG_GO: {
        uint32_t navigationID = WKRReadU32(r);
        int32_t steps = WKRReadI32(r);
        if (!r->failed && steps != 0) {
            [self _navigation:(steps < 0 ? [_modern goBack] : [_modern goForward]) hasID:navigationID];
        }
        break;
    }
    case WKR_MSG_MODERN_EVALUATE:
        [self _evaluateFrom:r];
        break;
    case WKR_MSG_MODERN_POLICY_DECISION: {
        NSNumber *question = @(WKRReadU32(r));
        uint32_t allow = WKRReadU32(r);
        void (^handler)(BOOL) = r->failed ? nil : _policyQuestions[question];
        if (handler) {
            [_policyQuestions removeObjectForKey:question];
            handler(allow != 0);
        }
        break;
    }
    case WKR_MSG_MODERN_PANEL_RESULT: {
        NSNumber *question = @(WKRReadU32(r));
        uint32_t ok = WKRReadU32(r);
        NSString *text = WKRReadString(r);
        WKRPanelHandler handler = r->failed ? nil : _panelQuestions[question];
        if (handler) {
            [_panelQuestions removeObjectForKey:question];
            handler(ok != 0, text);
        }
        break;
    }
    default:
        WKRChannelReplyStatus(self.channel, message, WKR_STATUS_UNSUPPORTED);
        break;
    }
}

#pragma mark - Navigation delegate

- (uint32_t)_idOfNavigation:(WKNavigation *)navigation
{
    return navigation ? [[_navigationIDs objectForKey:navigation] unsignedIntValue] : 0;
}

- (void)_send:(uint32_t)msgID navigation:(WKNavigation *)navigation strings:(NSArray<NSString *> *)strings
{
    WKRWriter w;
    if (![self _begin:&w]) {
        return;
    }
    WKRWriteU32(&w, [self _idOfNavigation:navigation]);
    WKRWriteU32(&w, WKR_MAIN_FRAME_ID);
    for (NSString *string in strings) {
        WKRWriteString(&w, string);
    }
    [self _send:msgID writer:&w];
}

- (void)webView:(WKWebView *)webView didStartProvisionalNavigation:(WKNavigation *)navigation
{
    [self _send:WKR_MSG_DID_START_PROVISIONAL navigation:navigation strings:@[ webView.URL.absoluteString ?: @"" ]];
}

- (void)webView:(WKWebView *)webView didReceiveServerRedirectForProvisionalNavigation:(WKNavigation *)navigation
{
    [self _send:WKR_MSG_MODERN_DID_REDIRECT navigation:navigation strings:@[]];
}

- (void)webView:(WKWebView *)webView didCommitNavigation:(WKNavigation *)navigation
{
    // the MIME type is that of the response, which only the policy callback sees
    [self _send:WKR_MSG_DID_COMMIT navigation:navigation strings:@[ webView.URL.absoluteString ?: @"", @"" ]];
    [self setNeedsFrame];
}

- (void)webView:(WKWebView *)webView didFinishNavigation:(WKNavigation *)navigation
{
    [self _send:WKR_MSG_DID_FINISH navigation:navigation strings:@[]];
    if (navigation) {
        [_navigationIDs removeObjectForKey:navigation];
    }
    [self setNeedsFrame];
}

- (void)_navigation:(WKNavigation *)navigation didFail:(NSError *)error provisional:(BOOL)provisional
{
    WKRWriter w;
    if ([self _begin:&w]) {
        WKRWriteU32(&w, [self _idOfNavigation:navigation]);
        WKRWriteU32(&w, WKR_MAIN_FRAME_ID);
        WKRWriteU32(&w, provisional ? 1 : 0);
        WKRWriteString(&w, error.domain);
        WKRWriteI64(&w, error.code);
        WKRWriteString(&w, error.localizedDescription);
        id failingURL = error.userInfo[NSURLErrorFailingURLStringErrorKey];
        WKRWriteString(&w, [failingURL isKindOfClass:[NSString class]] ? failingURL : nil);
        [self _send:WKR_MSG_DID_FAIL writer:&w];
    }
    if (navigation) {
        [_navigationIDs removeObjectForKey:navigation];
    }
}

- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
    [self _navigation:navigation didFail:error provisional:YES];
}

- (void)webView:(WKWebView *)webView didFailNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
    [self _navigation:navigation didFail:error provisional:NO];
}

- (void)webViewWebContentProcessDidTerminate:(WKWebView *)webView
{
    WKRWriter w;
    if ([self _begin:&w]) {
        [self _send:WKR_MSG_MODERN_PROCESS_GONE writer:&w];
    }
}

static void writeAction(WKRWriter *w, WKNavigationAction *action)
{
    NSURLRequest *request = action.request;
    WKRWriteString(w, request.URL.absoluteString);
    WKRWriteString(w, request.HTTPMethod);
    WKRWriteI32(w, (int32_t)action.navigationType);
    WKRWriteU32(w, (uint32_t)action.modifierFlags);
    WKRWriteI32(w, (int32_t)action.buttonNumber);
    WKRWriteU32(w, action.sourceFrame.mainFrame ? 1 : 0);
    WKRWriteU32(w, action.targetFrame ? 1 : 0);
    WKRWriteU32(w, action.targetFrame.mainFrame ? 1 : 0);
    WKRWriteHeaderFields(w, request.allHTTPHeaderFields);
}

- (uint32_t)_addPolicyQuestion:(void (^)(BOOL allow))handler
{
    uint32_t question = ++gNextQuestionID;
    _policyQuestions[@(question)] = [handler copy];
    return question;
}

- (void)webView:(WKWebView *)webView decidePolicyForNavigationAction:(WKNavigationAction *)navigationAction
    decisionHandler:(void (^)(WKNavigationActionPolicy))decisionHandler
{
    WKRWriter w;
    if (![self _begin:&w]) {
        decisionHandler(WKNavigationActionPolicyCancel);
        return;
    }
    WKRWriteU32(&w, [self _addPolicyQuestion:^(BOOL allow) {
        decisionHandler(allow ? WKNavigationActionPolicyAllow : WKNavigationActionPolicyCancel);
    }]);
    writeAction(&w, navigationAction);
    [self _send:WKR_MSG_MODERN_POLICY_ACTION writer:&w];
}

- (void)webView:(WKWebView *)webView decidePolicyForNavigationResponse:(WKNavigationResponse *)navigationResponse
    decisionHandler:(void (^)(WKNavigationResponsePolicy))decisionHandler
{
    WKRWriter w;
    if (![self _begin:&w]) {
        decisionHandler(WKNavigationResponsePolicyCancel);
        return;
    }
    NSURLResponse *response = navigationResponse.response;
    NSHTTPURLResponse *HTTP = [response isKindOfClass:[NSHTTPURLResponse class]] ? (NSHTTPURLResponse *)response : nil;
    WKRWriteU32(&w, [self _addPolicyQuestion:^(BOOL allow) {
        decisionHandler(allow ? WKNavigationResponsePolicyAllow : WKNavigationResponsePolicyCancel);
    }]);
    WKRWriteString(&w, response.URL.absoluteString);
    WKRWriteString(&w, response.MIMEType);
    WKRWriteI64(&w, response.expectedContentLength);
    WKRWriteI32(&w, (int32_t)HTTP.statusCode);
    WKRWriteU32(&w, navigationResponse.forMainFrame ? 1 : 0);
    WKRWriteU32(&w, navigationResponse.canShowMIMEType ? 1 : 0);
    WKRWriteHeaderFields(&w, HTTP.allHeaderFields);
    [self _send:WKR_MSG_MODERN_POLICY_RESPONSE writer:&w];
}

#pragma mark - UI delegate

- (void)_runPanel:(uint32_t)kind message:(NSString *)message defaultText:(NSString *)defaultText
            frame:(WKFrameInfo *)frame handler:(WKRPanelHandler)handler
{
    WKRWriter w;
    if (![self _begin:&w]) {
        handler(NO, nil);
        return;
    }
    uint32_t question = ++gNextQuestionID;
    _panelQuestions[@(question)] = [handler copy];
    WKRWriteU32(&w, question);
    WKRWriteU32(&w, kind);
    WKRWriteString(&w, message);
    WKRWriteString(&w, defaultText);
    WKRWriteString(&w, frame.request.URL.absoluteString);
    WKRWriteU32(&w, frame.mainFrame ? 1 : 0);
    [self _send:WKR_MSG_MODERN_PANEL writer:&w];
}

- (void)webView:(WKWebView *)webView runJavaScriptAlertPanelWithMessage:(NSString *)message
    initiatedByFrame:(WKFrameInfo *)frame completionHandler:(void (^)(void))completionHandler
{
    [self _runPanel:WKR_PANEL_ALERT message:message defaultText:nil frame:frame handler:^(BOOL ok, NSString *text) {
        completionHandler();
    }];
}

- (void)webView:(WKWebView *)webView runJavaScriptConfirmPanelWithMessage:(NSString *)message
    initiatedByFrame:(WKFrameInfo *)frame completionHandler:(void (^)(BOOL))completionHandler
{
    [self _runPanel:WKR_PANEL_CONFIRM message:message defaultText:nil frame:frame handler:^(BOOL ok, NSString *text) {
        completionHandler(ok);
    }];
}

- (void)webView:(WKWebView *)webView runJavaScriptTextInputPanelWithPrompt:(NSString *)prompt
    defaultText:(NSString *)defaultText initiatedByFrame:(WKFrameInfo *)frame completionHandler:(void (^)(NSString *))completionHandler
{
    [self _runPanel:WKR_PANEL_PROMPT message:prompt defaultText:defaultText frame:frame handler:^(BOOL ok, NSString *text) {
        completionHandler(ok ? (text ?: @"") : nil);
    }];
}

- (WKWebView *)webView:(WKWebView *)webView createWebViewWithConfiguration:(WKWebViewConfiguration *)configuration
    forNavigationAction:(WKNavigationAction *)navigationAction windowFeatures:(WKWindowFeatures *)windowFeatures
{
    WKRWriter w;
    WKRMessage reply;
    WKRChannel *channel = self.channel;
    if (channel == NULL) {
        return nil;
    }
    uint32_t serial = WKRChannelBeginMessage(channel, &w, self.viewID, WKR_FLAG_WANTS_REPLY);
    writeAction(&w, navigationAction);
    NSNumber *features[4] = { windowFeatures.x, windowFeatures.y, windowFeatures.width, windowFeatures.height };
    for (int i = 0; i < 4; i++) {
        WKRWriteU32(&w, features[i] ? 1 : 0);
        WKRWriteF64(&w, features[i].doubleValue);
    }
    if (WKRChannelSendSync(channel, WKR_MSG_MODERN_CREATE_VIEW, &w, MACH_PORT_NULL, 0, serial,
                           WKRCreateViewTimeoutMS, &reply) != 0) {
        return nil;
    }
    int32_t status = WKRReadI32(&reply.body);
    uint32_t viewID = WKRReadU32(&reply.body);
    double width = WKRReadF64(&reply.body);
    double height = WKRReadF64(&reply.body);
    double scale = WKRReadF64(&reply.body);
    BOOL failed = reply.body.failed;
    WKRMessageDispose(&reply);
    if (failed || status != WKR_STATUS_OK || viewID == 0) {
        return nil;
    }
    gPendingConfiguration = configuration;
    WKRModernHostedView *child = [[WKRModernHostedView alloc] initWithChannel:channel viewID:viewID
        kind:WKR_VIEW_KIND_MODERN width:width height:height scale:scale frameName:nil groupName:nil];
    gPendingConfiguration = nil;
    WKRRunnerAddView(viewID, child);
    return child->_modern;
}

- (void)webViewDidClose:(WKWebView *)webView
{
    WKRWriter w;
    if ([self _begin:&w]) {
        [self _send:WKR_MSG_MODERN_DID_CLOSE writer:&w];
    }
}

#pragma mark - Script messages

- (void)userContentController:(WKUserContentController *)userContentController didReceiveScriptMessage:(WKScriptMessage *)message
{
    WKRWriter w;
    if (![self _begin:&w]) {
        return;
    }
    WKRWriteString(&w, message.name);
    WKRWriteValue(&w, message.body);
    WKRWriteString(&w, message.frameInfo.request.URL.absoluteString);
    WKRWriteU32(&w, message.frameInfo.mainFrame ? 1 : 0);
    [self _send:WKR_MSG_MODERN_SCRIPT_MESSAGE writer:&w];
}

@end
