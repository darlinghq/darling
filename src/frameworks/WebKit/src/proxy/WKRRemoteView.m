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

#import "WKRRemoteView.h"
#import "WKRClient.h"
#ifdef DARLING_WEBKIT_UIKIT
#import <UIKit/UIApplication.h>
#import <UIKit/UIScreen.h>
#import <UIKit/UIWindow.h>
#import "WKRUIKitInput.h"
#else
#import "WKRScript.h"
#import "WKRInput.h"
#endif
#include "WKRSurface.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

// How long a request that the runner must answer may take (creating a view loads WebKit in it).
#define WKR_SYNC_TIMEOUT_MS 10000u
// How often the host view is looked at for changes nothing tells of (its window ordered out).
#define WKR_STATE_INTERVAL 0.5

// -[WebView drawsBackground]; a host view without it draws a background.
#ifdef DARLING_WEBKIT_UIKIT
@interface UIView (WKRHostViewBackground)
#else
@interface NSView (WKRHostViewBackground)
#endif
- (BOOL)drawsBackground;
@end

static NSString *stringFromReader(WKRReader *r)
{
    char *utf8 = WKRReadCStringCopy(r);
    NSString *string = nil;
    if (utf8 != NULL) {
        string = [NSString stringWithUTF8String:utf8];
        free(utf8);
    }
    return string;
}

static void writeString(WKRWriter *w, NSString *string)
{
    const char *utf8 = string ? [string UTF8String] : NULL;
    WKRWriteCString(w, utf8);
}

@implementation WKRRemoteView

+ (BOOL)isAvailable
{
    return WKRClientRunnerInstalled();
}

- (id)initWithHostView:(WKRHostView *)hostView owner:(id)owner kind:(uint32_t)kind
             frameName:(NSString *)frameName groupName:(NSString *)groupName
{
    self = [super init];
    if (self != nil) {
        _hostView = hostView;
        _owner = owner;
        _kind = kind;
        _frameName = [frameName copy];
        _groupName = [groupName copy];
    }
    return self;
}

- (void)dealloc
{
    [self invalidate];
    [_frameName release];
    [_groupName release];
#ifdef DARLING_WEBKIT_UIKIT
    [_dataStoreIdentifier release];
    [_urlSchemes release];
#endif
    [super dealloc];
}

static void unmapSurface(WKRMappedSurface *surface)
{
    if (surface->address != 0) {
        vm_deallocate(mach_task_self(), surface->address, surface->size);
    }
    memset(surface, 0, sizeof(*surface));
}

- (void)_unmapSurfaces
{
    unmapSurface(&_shown);
    unmapSurface(&_next);
    _front = 0;
#ifdef DARLING_WEBKIT_UIKIT
    if (_frameImage != NULL) {
        CGImageRelease(_frameImage);
        _frameImage = NULL;
    }
#endif
}

- (BOOL)_isHostVisible
{
#ifdef DARLING_WEBKIT_UIKIT
    if ([_hostView window] == nil) {
        return NO;
    }
    for (UIView *view = _hostView; view != nil; view = [view superview]) {
        if ([view isHidden] || [view alpha] <= 0) {
            return NO;
        }
    }
    return YES;
#else
    NSWindow *window = [_hostView window];
    return window != nil && [window isVisible] && ![window isMiniaturized] && ![_hostView isHiddenOrHasHiddenAncestor];
#endif
}

- (BOOL)_hostDrawsBackground
{
    if ([_hostView respondsToSelector:@selector(drawsBackground)]) {
        return [_hostView drawsBackground];
    }
    return YES;
}

- (double)_backingScale
{
#ifdef DARLING_WEBKIT_UIKIT
    UIScreen *screen = [[_hostView window] screen];
    return screen != nil ? [screen scale] : [_hostView contentScaleFactor];
#else
    NSWindow *window = [_hostView window];
    if (window != nil && [window respondsToSelector:@selector(backingScaleFactor)]) {
        double scale = (double)[window backingScaleFactor];
        if (scale > 0) {
            return scale;
        }
    }
    return 1.0;
#endif
}

