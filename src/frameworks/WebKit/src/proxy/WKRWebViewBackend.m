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

#import "WKRWebViewBackend.h"

#if (!__LP64__ && !defined(__ppc__)) || defined(DARLING_WEBKIT_UIKIT)

#import "WKRClient.h"
#import "WKRWebViewValue.h"
#ifdef DARLING_WEBKIT_UIKIT
#import "WKRUIKitInput.h"
#import "../WKStoreInternal.h"
#import "../WKURLSchemeLoad.h"
#import <WebKit/WKURLSchemeHandler.h>
#import <UIKit/UIImage.h>
#import <UIKit/UIGraphicsImageContext.h>
#import <WebKit/WKSnapshotConfiguration.h>
#import <WebKit/WKBackForwardList.h>
#import <WebKit/WKBackForwardListItem.h>
#include "WKRSurface.h"
#include "WKRValue.h"
#include <limits.h>
#include <math.h>
#endif
#import <WebKit/WKError.h>
#import <WebKit/WKFrameInfo.h>
#import <WebKit/WKNavigationAction.h>
#import <WebKit/WKNavigationResponse.h>
#import <WebKit/WKPreferences.h>
#import <WebKit/WKUserScript.h>
#import <WebKit/WKWindowFeatures.h>

// The public classes of these objects declare nothing in this slice; the delegates get subclasses
// that answer the documented properties.

@interface WKRFrameInfo : WKFrameInfo {
@public
    BOOL mainFrame;
    NSURLRequest *request;
}
@end

@implementation WKRFrameInfo
- (BOOL)isMainFrame { return mainFrame; }
- (NSURLRequest *)request { return request; }
- (void)dealloc
{
    [request release];
    [super dealloc];
}
@end

static WKRFrameInfo *frameInfo(BOOL mainFrame, NSString *URLString)
{
    WKRFrameInfo *info = [[[WKRFrameInfo alloc] init] autorelease];
    NSURL *URL = URLString ? [NSURL URLWithString:URLString] : nil;
    info->mainFrame = mainFrame;
    info->request = URL ? [[NSURLRequest alloc] initWithURL:URL] : nil;
    return info;
}

@interface WKRNavigationAction : WKNavigationAction {
@public
    NSURLRequest *request;
    WKRFrameInfo *sourceFrame;
    WKRFrameInfo *targetFrame;
    NSInteger navigationType;
    NSUInteger modifierFlags;
    NSInteger buttonNumber;
}
@end

@implementation WKRNavigationAction
- (NSURLRequest *)request { return request; }
- (WKFrameInfo *)sourceFrame { return sourceFrame; }
- (WKFrameInfo *)targetFrame { return targetFrame; }
- (WKNavigationType)navigationType { return (WKNavigationType)navigationType; }
#ifdef DARLING_WEBKIT_UIKIT
- (UIKeyModifierFlags)modifierFlags { return (UIKeyModifierFlags)modifierFlags; }
- (UIEventButtonMask)buttonNumber {
    return buttonNumber == 0 ? UIEventButtonMaskPrimary : buttonNumber == 1 ? UIEventButtonMaskSecondary : 0;
}
#else
- (NSEventModifierFlags)modifierFlags { return modifierFlags; }
- (NSInteger)buttonNumber { return buttonNumber; }
#endif
- (void)dealloc
{
    [request release];
    [sourceFrame release];
    [targetFrame release];
    [super dealloc];
}
@end

@interface WKRNavigationResponse : WKNavigationResponse {
@public
    NSURLResponse *response;
    BOOL forMainFrame;
    BOOL canShowMIMEType;
}
@end

@implementation WKRNavigationResponse
- (NSURLResponse *)response { return response; }
- (BOOL)isForMainFrame { return forMainFrame; }
- (BOOL)canShowMIMEType { return canShowMIMEType; }
- (void)dealloc
{
    [response release];
    [super dealloc];
}
@end

@interface WKRWindowFeatures : WKWindowFeatures {
@public
    NSNumber *x, *y, *width, *height;
}
@end

@implementation WKRWindowFeatures
- (NSNumber *)x { return x; }
- (NSNumber *)y { return y; }
- (NSNumber *)width { return width; }
- (NSNumber *)height { return height; }
- (void)dealloc
{
    [x release];
    [y release];
    [width release];
    [height release];
    [super dealloc];
}
@end

static WKRNavigationAction *readNavigationAction(WKRReader *r)
{
    WKRNavigationAction *action = [[[WKRNavigationAction alloc] init] autorelease];
    NSString *URLString = WKRReadString(r);
    NSString *method = WKRReadString(r);
    int32_t type = WKRReadI32(r);
    uint32_t modifiers = WKRReadU32(r);
    int32_t button = WKRReadI32(r);
    uint32_t sourceMain = WKRReadU32(r);
    uint32_t hasTarget = WKRReadU32(r);
    uint32_t targetMain = WKRReadU32(r);
    NSDictionary *headers = WKRReadHeaderFields(r);
    NSURL *URL = URLString ? [NSURL URLWithString:URLString] : nil;
    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:URL];
    if (method != nil) {
        [request setHTTPMethod:method];
    }
    [request setAllHTTPHeaderFields:headers];
    action->request = [request copy];
    action->navigationType = type;
    action->modifierFlags = modifiers;
    action->buttonNumber = button;
    action->sourceFrame = [frameInfo(sourceMain != 0, nil) retain];
    action->targetFrame = hasTarget ? [frameInfo(targetMain != 0, nil) retain] : nil;
    return action;
}

@interface NSObject (WKRBackendAccess)
// implemented by the 32-bit WKWebView
- (id)_wkr_backend;
@end

#ifdef DARLING_WEBKIT_UIKIT
typedef void (^WKRSnapshotHandler)(CGImageRef frame, double scale);
#endif

@interface WKRWebViewBackend (Messages)
- (BOOL)handleModernMessage:(WKRMessage *)message;
- (void)sendConfiguration;
#ifdef DARLING_WEBKIT_UIKIT
- (void)_schemeTaskEnded:(uint32_t)taskID;
#endif
@end

#ifdef DARLING_WEBKIT_UIKIT
@interface WKWebViewConfiguration (WKRSchemes)
- (NSArray *)_wkr_urlSchemes;
@end

