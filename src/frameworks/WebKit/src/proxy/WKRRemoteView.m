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
#import "WKRInput.h"
#include <math.h>
#include <stdlib.h>

// How long a request that the runner must answer may take (creating a view loads WebKit in it).
#define WKR_SYNC_TIMEOUT_MS 10000u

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

- (id)initWithHostView:(NSView *)hostView owner:(id)owner kind:(uint32_t)kind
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
    [super dealloc];
}

- (void)_unmapSurface
{
    if (_surface != 0) {
        vm_deallocate(mach_task_self(), _surface, _surfaceSize);
        _surface = 0;
        _surfaceSize = 0;
    }
    _surfaceID = 0;
    _pendingFrame = 0;
}

- (double)_backingScale
{
    NSWindow *window = [_hostView window];
    if (window != nil && [window respondsToSelector:@selector(backingScaleFactor)]) {
        double scale = (double)[window backingScaleFactor];
        if (scale > 0) {
            return scale;
        }
    }
    return 1.0;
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
    if (WKRChannelSendSync(channel, WKR_MSG_VIEW_CREATE, &w, MACH_PORT_NULL, 0, serial, WKR_SYNC_TIMEOUT_MS, &reply) != 0) {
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
    return _viewID;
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
    WKRWriter w;
    NSRect bounds;
    WKRChannel *channel = _viewID ? WKRClientCurrentChannel() : NULL;
    if (channel == NULL) {
        return;
    }
    bounds = [_hostView bounds];
    WKRChannelBeginMessage(channel, &w, _viewID, 0);
    WKRWriteF64(&w, (double)bounds.size.width);
    WKRWriteF64(&w, (double)bounds.size.height);
    WKRWriteF64(&w, [self _backingScale]);
    WKRChannelSend(channel, WKR_MSG_VIEW_RESIZE, &w, MACH_PORT_NULL, 0);
}

- (void)_acknowledgePendingFrame
{
    WKRWriter w;
    WKRChannel *channel;
    if (_pendingFrame == 0 || _viewID == 0) {
        return;
    }
    channel = WKRClientCurrentChannel();
    if (channel == NULL) {
        return;
    }
    WKRChannelBeginMessage(channel, &w, _viewID, 0);
    WKRWriteU32(&w, _surfaceID);
    WKRWriteU32(&w, _pendingFrame);
    _pendingFrame = 0;
    WKRChannelSend(channel, WKR_MSG_FRAME_ACK, &w, MACH_PORT_NULL, 0);
}

- (void)drawRect:(NSRect)rect
{
    CGContextRef context;
    CGColorSpaceRef colorSpace;
    CGDataProviderRef provider;
    CGImageRef image;
    NSRect bounds = [_hostView bounds];
    (void)rect;

    if (_surface == 0) {
        return;
    }
    context = (CGContextRef)[[NSGraphicsContext currentContext] graphicsPort];
    if (context == NULL) {
        return;
    }
    provider = CGDataProviderCreateWithData(NULL, (const void *)_surface, (size_t)_surfaceStride * _surfaceHeight, NULL);
    colorSpace = CGColorSpaceCreateDeviceRGB();
    image = CGImageCreate(_surfaceWidth, _surfaceHeight, 8, 32, _surfaceStride, colorSpace,
                          kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little, provider, NULL, false,
                          kCGRenderingIntentDefault);
    CGColorSpaceRelease(colorSpace);
    CGDataProviderRelease(provider);
    if (image != NULL) {
        CGContextSaveGState(context);
        if ([_hostView isFlipped]) {
            // the image's first row is the top of the page
            CGContextTranslateCTM(context, 0, bounds.size.height);
            CGContextScaleCTM(context, 1, -1);
        }
        CGContextDrawImage(context, CGRectMake(0, 0, bounds.size.width, bounds.size.height), image);
        CGContextRestoreGState(context);
        CGImageRelease(image);
    }
    [self _acknowledgePendingFrame];
}

- (void)_handleSurface:(WKRMessage *)message
{
    WKRReader *r = &message->body;
    uint32_t surfaceID = WKRReadU32(r);
    uint32_t width = WKRReadU32(r);
    uint32_t height = WKRReadU32(r);
    uint32_t stride = WKRReadU32(r);
    uint64_t size = WKRReadU64(r);
    vm_address_t address = 0;

    (void)WKRReadF64(r);
    if (r->failed || message->port == MACH_PORT_NULL || stride < (uint64_t)width * 4u
        || size < (uint64_t)stride * height || size > (uint64_t)(vm_size_t)-1) {
        return;
    }
    if (vm_map(mach_task_self(), &address, (vm_size_t)size, 0, VM_FLAGS_ANYWHERE, message->port, 0, FALSE,
               VM_PROT_READ, VM_PROT_READ, VM_INHERIT_NONE) != KERN_SUCCESS) {
        return;
    }
    [self _unmapSurface];
    _surface = address;
    _surfaceSize = (vm_size_t)size;
    _surfaceID = surfaceID;
    _surfaceWidth = width;
    _surfaceHeight = height;
    _surfaceStride = stride;
}

- (void)_handleFrameReady:(WKRMessage *)message
{
    WKRReader *r = &message->body;
    uint32_t surfaceID = WKRReadU32(r);
    uint32_t serial = WKRReadU32(r);
    double x, y, width, height;
    WKRReadRect(r, &x, &y, &width, &height);
    if (r->failed || surfaceID != _surfaceID) {
        return;
    }
    _pendingFrame = serial;
    [_hostView setNeedsDisplayInRect:NSMakeRect((CGFloat)x, (CGFloat)y, (CGFloat)width, (CGFloat)height)];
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
    if (WKRInputHandleMessage(self, message)) {
        return;
    }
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
        if (channel != NULL) {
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
    [self _unmapSurface];
    [_hostView setNeedsDisplay:YES];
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
    [self _unmapSurface];
}

@end