// The view in the runner, created (and the runner started) if needed. 0 if there is no runner.
- (uint32_t)_ensureRemoteView
{
    WKRChannel *channel;
    WKRWriter w;
    WKRMessage reply;
    uint32_t viewID, serial;
    NSRect bounds;
    int ok;

    if (_viewID != 0) {
        return _viewID;
    }
    channel = WKRClientChannel();
    if (channel == NULL) {
        return 0;
    }
    viewID = WKRClientRegisterView(self);
    bounds = [_hostView bounds];
    serial = WKRChannelBeginMessage(channel, &w, viewID, WKR_FLAG_WANTS_REPLY);
    WKRWriteU32(&w, _kind);
    WKRWriteF64(&w, (double)bounds.size.width);
    WKRWriteF64(&w, (double)bounds.size.height);
    WKRWriteF64(&w, [self _backingScale]);
    writeString(&w, _frameName);
    writeString(&w, _groupName);
#ifdef DARLING_WEBKIT_UIKIT
    uint32_t messageID = WKR_MSG_VIEW_CREATE_CATALYST;
    WKRWriteU32(&w, _persistentDataStore);
    writeString(&w, _dataStoreIdentifier);
    if (_kind == WKR_VIEW_KIND_MODERN) {
        WKRWriteU32(&w, (uint32_t)[_urlSchemes count]);
        for (NSString *scheme in _urlSchemes) {
            writeString(&w, scheme);
        }
    }
#else
    uint32_t messageID = WKR_MSG_VIEW_CREATE;
#endif
    if (WKRChannelSendSync(channel, messageID, &w, MACH_PORT_NULL, 0, serial, WKR_SYNC_TIMEOUT_MS, &reply) != 0) {
        WKRClientUnregisterView(viewID);
        return 0;
    }
    ok = (WKRReadI32(&reply.body) == WKR_STATUS_OK && !reply.body.failed);
    WKRMessageDispose(&reply);
    if (!ok) {
        WKRClientUnregisterView(viewID);
        return 0;
    }
    _viewID = viewID;

    // what the runner assumes of a new view
    _sentSize = bounds.size;
    _sentScale = [self _backingScale];
    _sentVisible = YES;
#ifdef DARLING_WEBKIT_UIKIT
    _sentKeyWindow = YES;
    _sentActive = YES;
#endif
    _sentDrawsBackground = YES;
    [self _syncHostState];
    _stateTimer = [NSTimer timerWithTimeInterval:WKR_STATE_INTERVAL target:self selector:@selector(_stateTimerFired:)
                                        userInfo:nil repeats:YES];
    [[NSRunLoop currentRunLoop] addTimer:_stateTimer forMode:NSRunLoopCommonModes];
    return _viewID;
}

- (id)owner
{
    return _owner;
}

- (uint32_t)viewID
{
    return _viewID;
}

- (uint32_t)ensureViewID
{
    return [self _ensureRemoteView];
}

// The timer retains the view until -invalidate or the runner's death.
- (void)_stopStateTimer
{
    [_stateTimer invalidate];
    _stateTimer = nil;
}

- (void)_stateTimerFired:(NSTimer *)timer
{
    (void)timer;
    [self _syncHostState];
}