// What the handler delivers to one of its tasks goes to the runner. The task refers to this object
// weakly, so once it is released whatever the handler still sends is dropped.
@interface WKRSchemeTaskClient : NSObject <WKURLSchemeLoadClient> {
@public
    uint32_t taskID;
    uint32_t viewID;
    WKURLSchemeTaskImpl *task;
    id <WKURLSchemeHandler> handler;
    WKRWebViewBackend *backend;   // not retained: it owns us
}
@end

// Response data travels in messages of at most this size.
#define WKR_SCHEME_DATA_CHUNK (1024u * 1024u)

@implementation WKRSchemeTaskClient

- (void)dealloc
{
    [task release];
    [handler release];
    [super dealloc];
}

// Handlers may answer from any thread; messages are sent from the main one.
- (void)_onMain:(void (^)(void))block
{
    if ([NSThread isMainThread]) {
        block();
    } else {
        dispatch_async(dispatch_get_main_queue(), block);
    }
}

- (void)_send:(uint32_t)messageID body:(void (^)(WKRWriter *))body
{
    WKRChannel *channel = WKRClientCurrentChannel();
    if (channel != NULL && backend != nil) {
        WKRWriter w;
        WKRChannelBeginMessage(channel, &w, viewID, 0);
        WKRWriteU32(&w, taskID);
        if (body) {
            body(&w);
        }
        WKRChannelSend(channel, messageID, &w, MACH_PORT_NULL, 0);
    }
}

- (void)_ended
{
    [backend _schemeTaskEnded:taskID];
}

- (void)didReceiveResponse:(NSURLResponse *)response
{
    [self _onMain:^{
        [self _send:WKR_MSG_MODERN_SCHEME_RESPONSE body:^(WKRWriter *w) {
            WKRWriteResponse(w, response);
        }];
    }];
}

- (void)didReceiveData:(NSData *)data
{
    NSData *copy = [[data copy] autorelease];
    [self _onMain:^{
        NSUInteger offset = 0, length = [copy length];
        while (offset < length) {
            uint32_t part = (uint32_t)MIN(length - offset, (NSUInteger)WKR_SCHEME_DATA_CHUNK);
            [self _send:WKR_MSG_MODERN_SCHEME_DATA body:^(WKRWriter *w) {
                WKRWriteBytes(w, (const uint8_t *)[copy bytes] + offset, part);
            }];
            offset += part;
        }
    }];
}

- (void)didFinish
{
    [self _onMain:^{
        [self _send:WKR_MSG_MODERN_SCHEME_FINISH body:nil];
        [self _ended];
    }];
}

- (void)didFailWithError:(NSError *)error
{
    [self _onMain:^{
        [self _send:WKR_MSG_MODERN_SCHEME_FAIL body:^(WKRWriter *w) {
            WKRWriteError(w, error);
        }];
        [self _ended];
    }];
}

@end
#endif

@interface WKRRemoteView (WKRPrivateMethods)
- (uint32_t)_ensureRemoteView;
- (uint32_t)_nextNavigationID;
- (double)_backingScale;
@end

// What WKWebView needs of a remote view beyond loading URLs; a category, to reach the view ID.
@interface WKRRemoteView (WKRWebView)
- (uint32_t)wkr_viewID;
// Takes a view ID for a view the runner creates itself (a window the page opens).
- (uint32_t)wkr_adoptViewID;
@end

@implementation WKRRemoteView (WKRWebView)

- (uint32_t)wkr_viewID
{
    return _viewID;
}

- (uint32_t)wkr_adoptViewID
{
    if (_viewID != 0 || WKRClientCurrentChannel() == NULL) {
        return 0;
    }
    _viewID = WKRClientRegisterView(self);
    return _viewID;
}

@end

@interface WKRWebViewRemoteView : WKRRemoteView {
@public
    WKRWebViewBackend *backend;   // not retained: it owns us
}
@end

@implementation WKRWebViewRemoteView

// Every view the runner creates is configured before anything else is asked of it.
- (uint32_t)_ensureRemoteView
{
    BOOL created = ([self wkr_viewID] == 0);
    uint32_t viewID = [super _ensureRemoteView];
    if (created && viewID != 0) {
        [backend sendConfiguration];
#ifdef DARLING_WEBKIT_UIKIT
        WKRChannel *channel = WKRClientCurrentChannel();
        if (channel != NULL) {
            WKRWriter writer;
            WKRChannelBeginMessage(channel, &writer, viewID, 0);
            WKRChannelSend(channel, WKR_MSG_MODERN_OBSERVE_SCROLL, &writer, MACH_PORT_NULL, 0);
        }
#endif
    }
    return viewID;
}

- (void)handleMessage:(WKRMessage *)message
{
    if (![backend handleModernMessage:message]) {
        [super handleMessage:message];
    }
}

@end

// the request of a navigation that the view did not ask for
static NSURLRequest *noURLRequest;   // always nil

@implementation WKRWebViewBackend

+ (BOOL)isAvailable
{
    return [WKRRemoteView isAvailable];
}

- (id)initWithClient:(id <WKWebViewBackendClient>)client configuration:(WKWebViewConfiguration *)configuration
{
    self = [super init];
    if (self != nil) {
        _client = (id <WKWebViewRemoteBackendClient>)client;
        _view = (WKRHostView *)client;
        _configuration = [configuration retain];
        _navigations = [[NSMutableDictionary alloc] init];
        _evaluations = [[NSMutableDictionary alloc] init];
        _questions = [[NSMutableSet alloc] init];
#ifdef DARLING_WEBKIT_UIKIT
        _snapshots = [[NSMutableDictionary alloc] init];
#endif
        _remote = [[WKRWebViewRemoteView alloc] initWithHostView:_view owner:self kind:WKR_VIEW_KIND_MODERN
                                                       frameName:nil groupName:nil];
        _remote->backend = self;
#ifdef DARLING_WEBKIT_UIKIT
        WKWebsiteDataStore *store = [_configuration websiteDataStore];
        [_remote usePersistentDataStore:[store isPersistent] identifier:[[store _runnerDataStoreIdentifier] UUIDString]];
        [_remote useURLSchemes:[_configuration _wkr_urlSchemes]];
        _schemeTasks = [[NSMutableDictionary alloc] init];
#endif
        [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(userContentDidChange:)
                                                     name:WKRUserContentControllerDidChangeNotification object:nil];
    }
    return self;
}