// Tells the runner what changed about the host view since it was last told.
- (void)_syncHostState
{
    WKRWriter w;
    NSRect bounds;
    double scale;
    BOOL visible, drawsBackground;
    WKRChannel *channel = _viewID ? WKRClientCurrentChannel() : NULL;
    if (channel == NULL) {
        return;
    }
    bounds = [_hostView bounds];
    scale = [self _backingScale];
    visible = [self _isHostVisible];
    drawsBackground = [self _hostDrawsBackground];

    if (!NSEqualSizes(bounds.size, _sentSize) || scale != _sentScale) {
        _sentSize = bounds.size;
        _sentScale = scale;
        WKRChannelBeginMessage(channel, &w, _viewID, 0);
        WKRWriteF64(&w, (double)bounds.size.width);
        WKRWriteF64(&w, (double)bounds.size.height);
        WKRWriteF64(&w, scale);
        WKRChannelSend(channel, WKR_MSG_VIEW_RESIZE, &w, MACH_PORT_NULL, 0);
    }
#ifdef DARLING_WEBKIT_UIKIT
    BOOL keyWindow = [[_hostView window] isKeyWindow];
    BOOL active = [[UIApplication sharedApplication] applicationState] == UIApplicationStateActive;
    if (visible != _sentVisible || keyWindow != _sentKeyWindow || active != _sentActive) {
        _sentKeyWindow = keyWindow;
        _sentActive = active;
#else
    if (visible != _sentVisible) {
        BOOL keyWindow = [[_hostView window] isKeyWindow];
        BOOL active = [NSApp isActive];
#endif
        _sentVisible = visible;
        WKRChannelBeginMessage(channel, &w, _viewID, 0);
        WKRWriteU32(&w, visible ? 1 : 0);
        WKRWriteU32(&w, keyWindow ? 1 : 0);
        WKRWriteU32(&w, active ? 1 : 0);
        WKRChannelSend(channel, WKR_MSG_VIEW_STATE, &w, MACH_PORT_NULL, 0);
    }
    if (drawsBackground != _sentDrawsBackground) {
        _sentDrawsBackground = drawsBackground;
        WKRChannelBeginMessage(channel, &w, _viewID, 0);
        WKRWriteU32(&w, drawsBackground ? 1 : 0);
        WKRChannelSend(channel, WKR_MSG_VIEW_DRAWS_BACKGROUND, &w, MACH_PORT_NULL, 0);
    }
}

- (uint32_t)_nextNavigationID
{
    if (++_nextNavigationID == 0) {
        _nextNavigationID = 1;
    }
    return _nextNavigationID;
}

- (uint32_t)loadURLString:(NSString *)URLString
{
    WKRWriter w;
    uint32_t navigationID;
    WKRChannel *channel;
    if (URLString == nil || [self _ensureRemoteView] == 0) {
        return 0;
    }
    channel = WKRClientCurrentChannel();
    navigationID = [self _nextNavigationID];
    WKRChannelBeginMessage(channel, &w, _viewID, 0);
    WKRWriteU32(&w, navigationID);
    writeString(&w, URLString);
    // the rest of an NSURLRequest (method, body, headers, cache policy, timeout): WP-B
    WKRWriteNullBytes(&w);
    WKRWriteNullBytes(&w);
    WKRWriteU32(&w, 0);
    WKRWriteU32(&w, 0);
    WKRWriteF64(&w, 0);
    if (WKRChannelSend(channel, WKR_MSG_LOAD_REQUEST, &w, MACH_PORT_NULL, 0) != 0) {
        return 0;
    }
    return navigationID;
}

- (uint32_t)loadData:(NSData *)data MIMEType:(NSString *)MIMEType encodingName:(NSString *)encodingName baseURL:(NSURL *)baseURL
{
    WKRWriter w;
    uint32_t navigationID;
    WKRChannel *channel;
    if ([self _ensureRemoteView] == 0) {
        return 0;
    }
    channel = WKRClientCurrentChannel();
    navigationID = [self _nextNavigationID];
    WKRChannelBeginMessage(channel, &w, _viewID, 0);
    WKRWriteU32(&w, navigationID);
    WKRWriteBytes(&w, data ? [data bytes] : "", data ? (uint32_t)[data length] : 0);
    writeString(&w, MIMEType);
    writeString(&w, encodingName);
    writeString(&w, baseURL ? [baseURL absoluteString] : nil);
    if (WKRChannelSend(channel, WKR_MSG_LOAD_DATA, &w, MACH_PORT_NULL, 0) != 0) {
        return 0;
    }
    return navigationID;
}

- (uint32_t)reloadFromOrigin:(BOOL)fromOrigin
{
    WKRWriter w;
    uint32_t navigationID;
    WKRChannel *channel = _viewID ? WKRClientCurrentChannel() : NULL;
    if (channel == NULL) {
        return 0;
    }
    navigationID = [self _nextNavigationID];
    WKRChannelBeginMessage(channel, &w, _viewID, 0);
    WKRWriteU32(&w, navigationID);
    WKRWriteU32(&w, fromOrigin ? 1 : 0);
    return WKRChannelSend(channel, WKR_MSG_RELOAD, &w, MACH_PORT_NULL, 0) == 0 ? navigationID : 0;
}

- (uint32_t)goBy:(int)steps
{
    WKRWriter w;
    uint32_t navigationID;
    WKRChannel *channel = _viewID ? WKRClientCurrentChannel() : NULL;
    if (channel == NULL || steps == 0) {
        return 0;
    }
    navigationID = [self _nextNavigationID];
    WKRChannelBeginMessage(channel, &w, _viewID, 0);
    WKRWriteU32(&w, navigationID);
    WKRWriteI32(&w, steps);
    return WKRChannelSend(channel, WKR_MSG_GO, &w, MACH_PORT_NULL, 0) == 0 ? navigationID : 0;
}

- (void)stopLoading
{
    WKRWriter w;
    WKRChannel *channel = _viewID ? WKRClientCurrentChannel() : NULL;
    if (channel == NULL) {
        return;
    }
    WKRChannelBeginMessage(channel, &w, _viewID, 0);
    WKRChannelSend(channel, WKR_MSG_STOP_LOADING, &w, MACH_PORT_NULL, 0);
}

- (void)hostViewGeometryDidChange
{
    [self _syncHostState];
}

- (void)_acknowledgeFrame:(uint32_t)serial surfaceID:(uint32_t)surfaceID
{
    WKRWriter w;
    WKRChannel *channel = _viewID ? WKRClientCurrentChannel() : NULL;
    if (channel == NULL) {
        return;
    }
    WKRChannelBeginMessage(channel, &w, _viewID, 0);
    WKRWriteU32(&w, surfaceID);
    WKRWriteU32(&w, serial);
    WKRChannelSend(channel, WKR_MSG_FRAME_ACK, &w, MACH_PORT_NULL, 0);
}

#ifdef DARLING_WEBKIT_UIKIT

- (void)usePersistentDataStore:(BOOL)persistent identifier:(NSString *)identifier
{
    _persistentDataStore = persistent;
    NSString *copy = [identifier copy];
    [_dataStoreIdentifier release];
    _dataStoreIdentifier = copy;
}

- (void)useURLSchemes:(NSArray *)schemes
{
    NSArray *copy = [schemes copy];
    [_urlSchemes release];
    _urlSchemes = copy;
}

- (CGImageRef)currentFrameImage { return _frameImage; }
- (double)currentFrameScale { return _shown.scale; }

- (void)_presentFrame
{
    // Core Animation may use the image after the runner reuses its buffer.
    CFDataRef data = CFDataCreate(kCFAllocatorDefault,
        (const UInt8 *)(_shown.address + _front * _shown.distance), (CFIndex)_shown.stride * _shown.height);
    if (data == NULL) {
        return;
    }
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
    CFRelease(data);
    if (provider == NULL) {
        return;
    }
    CGColorSpaceRef colors = CGColorSpaceCreateDeviceRGB();
    CGImageRef image = CGImageCreate(_shown.width, _shown.height, 8, 32, _shown.stride, colors,
        kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little, provider, NULL, false,
        kCGRenderingIntentDefault);
    CGColorSpaceRelease(colors);
    CGDataProviderRelease(provider);
    if (image != NULL) {
        if (_frameImage != NULL) {
            CGImageRelease(_frameImage);
        }
        _frameImage = image;
        WKRUIKitPresentFrame(_hostView, image, _shown.scale);
        [_owner remoteView:self didPresentFrame:image scale:_shown.scale];
    }
}

#else
- (void)drawRect:(NSRect)rect
{
    CGContextRef context;
    CGColorSpaceRef colorSpace;
    CGDataProviderRef provider;
    CGImageRef image;
    NSRect bounds = [_hostView bounds];
    CGFloat width, height;
    (void)rect;

    [self _syncHostState];
    if (_shown.address == 0) {
        return;
    }
    context = (CGContextRef)[[NSGraphicsContext currentContext] graphicsPort];
    if (context == NULL) {
        return;
    }
    provider = CGDataProviderCreateWithData(NULL, (const void *)(_shown.address + _front * _shown.distance),
                                            (size_t)_shown.stride * _shown.height, NULL);
    colorSpace = CGColorSpaceCreateDeviceRGB();
    image = CGImageCreate(_shown.width, _shown.height, 8, 32, _shown.stride, colorSpace,
                          kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little, provider, NULL, false,
                          kCGRenderingIntentDefault);
    CGColorSpaceRelease(colorSpace);
    CGDataProviderRelease(provider);
    if (image == NULL) {
        return;
    }
    // At the frame's own size from the top left, not stretched while a resize is under way.
    width = (CGFloat)(_shown.width / _shown.scale);
    height = (CGFloat)(_shown.height / _shown.scale);
    CGContextSaveGState(context);
    if ([_hostView isFlipped]) {
        // the image's first row is the top of the page
        CGContextTranslateCTM(context, bounds.origin.x, bounds.origin.y + height);
        CGContextScaleCTM(context, 1, -1);
        CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
    } else {
        CGContextDrawImage(context, CGRectMake(bounds.origin.x, NSMaxY(bounds) - height, width, height), image);
    }
    CGContextRestoreGState(context);
    CGImageRelease(image);
}
#endif

- (void)_handleSurface:(WKRMessage *)message
{
    WKRReader *r = &message->body;
    uint32_t surfaceID = WKRReadU32(r);
    uint32_t width = WKRReadU32(r);
    uint32_t height = WKRReadU32(r);
    uint32_t stride = WKRReadU32(r);
    uint64_t size = WKRReadU64(r);
    double scale = WKRReadF64(r);
    uint64_t distance = WKRReadU64(r);
    vm_address_t address = 0;

    if (r->failed || message->port == MACH_PORT_NULL || !WKRSurfaceLayoutIsValid(width, height, stride, size, distance)
        || size > (uint64_t)(vm_size_t)-1) {
        return;
    }
    if (vm_map(mach_task_self(), &address, (vm_size_t)size, 0, VM_FLAGS_ANYWHERE, message->port, 0, FALSE,
               VM_PROT_READ, VM_PROT_READ, VM_INHERIT_NONE) != KERN_SUCCESS) {
        return;
    }
    unmapSurface(&_next);
    _next.address = address;
    _next.size = (vm_size_t)size;
    _next.distance = (vm_size_t)distance;
    _next.surfaceID = surfaceID;
    _next.width = width;
    _next.height = height;
    _next.stride = stride;
    _next.scale = WKRSurfaceScale(scale);
}

- (void)_handleFrameReady:(WKRMessage *)message
{
    WKRReader *r = &message->body;
    uint32_t surfaceID = WKRReadU32(r);
    uint32_t serial = WKRReadU32(r);
    double x, y, width, height;
    uint32_t buffer;
#ifndef DARLING_WEBKIT_UIKIT
    NSRect damage, bounds;
#endif
    WKRReadRect(r, &x, &y, &width, &height);
    buffer = WKRReadU32(r);
    if (r->failed || buffer > 1) {
        return;
    }
#ifndef DARLING_WEBKIT_UIKIT
    bounds = [_hostView bounds];
    damage = NSMakeRect((CGFloat)x, (CGFloat)y, (CGFloat)width, (CGFloat)height);
#endif
    if (_next.address != 0 && surfaceID == _next.surfaceID) {
        unmapSurface(&_shown);
        _shown = _next;
        memset(&_next, 0, sizeof(_next));
#ifndef DARLING_WEBKIT_UIKIT
        damage = NSMakeRect(0, 0, NSWidth(bounds), NSHeight(bounds));
#endif
    } else if (_shown.address == 0 || surfaceID != _shown.surfaceID) {
        return;
    }
    _front = buffer;
#ifdef DARLING_WEBKIT_UIKIT
    [self _presentFrame];
#else
    // the damage has its origin at the top left
    if (![_hostView isFlipped]) {
        damage.origin.y = NSHeight(bounds) - NSMaxY(damage);
    }
    damage.origin.x += bounds.origin.x;
    damage.origin.y += bounds.origin.y;
    [_hostView setNeedsDisplayInRect:damage];
#endif
    // From now on only the new buffer is read here: the runner may write the other one.
    [self _acknowledgeFrame:serial surfaceID:surfaceID];
}

- (void)_handleFailure:(WKRMessage *)message navigationID:(uint32_t)navigationID
{
    WKRReader *r = &message->body;
    uint32_t provisional = WKRReadU32(r);
    NSString *domain = stringFromReader(r);
    int64_t code = WKRReadI64(r);
    NSString *description = stringFromReader(r);
    NSString *failingURL = stringFromReader(r);
    NSMutableDictionary *userInfo;
    NSError *error;
    if (r->failed) {
        return;
    }
    userInfo = [NSMutableDictionary dictionary];
    if (description != nil) {
        [userInfo setObject:description forKey:NSLocalizedDescriptionKey];
    }
    if (failingURL != nil) {
        [userInfo setObject:failingURL forKey:NSURLErrorFailingURLStringErrorKey];
        if ([NSURL URLWithString:failingURL] != nil) {
            [userInfo setObject:[NSURL URLWithString:failingURL] forKey:NSURLErrorFailingURLErrorKey];
        }
    }
    error = [NSError errorWithDomain:(domain ? domain : NSURLErrorDomain) code:(NSInteger)code userInfo:userInfo];
    [_owner remoteView:self didFailNavigation:navigationID error:error provisional:(provisional != 0)];
}

- (void)handleMessage:(WKRMessage *)message
{
    WKRReader *r = &message->body;
    WKRChannel *channel = WKRClientCurrentChannel();
#ifndef DARLING_WEBKIT_UIKIT
    if (WKRInputHandleMessage(self, message)) {
        return;
    }
#endif
    switch (message->msgID) {
    case WKR_MSG_SURFACE:
        [self _handleSurface:message];
        break;
    case WKR_MSG_FRAME_READY:
        [self _handleFrameReady:message];
        break;
    case WKR_MSG_DID_START_PROVISIONAL: {
        uint32_t navigationID = WKRReadU32(r);
        uint32_t frameID = WKRReadU32(r);
        NSString *URL = stringFromReader(r);
        if (!r->failed && frameID == WKR_MAIN_FRAME_ID) {
            [_owner remoteView:self didStartProvisionalNavigation:navigationID URL:URL];
        }
        break;
    }
    case WKR_MSG_DID_COMMIT: {
        uint32_t navigationID = WKRReadU32(r);
        uint32_t frameID = WKRReadU32(r);
        NSString *URL = stringFromReader(r);
        NSString *MIMEType = stringFromReader(r);
        if (!r->failed && frameID == WKR_MAIN_FRAME_ID) {
            [_owner remoteView:self didCommitNavigation:navigationID URL:URL MIMEType:MIMEType];
        }
        break;
    }
    case WKR_MSG_DID_FINISH: {
        uint32_t navigationID = WKRReadU32(r);
        uint32_t frameID = WKRReadU32(r);
        if (!r->failed && frameID == WKR_MAIN_FRAME_ID) {
            [_owner remoteView:self didFinishNavigation:navigationID];
        }
        break;
    }
    case WKR_MSG_DID_FAIL: {
        uint32_t navigationID = WKRReadU32(r);
        uint32_t frameID = WKRReadU32(r);
        if (!r->failed && frameID == WKR_MAIN_FRAME_ID) {
            [self _handleFailure:message navigationID:navigationID];
        }
        break;
    }
    case WKR_MSG_DID_RECEIVE_TITLE: {
        uint32_t frameID = WKRReadU32(r);
        NSString *title = stringFromReader(r);
        if (!r->failed && frameID == WKR_MAIN_FRAME_ID) {
            [_owner remoteView:self didReceiveTitle:title];
        }
        break;
    }
    case WKR_MSG_BACK_FORWARD_STATE: {
        uint32_t canGoBack = WKRReadU32(r);
        uint32_t canGoForward = WKRReadU32(r);
        if (!r->failed) {
            [_owner remoteView:self canGoBack:(canGoBack != 0) canGoForward:(canGoForward != 0)];
        }
        break;
    }
    default:
        if ([_owner respondsToSelector:@selector(remoteView:handleMessage:)]
            && [(NSObject *)_owner remoteView:self handleMessage:message]) {
            break;
        }
#ifdef DARLING_WEBKIT_UIKIT
        if (channel != NULL) {
#else
        if (channel != NULL && !WKRScriptHandleMessage(_viewID, _hostView, channel, message)) {
#endif
            WKRChannelReplyStatus(channel, message, WKR_STATUS_UNSUPPORTED);
        }
        break;
    }
}

- (void)runnerDidDisconnect
{
    if (_viewID != 0) {
        WKRClientUnregisterView(_viewID);
        _viewID = 0;
    }
    [self _stopStateTimer];
    [self _unmapSurfaces];
#ifdef DARLING_WEBKIT_UIKIT
    WKRUIKitPresentFrame(_hostView, NULL, 1);
#else
    [_hostView setNeedsDisplay:YES];
#endif
}

- (void)tellOwnerOfDisconnect
{
    [_owner remoteViewDidDisconnect:self];
}

- (void)invalidate
{
    _owner = nil;
    if (_viewID != 0) {
        WKRChannel *channel = WKRClientCurrentChannel();
        WKRClientUnregisterView(_viewID);
        if (channel != NULL) {
            WKRWriter w;
            WKRChannelBeginMessage(channel, &w, _viewID, 0);
            WKRChannelSend(channel, WKR_MSG_VIEW_DESTROY, &w, MACH_PORT_NULL, 0);
        }
        _viewID = 0;
    }
    [self _stopStateTimer];
    [self _unmapSurfaces];
}

@end