- (void)dealloc
{
    [self invalidate];
    [_configuration release];
    [_navigations release];
    [_pageNavigation release];
    [_evaluations release];
    [_questions release];
#ifdef DARLING_WEBKIT_UIKIT
    [_snapshots release];
    [_schemeTasks release];
#endif
    [super dealloc];
}

- (void)invalidate
{
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [NSObject cancelPreviousPerformRequestsWithTarget:self];
#ifdef DARLING_WEBKIT_UIKIT
    [self _finishSnapshotsWithFrame:NULL scale:1];
    [self _dropSchemeTasks];
    NSArray *pending = [_evaluations allValues];
    [_evaluations removeAllObjects];
    for (void (^handler)(id, NSError *) in pending) {
        dispatch_async(dispatch_get_main_queue(), ^{
            handler(nil, [NSError errorWithDomain:WKErrorDomain code:WKErrorWebViewInvalidated userInfo:nil]);
        });
    }
#endif
    _client = nil;
    _view = nil;
    if (_remote != nil) {
        _remote->backend = nil;
        [_remote invalidate];
        [_remote release];
        _remote = nil;
    }
}

- (WKRChannel *)channel
{
    return [_remote wkr_viewID] != 0 ? WKRClientCurrentChannel() : NULL;
}

#pragma mark - Configuration

- (void)sendConfiguration
{
    WKRChannel *channel = [self channel];
    WKRWriter w;
    WKPreferences *preferences = [_configuration preferences];
    WKUserContentController *controller = [_configuration userContentController];
    NSMutableArray *scripts = [NSMutableArray array];
    for (WKUserScript *script in [controller userScripts]) {
        WKContentWorld *world = [script _contentWorld];
        if (world == nil || world == [WKContentWorld pageWorld]) {
            [scripts addObject:script];
        }
    }
    NSArray *names = [[controller scriptMessageHandlers] allKeys];
    NSUInteger i, count;

    if (channel == NULL || _view == nil) {
        return;
    }
    WKRChannelBeginMessage(channel, &w, [_remote wkr_viewID], 0);
    BOOL javaScript = [preferences javaScriptEnabled];
#ifdef DARLING_WEBKIT_UIKIT
    javaScript = javaScript && [[_configuration defaultWebpagePreferences] allowsContentJavaScript];
#endif
    WKRWriteU32(&w, javaScript ? 1 : 0);
    WKRWriteU32(&w, [preferences javaScriptCanOpenWindowsAutomatically] ? 1 : 0);
    WKRWriteF64(&w, (double)[preferences minimumFontSize]);
    WKRWriteString(&w, [(id)_view customUserAgent]);
    WKRWriteF64(&w, (double)[(id)_view pageZoom]);
    count = [scripts count];
    WKRWriteU32(&w, (uint32_t)count);
    for (i = 0; i < count; i++) {
        WKUserScript *script = [scripts objectAtIndex:i];
        WKRWriteString(&w, [script source]);
        WKRWriteU32(&w, (uint32_t)[script injectionTime]);
        WKRWriteU32(&w, [script isForMainFrameOnly] ? 1 : 0);
    }
    count = [names count];
    WKRWriteU32(&w, (uint32_t)count);
    for (i = 0; i < count; i++) {
        WKRWriteString(&w, [names objectAtIndex:i]);
    }
    WKRChannelSend(channel, WKR_MSG_MODERN_CONFIGURE, &w, MACH_PORT_NULL, 0);
}

- (void)configurationDidChange
{
    [self sendConfiguration];
}

- (void)userContentDidChange:(NSNotification *)notification
{
    if ([notification object] == [_configuration userContentController]) {
        [self sendConfiguration];
    }
}

#pragma mark - Display

#ifdef DARLING_WEBKIT_UIKIT

- (uint32_t)existingViewID
{
    return [_remote viewID];
}

static UIImage *snapshotFromFrame(CGImageRef frame, double scale, WKSnapshotConfiguration *options)
    API_AVAILABLE(macos(10.13), ios(11.0));

static UIImage *snapshotFromFrame(CGImageRef frame, double scale, WKSnapshotConfiguration *options)
{
    if (frame == NULL) {
        return nil;
    }
    CGRect bounds = CGRectMake(0, 0, CGImageGetWidth(frame), CGImageGetHeight(frame));
    CGRect crop = options ? [options rect] : CGRectNull;
    if (CGRectIsNull(crop)) {
        crop = bounds;
    } else {
        crop = CGRectIntersection(bounds, CGRectMake(crop.origin.x * scale, crop.origin.y * scale,
            crop.size.width * scale, crop.size.height * scale));
    }
    if (CGRectIsEmpty(crop)) {
        return nil;
    }
    CGImageRef image = CGImageCreateWithImageInRect(frame, crop);
    if (image == NULL) {
        return nil;
    }
    UIImage *snapshot = [UIImage imageWithCGImage:image scale:scale orientation:UIImageOrientationUp];
    CGFloat width = [[options snapshotWidth] doubleValue];
    if ([options snapshotWidth]) {
        CGFloat height = width * CGImageGetHeight(image) / CGImageGetWidth(image);
        if (width > 0 && height > 0 && width * scale <= WKR_SURFACE_MAX_PIXELS && height * scale <= WKR_SURFACE_MAX_PIXELS) {
            UIGraphicsBeginImageContextWithOptions(CGSizeMake(width, height), NO, scale);
            [snapshot drawInRect:CGRectMake(0, 0, width, height)];
            snapshot = UIGraphicsGetImageFromCurrentImageContext();
            UIGraphicsEndImageContext();
        } else {
            snapshot = nil;
        }
    }
    CGImageRelease(image);
    return snapshot;
}

- (void)_snapshotTimedOut:(NSNumber *)request {
    WKRSnapshotHandler completion = [[[_snapshots objectForKey:request] retain] autorelease];
    if (completion) {
        [_snapshots removeObjectForKey:request];
        completion(NULL, 1);
    }
}

- (void)_finishSnapshotsWithFrame:(CGImageRef)frame scale:(double)scale {
    NSArray *handlers = [_snapshots allValues];
    for (NSNumber *request in [_snapshots allKeys]) {
        [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(_snapshotTimedOut:) object:request];
    }
    [_snapshots removeAllObjects];
    for (WKRSnapshotHandler handler in handlers) {
        handler(frame, scale);
    }
}

- (void)remoteView:(WKRRemoteView *)view didPresentFrame:(CGImageRef)image scale:(CGFloat)scale {
    [self _finishSnapshotsWithFrame:image scale:scale];
}

- (void)takeSnapshotWithConfiguration:(WKSnapshotConfiguration *)configuration completionHandler:(void (^)(UIImage *, NSError *))handler
{
    if (!handler) {
        return;
    }
    WKSnapshotConfiguration *options = [configuration copy];
    WKRSnapshotHandler completion = ^(CGImageRef frame, double scale) {
        if (frame != NULL) {
            CGImageRetain(frame);
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            UIImage *snapshot = snapshotFromFrame(frame, scale, options);
            if (frame != NULL) {
                CGImageRelease(frame);
            }
            handler(snapshot, snapshot ? nil : [NSError errorWithDomain:WKErrorDomain code:WKErrorUnknown userInfo:nil]);
        });
    };
    if ([_remote viewID] == 0) {
        completion(NULL, 1);
    } else if (options && ![options afterScreenUpdates]) {
        completion([_remote currentFrameImage], [_remote currentFrameScale]);
    } else {
        NSNumber *request = [NSNumber numberWithUnsignedInt:++_nextRequestID];
        [_snapshots setObject:[[completion copy] autorelease] forKey:request];
        [self performSelector:@selector(_snapshotTimedOut:) withObject:request afterDelay:5];
    }
    [options release];
}

#else
- (void)drawRect:(NSRect)rect
{
    [_remote drawRect:rect];
}
#endif

- (void)hostViewGeometryDidChange
{
    [_remote hostViewGeometryDidChange];
}

#ifdef DARLING_WEBKIT_UIKIT
#pragma mark - URL scheme tasks

- (void)_schemeTaskEnded:(uint32_t)taskID
{
    [_schemeTasks removeObjectForKey:[NSNumber numberWithUnsignedInt:taskID]];
}

// The page is gone with the view or the runner: the handlers' answers have nowhere to go.
- (void)_dropSchemeTasks
{
    for (WKRSchemeTaskClient *client in [_schemeTasks allValues]) {
        client->backend = nil;
    }
    [_schemeTasks removeAllObjects];
}

- (void)_startSchemeTask:(uint32_t)taskID request:(NSURLRequest *)request
{
    id <WKURLSchemeHandler> handler = [_configuration urlSchemeHandlerForURLScheme:[[request URL] scheme]];
    if (handler == nil) {
        return;
    }
    WKRSchemeTaskClient *client = [[[WKRSchemeTaskClient alloc] init] autorelease];
    client->taskID = taskID;
    client->viewID = [_remote wkr_viewID];
    client->backend = self;
    client->handler = [handler retain];
    client->task = [[WKURLSchemeTaskImpl alloc] initWithRequest:request client:client];
    [_schemeTasks setObject:client forKey:[NSNumber numberWithUnsignedInt:taskID]];
    [handler webView:(WKWebView *)_view startURLSchemeTask:client->task];
}

- (void)_stopSchemeTask:(uint32_t)taskID
{
    NSNumber *key = [NSNumber numberWithUnsignedInt:taskID];
    WKRSchemeTaskClient *client = [[[_schemeTasks objectForKey:key] retain] autorelease];
    if (client != nil) {
        [_schemeTasks removeObjectForKey:key];
        [client->task cancel];
        [client->handler webView:(WKWebView *)_view stopURLSchemeTask:client->task];
    }
}
#endif

#pragma mark - Loading

- (void)_failToStart:(WKNavigation *)navigation
{
    NSURL *URL = [[navigation request] URL];
    NSMutableDictionary *userInfo = [NSMutableDictionary dictionaryWithObject:@"Could not connect to the server."
                                                                       forKey:NSLocalizedDescriptionKey];
    NSError *error;
    if (URL != nil) {
        [userInfo setObject:URL forKey:NSURLErrorFailingURLErrorKey];
        [userInfo setObject:[URL absoluteString] forKey:NSURLErrorFailingURLStringErrorKey];
    }
    error = [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorCannotConnectToHost userInfo:userInfo];
    [[self retain] autorelease];
    [_client backendDidStartProvisionalNavigation:navigation];
    [_client backendDidFailProvisionalNavigation:navigation error:error];
#ifndef DARLING_WEBKIT_UIKIT
    [_client backendDidChangeURL:nil loading:NO];
#endif
}

// LOAD_REQUEST with the whole request.
- (uint32_t)_sendRequest:(NSURLRequest *)request
{
    WKRWriter w;
    WKRChannel *channel;
    uint32_t navigationID, viewID;
    NSData *body = [request HTTPBody];

    viewID = [_remote _ensureRemoteView];
    channel = [self channel];
    if (viewID == 0 || channel == NULL) {
        return 0;
    }
    navigationID = [_remote _nextNavigationID];
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteU32(&w, navigationID);
    WKRWriteString(&w, [[request URL] absoluteString]);
    WKRWriteString(&w, [request HTTPMethod]);
    if (body != nil) {
        WKRWriteBytes(&w, [body length] ? [body bytes] : "", (uint32_t)[body length]);
    } else {
        WKRWriteNullBytes(&w);
    }
    WKRWriteHeaderFields(&w, [request allHTTPHeaderFields]);
    WKRWriteU32(&w, (uint32_t)[request cachePolicy]);
    WKRWriteF64(&w, (double)[request timeoutInterval]);
    return WKRChannelSend(channel, WKR_MSG_LOAD_REQUEST, &w, MACH_PORT_NULL, 0) == 0 ? navigationID : 0;
}

- (uint32_t)_sendFileURL:(NSURL *)URL readAccessURL:(NSURL *)readAccessURL
{
    WKRWriter w;
    WKRChannel *channel;
    uint32_t navigationID, viewID;

    viewID = [_remote _ensureRemoteView];
    channel = [self channel];
    if (viewID == 0 || channel == NULL) {
        return 0;
    }
    navigationID = [_remote _nextNavigationID];
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteU32(&w, navigationID);
    WKRWriteString(&w, [URL absoluteString]);
    WKRWriteString(&w, [readAccessURL absoluteString]);
    return WKRChannelSend(channel, WKR_MSG_MODERN_LOAD_FILE, &w, MACH_PORT_NULL, 0) == 0 ? navigationID : 0;
}

#ifdef DARLING_WEBKIT_UIKIT
- (uint32_t)_sendSimulatedNavigation:(WKNavigation *)navigation
{
    uint32_t viewID = [_remote ensureViewID];
    WKRChannel *channel = [self channel];
    NSData *data = [navigation contentData];
    if (!viewID || !channel || [data length] > WKR_BODY_MAX) {
        return 0;
    }
    uint32_t navigationID = [_remote _nextNavigationID];
    WKRWriter writer;
    WKRChannelBeginMessage(channel, &writer, viewID, 0);
    WKRWriteU32(&writer, navigationID);
    WKRWriteRequest(&writer, [navigation request], NO);
    WKRWriteResponse(&writer, [navigation simulatedResponse]);
    WKRWriteBytes(&writer, [data length] ? [data bytes] : "", (uint32_t)[data length]);
    return WKRChannelSend(channel, WKR_MSG_MODERN_SIMULATED_LOAD, &writer, MACH_PORT_NULL, 0) == 0 ? navigationID : 0;
}

- (void)_failUnsupportedSecuritySettings:(WKNavigation *)navigation
{
    WKErrorCode code = [_configuration limitsNavigationsToAppBoundDomains] ? WKErrorNavigationAppBoundDomain : WKErrorUnknown;
    NSError *error = [NSError errorWithDomain:WKErrorDomain code:code
        userInfo:[NSDictionary dictionaryWithObject:@"The runner cannot apply the requested navigation restrictions."
                                            forKey:NSLocalizedDescriptionKey]];
    [_client backendDidStartProvisionalNavigation:navigation];
    [_client backendDidFailProvisionalNavigation:navigation error:error];
}
#endif

- (void)startNavigation:(WKNavigation *)navigation
{
    uint32_t navigationID;
#ifdef DARLING_WEBKIT_UIKIT
    // A window running with stricter policies must not fall back to a less restricted context.
    WKWebpagePreferences *pagePreferences = [_configuration defaultWebpagePreferences];
    if ([_configuration limitsNavigationsToAppBoundDomains]
        || [[pagePreferences valueForKey:@"lockdownModeEnabled"] boolValue]
        || [[pagePreferences valueForKey:@"securityRestrictionMode"] integerValue]) {
        [self performSelector:@selector(_failUnsupportedSecuritySettings:) withObject:navigation afterDelay:0];
        return;
    }
#endif
    // preferences have no change notification: send what they are now
    [self sendConfiguration];
    if ([navigation wkr_steps] != 0) {
        navigationID = [_remote goBy:[navigation wkr_steps]];
    } else if ([navigation wkr_reload] != 0) {
        navigationID = [_remote reloadFromOrigin:([navigation wkr_reload] == 2)];
#ifdef DARLING_WEBKIT_UIKIT
    } else if ([navigation simulatedResponse] != nil) {
        navigationID = [self _sendSimulatedNavigation:navigation];
#endif
    } else if ([navigation contentData] != nil) {
        navigationID = [_remote loadData:[navigation contentData] MIMEType:[navigation contentMIMEType]
                            encodingName:[navigation contentEncodingName] baseURL:[[navigation request] URL]];
    } else if ([navigation wkr_readAccessURL] != nil) {
        navigationID = [self _sendFileURL:[[navigation request] URL] readAccessURL:[navigation wkr_readAccessURL]];
    } else {
        navigationID = [self _sendRequest:[navigation request]];
    }
    if (navigationID == 0) {
        [self performSelector:@selector(_failToStart:) withObject:navigation afterDelay:0];
        return;
    }
    [_navigations setObject:navigation forKey:[NSNumber numberWithUnsignedInt:navigationID]];
}

- (void)stopLoading
{
    [_remote stopLoading];
}

- (WKNavigation *)_historyNavigation:(int)steps
{
    WKNavigation *navigation;
    if (steps < 0 ? ![(id)_view canGoBack] : ![(id)_view canGoForward]) {
        return nil;
    }
    navigation = [[[WKNavigation alloc] initWithRequest:noURLRequest] autorelease];
    [navigation setWkr_steps:steps];
    return navigation;
}

- (WKNavigation *)goBack
{
    return [self _historyNavigation:-1];
}

- (WKNavigation *)goForward
{
    return [self _historyNavigation:1];
}

- (WKNavigation *)reload
{
    WKNavigation *navigation;
    if ([(id)_view URL] == nil) {
        return nil;
    }
    navigation = [[[WKNavigation alloc] initWithRequest:noURLRequest] autorelease];
    [navigation setWkr_reload:1];
    return navigation;
}

#ifdef DARLING_WEBKIT_UIKIT
- (WKNavigation *)goToBackForwardListItem:(WKBackForwardListItem *)item
{
    WKBackForwardList *history = [(WKWebView *)_view backForwardList];
    NSArray *back = [history backList];
    NSUInteger index = [back indexOfObjectIdenticalTo:item];
    if (index != NSNotFound && [back count] - index <= INT_MAX) {
        return [self _historyNavigation:-(int)([back count] - index)];
    }
    index = [[history forwardList] indexOfObjectIdenticalTo:item];
    return index < INT_MAX ? [self _historyNavigation:(int)index + 1] : nil;
}
#endif

#pragma mark - Script

- (void)evaluateJavaScript:(NSString *)script completionHandler:(void (^)(id, NSError *))completionHandler
{
    WKRWriter w;
    WKRChannel *channel;
    uint32_t viewID, requestID;
    int sent = 0;
    id handler = [[completionHandler copy] autorelease];

    viewID = [_remote _ensureRemoteView];
    channel = [self channel];
    if (++_nextRequestID == 0) {
        _nextRequestID = 1;
    }
    requestID = _nextRequestID;
    if (handler != nil) {
        [_evaluations setObject:handler forKey:[NSNumber numberWithUnsignedInt:requestID]];
    }
    if (viewID != 0 && channel != NULL) {
        WKRChannelBeginMessage(channel, &w, viewID, 0);
        WKRWriteU32(&w, requestID);
        WKRWriteString(&w, script);
        sent = (WKRChannelSend(channel, WKR_MSG_MODERN_EVALUATE, &w, MACH_PORT_NULL, 0) == 0);
    }
    if (!sent) {
        [self performSelector:@selector(_failEvaluation:) withObject:[NSNumber numberWithUnsignedInt:requestID] afterDelay:0];
    }
}

#ifdef DARLING_WEBKIT_UIKIT
static BOOL canSendScriptValue(id value, unsigned depth)
{
    if (depth >= WKR_VALUE_MAX_DEPTH - 1) {
        return NO;
    }
    if ([value isKindOfClass:[NSArray class]]) {
        for (id part in value) {
            if (!canSendScriptValue(part, depth + 1)) {
                return NO;
            }
        }
        return YES;
    }
    if ([value isKindOfClass:[NSDictionary class]]) {
        for (id key in value) {
            if (![key isKindOfClass:[NSString class]] || !canSendScriptValue([value objectForKey:key], depth + 1)) {
                return NO;
            }
        }
        return YES;
    }
    return value == nil || value == [NSNull null] || [value isKindOfClass:[NSString class]]
        || [value isKindOfClass:[NSNumber class]] || [value isKindOfClass:[NSDate class]];
}

- (void)_sendScript:(NSString *)script arguments:(NSDictionary *)arguments async:(BOOL)async
              frame:(WKFrameInfo *)frame world:(WKContentWorld *)world completionHandler:(void (^)(id, NSError *))handler
{
    if (frame || !canSendScriptValue(arguments, 0)) {
        if (handler) {
            WKErrorCode code = frame ? WKErrorJavaScriptInvalidFrameTarget : WKErrorJavaScriptExceptionOccurred;
            dispatch_async(dispatch_get_main_queue(), ^{
                handler(nil, [NSError errorWithDomain:WKErrorDomain code:code userInfo:nil]);
            });
        }
        return;
    }
    uint32_t viewID = [_remote ensureViewID];
    WKRChannel *channel = [self channel];
    if (++_nextRequestID == 0) {
        _nextRequestID = 1;
    }
    NSNumber *key = [NSNumber numberWithUnsignedInt:_nextRequestID];
    if (handler) {
        [_evaluations setObject:[[handler copy] autorelease] forKey:key];
    }

    BOOL sent = NO;
    if (viewID && channel) {
        uint32_t worldKind = world == [WKContentWorld pageWorld] ? 0
            : world == [WKContentWorld defaultClientWorld] ? 1 : 2;
        WKRWriter writer;
        WKRChannelBeginMessage(channel, &writer, viewID, 0);
        WKRWriteU32(&writer, _nextRequestID);
        WKRWriteU32(&writer, async);
        WKRWriteString(&writer, script);
        WKRWriteU32(&writer, worldKind);
        WKRWriteString(&writer, [world name]);
        WKRWriteValue(&writer, arguments);
        sent = WKRChannelSend(channel, WKR_MSG_MODERN_SCRIPT_IN_WORLD, &writer, MACH_PORT_NULL, 0) == 0;
    }
    if (!sent) {
        [self performSelector:@selector(_failEvaluation:) withObject:key afterDelay:0];
    }
}

- (void)evaluateJavaScript:(NSString *)script inFrame:(WKFrameInfo *)frame inContentWorld:(WKContentWorld *)world completionHandler:(void (^)(id, NSError *))handler
{
    [self _sendScript:script arguments:nil async:NO frame:frame world:world completionHandler:handler];
}

- (void)callAsyncJavaScript:(NSString *)script arguments:(NSDictionary *)arguments inFrame:(WKFrameInfo *)frame inContentWorld:(WKContentWorld *)world completionHandler:(void (^)(id, NSError *))handler
{
    [self _sendScript:script arguments:arguments async:YES frame:frame world:world completionHandler:handler];
}
#endif

- (void)_finishEvaluation:(NSNumber *)key result:(id)result error:(NSError *)error
{
    void (^handler)(id, NSError *) = [[[_evaluations objectForKey:key] retain] autorelease];
    if (handler != nil) {
        [_evaluations removeObjectForKey:key];
        handler(result, error);
    }
}

- (void)_failEvaluation:(NSNumber *)key
{
    [[self retain] autorelease];
    [self _finishEvaluation:key result:nil
                      error:[NSError errorWithDomain:WKErrorDomain code:WKErrorWebContentProcessTerminated userInfo:nil]];
}

#pragma mark - Questions

- (void)answerPolicyQuestion:(uint32_t)question allow:(BOOL)allow
{
    WKRWriter w;
    WKRChannel *channel = [self channel];
    NSNumber *key = [NSNumber numberWithUnsignedInt:question];
    // answered twice, or asked by a runner that is gone
    if (channel == NULL || ![_questions containsObject:key]) {
        return;
    }
    [_questions removeObject:key];
    WKRChannelBeginMessage(channel, &w, [_remote wkr_viewID], 0);
    WKRWriteU32(&w, question);
    WKRWriteU32(&w, allow ? 1 : 0);
    WKRChannelSend(channel, WKR_MSG_MODERN_POLICY_DECISION, &w, MACH_PORT_NULL, 0);
}

- (void)answerPanelQuestion:(uint32_t)question ok:(BOOL)ok text:(NSString *)text
{
    WKRWriter w;
    WKRChannel *channel = [self channel];
    NSNumber *key = [NSNumber numberWithUnsignedInt:question];
    if (channel == NULL || ![_questions containsObject:key]) {
        return;
    }
    [_questions removeObject:key];
    WKRChannelBeginMessage(channel, &w, [_remote wkr_viewID], 0);
    WKRWriteU32(&w, question);
    WKRWriteU32(&w, ok ? 1 : 0);
    WKRWriteString(&w, text);
    WKRChannelSend(channel, WKR_MSG_MODERN_PANEL_RESULT, &w, MACH_PORT_NULL, 0);
}

- (void)_createView:(WKRMessage *)message
{
    WKRReader *r = &message->body;
    WKRNavigationAction *action = readNavigationAction(r);
    WKRWindowFeatures *features = [[[WKRWindowFeatures alloc] init] autorelease];
    NSNumber *values[4];
    WKRChannel *channel;
    WKRWebViewBackend *child = nil;
    WKRHostView *childView = nil;
    uint32_t viewID = 0;
    NSSize size = NSZeroSize;
    double scale = 1.0;
    WKRWriter w;
    int i;

    for (i = 0; i < 4; i++) {
        uint32_t present = WKRReadU32(r);
        double value = WKRReadF64(r);
        values[i] = present ? [NSNumber numberWithDouble:value] : nil;
    }
    features->x = [values[0] retain];
    features->y = [values[1] retain];
    features->width = [values[2] retain];
    features->height = [values[3] retain];

    if (!r->failed) {
        childView = (WKRHostView *)[_client backendCreateWebViewForNavigationAction:action windowFeatures:features];
    }
    if (childView != nil && [childView respondsToSelector:@selector(_wkr_backend)]) {
        id candidate = [(id)childView _wkr_backend];
        if ([candidate isKindOfClass:[WKRWebViewBackend class]]) {
            child = candidate;
        }
    }
    if (child != nil) {
        viewID = [child->_remote wkr_adoptViewID];
        size = [childView bounds].size;
        scale = [child->_remote _backingScale];
    }
    // the delegate may have run a nested loop in which the runner died
    channel = WKRClientCurrentChannel();
    if (channel == NULL) {
        return;
    }
    WKRChannelBeginReply(channel, &w, message, r->failed ? WKR_STATUS_BAD_MESSAGE : WKR_STATUS_OK);
    WKRWriteU32(&w, viewID);
    WKRWriteF64(&w, (double)size.width);
    WKRWriteF64(&w, (double)size.height);
    WKRWriteF64(&w, scale);
    WKRChannelSend(channel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
    if (viewID != 0) {
        // queued behind the reply: handled once the runner has made the view
        [child sendConfiguration];
    }
}

#pragma mark - Messages

- (WKNavigation *)_navigationForID:(uint32_t)navigationID
{
    if (navigationID != 0) {
        return [_navigations objectForKey:[NSNumber numberWithUnsignedInt:navigationID]];
    }
    if (_pageNavigation == nil) {
        _pageNavigation = [[WKNavigation alloc] initWithRequest:noURLRequest];
    }
    return _pageNavigation;
}

- (void)_endNavigation:(uint32_t)navigationID
{
    if (navigationID != 0) {
        [_navigations removeObjectForKey:[NSNumber numberWithUnsignedInt:navigationID]];
    } else {
        [_pageNavigation release];
        _pageNavigation = nil;
    }
}

- (BOOL)handleModernMessage:(WKRMessage *)message
{
    WKRReader *r = &message->body;
    [[self retain] autorelease];
    switch (message->msgID) {
#ifdef DARLING_WEBKIT_UIKIT
    case WKR_MSG_MODERN_SCHEME_START: {
        uint32_t taskID = WKRReadU32(r);
        NSURLRequest *request = WKRReadRequest(r);
        if (!r->failed && request != nil) {
            [self _startSchemeTask:taskID request:request];
        }
        return YES;
    }
    case WKR_MSG_MODERN_SCHEME_STOP: {
        uint32_t taskID = WKRReadU32(r);
        if (!r->failed) {
            [self _stopSchemeTask:taskID];
        }
        return YES;
    }
    case WKR_MSG_MODERN_SCROLL_GEOMETRY: {
        double width = WKRReadF64(r);
        double height = WKRReadF64(r);
        double x = WKRReadF64(r);
        double y = WKRReadF64(r);
        if (!r->failed && isfinite(width) && isfinite(height) && isfinite(x) && isfinite(y)
            && width >= 0 && height >= 0) {
            WKRUIKitScrollView *scroll = (WKRUIKitScrollView *)[(WKWebView *)_view scrollView];
            [scroll applyPageContentSize:CGSizeMake(width, height) offset:CGPointMake(x, y)];
        }
        return YES;
    }
#endif
    case WKR_MSG_PROGRESS: {
        double progress = WKRReadF64(r);
        if (!r->failed) {
            [_client backendDidChangeEstimatedProgress:progress];
        }
        return YES;
    }
    case WKR_MSG_MODERN_STATE: {
        NSString *URLString = WKRReadString(r);
        uint32_t loading = WKRReadU32(r);
        if (!r->failed) {
            [_client backendDidChangeURL:(URLString ? [NSURL URLWithString:URLString] : nil) loading:(loading != 0)];
        }
        return YES;
    }
    case WKR_MSG_MODERN_DID_REDIRECT: {
        uint32_t navigationID = WKRReadU32(r);
        if (!r->failed) {
            [_client backendDidReceiveServerRedirectForNavigation:[self _navigationForID:navigationID]];
        }
        return YES;
    }
    case WKR_MSG_MODERN_EVALUATE_RESULT: {
        uint32_t requestID = WKRReadU32(r);
        uint32_t ok = WKRReadU32(r);
        id result = nil;
        NSError *error = nil;
        if (ok) {
            result = WKRReadValue(r);
        } else {
            NSString *domain = WKRReadString(r);
            int64_t code = WKRReadI64(r);
            NSString *description = WKRReadString(r);
            error = [NSError errorWithDomain:(domain ? domain : WKErrorDomain) code:(NSInteger)code
                                    userInfo:(description ? [NSDictionary dictionaryWithObject:description
                                                                                        forKey:NSLocalizedDescriptionKey] : nil)];
        }
        if (!r->failed) {
            [self _finishEvaluation:[NSNumber numberWithUnsignedInt:requestID] result:result error:error];
        }
        return YES;
    }
    case WKR_MSG_MODERN_POLICY_ACTION: {
        uint32_t question = WKRReadU32(r);
        WKRNavigationAction *action = readNavigationAction(r);
        if (!r->failed) {
            [_questions addObject:[NSNumber numberWithUnsignedInt:question]];
            [_client backendDecidePolicyForNavigationAction:action question:question];
        }
        return YES;
    }
    case WKR_MSG_MODERN_POLICY_RESPONSE: {
        uint32_t question = WKRReadU32(r);
        NSString *URLString = WKRReadString(r);
        NSString *MIMEType = WKRReadString(r);
        int64_t length = WKRReadI64(r);
        int32_t status = WKRReadI32(r);
        uint32_t mainFrame = WKRReadU32(r);
        uint32_t canShow = WKRReadU32(r);
        NSDictionary *headers = WKRReadHeaderFields(r);
        NSURL *URL = URLString ? [NSURL URLWithString:URLString] : nil;
        WKRNavigationResponse *response = [[[WKRNavigationResponse alloc] init] autorelease];
        if (r->failed) {
            return YES;
        }
        if (status != 0) {
            response->response = [[NSHTTPURLResponse alloc] initWithURL:URL statusCode:status HTTPVersion:@"HTTP/1.1"
                                                           headerFields:headers];
        } else {
            response->response = [[NSURLResponse alloc] initWithURL:URL MIMEType:MIMEType
                                              expectedContentLength:(NSInteger)length textEncodingName:nil];
        }
        response->forMainFrame = (mainFrame != 0);
        response->canShowMIMEType = (canShow != 0);
        [_questions addObject:[NSNumber numberWithUnsignedInt:question]];
        [_client backendDecidePolicyForNavigationResponse:response canShowMIMEType:(canShow != 0) question:question];
        return YES;
    }
    case WKR_MSG_MODERN_PANEL: {
        uint32_t question = WKRReadU32(r);
        uint32_t kind = WKRReadU32(r);
        NSString *text = WKRReadString(r);
        NSString *defaultText = WKRReadString(r);
        NSString *frameURL = WKRReadString(r);
        uint32_t mainFrame = WKRReadU32(r);
        if (!r->failed) {
            [_questions addObject:[NSNumber numberWithUnsignedInt:question]];
            [_client backendRunPanel:kind message:(text ? text : @"") defaultText:defaultText
                               frame:frameInfo(mainFrame != 0, frameURL) question:question];
        }
        return YES;
    }
    case WKR_MSG_MODERN_SCRIPT_MESSAGE: {
        NSString *name = WKRReadString(r);
        id body = WKRReadValue(r);
        NSString *frameURL = WKRReadString(r);
        uint32_t mainFrame = WKRReadU32(r);
        if (!r->failed && name != nil && body != nil) {
            [_client backendDidReceiveScriptMessageBody:body name:name frameInfo:frameInfo(mainFrame != 0, frameURL)];
        }
        return YES;
    }
    case WKR_MSG_MODERN_CREATE_VIEW:
        [self _createView:message];
        return YES;
    case WKR_MSG_MODERN_DID_CLOSE:
        [_client backendDidClose];
        return YES;
    case WKR_MSG_MODERN_PROCESS_GONE:
        [_questions removeAllObjects];
        [_client backendWebContentProcessDidTerminate];
        return YES;
    default:
        return NO;
    }
}

#pragma mark - WKRRemoteViewOwner

- (void)remoteView:(WKRRemoteView *)view didStartProvisionalNavigation:(uint32_t)navigationID URL:(NSString *)URL
{
    if (navigationID == 0) {
        [self _endNavigation:0];
    }
    [_client backendDidStartProvisionalNavigation:[self _navigationForID:navigationID]];
}

- (void)remoteView:(WKRRemoteView *)view didCommitNavigation:(uint32_t)navigationID URL:(NSString *)URL MIMEType:(NSString *)MIMEType
{
    [_client backendDidCommitNavigation:[self _navigationForID:navigationID]
                                    URL:(URL ? [NSURL URLWithString:URL] : nil)];
}

- (void)remoteView:(WKRRemoteView *)view didFinishNavigation:(uint32_t)navigationID
{
    WKNavigation *navigation = [[[self _navigationForID:navigationID] retain] autorelease];
    [[self retain] autorelease];
    [self _endNavigation:navigationID];
    [_client backendDidFinishNavigation:navigation];
}

- (void)remoteView:(WKRRemoteView *)view didFailNavigation:(uint32_t)navigationID error:(NSError *)error provisional:(BOOL)provisional
{
    WKNavigation *navigation = [[[self _navigationForID:navigationID] retain] autorelease];
    [[self retain] autorelease];
    [self _endNavigation:navigationID];
    if (provisional) {
        [_client backendDidFailProvisionalNavigation:navigation error:error];
    } else {
        [_client backendDidFailNavigation:navigation error:error];
    }
}

- (void)remoteView:(WKRRemoteView *)view didReceiveTitle:(NSString *)title
{
    [_client backendDidChangeTitle:title];
}

- (void)remoteView:(WKRRemoteView *)view canGoBack:(BOOL)canGoBack canGoForward:(BOOL)canGoForward
{
    [_client backendDidChangeCanGoBack:canGoBack canGoForward:canGoForward];
}

// The runner died: pending evaluations fail, questions are moot, and the delegate learns that the
// content process ended.
- (void)remoteViewDidDisconnect:(WKRRemoteView *)view
{
    NSArray *keys = [_evaluations allKeys];
    NSUInteger i, count = [keys count];
    [[self retain] autorelease];
    [_questions removeAllObjects];
#ifdef DARLING_WEBKIT_UIKIT
    [self _finishSnapshotsWithFrame:NULL scale:1];
    [self _dropSchemeTasks];
#endif
    [_navigations removeAllObjects];
    [self _endNavigation:0];
    for (i = 0; i < count; i++) {
        [self _failEvaluation:[keys objectAtIndex:i]];
    }
    [_client backendDidChangeURL:[(id)_view URL] loading:NO];
    [_client backendDidChangeEstimatedProgress:0];
    [_client backendDidChangeCanGoBack:NO canGoForward:NO];
    [_client backendWebContentProcessDidTerminate];
}

@end

#endif
