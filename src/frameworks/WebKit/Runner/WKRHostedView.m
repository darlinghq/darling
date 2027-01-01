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
#import "WKRHostedView+Input.h"
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include "WKRSurface.h"
#include <string.h>

// The runner hosts the WebKit 1 API (WebView) on purpose: it is the API of the proxies it serves.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

// How often a view that needs display is drawn into a buffer, at most: shown by the client, and not.
// A hidden view is still drawn, slowly: the client may draw it into an image of its own.
static const NSTimeInterval WKRFrameInterval = 1.0 / 60.0;
static const NSTimeInterval WKRHiddenFrameInterval = 1.0;

static NSString *stringFromReader(WKRReader *r)
{
    char *utf8 = WKRReadCStringCopy(r);
    NSString *string = utf8 ? [NSString stringWithUTF8String:utf8] : nil;
    free(utf8);
    return string;
}

static void writeString(WKRWriter *w, NSString *string)
{
    if (string == nil) {
        WKRWriteNullBytes(w);
        return;
    }
    NSData *data = [string dataUsingEncoding:NSUTF8StringEncoding];
    WKRWriteBytes(w, data.bytes ?: "", (uint32_t)data.length);
}

// The window of a hosted view stands for the client's view, which is what the user sees. It is never ordered in
// (that would show a window of the runner), but it answers -isVisible and -occlusionState as the client's view is
// shown, and posts the occlusion change when that changes: WebKit decides from them whether the page is visible
// (document.visibilityState, animation frames, timer throttling). AppKit never displays it, even though it says it
// is visible: it keeps what was invalidated (-setViewsNeedDisplay:) to itself and answers NO to -viewsNeedDisplay,
// and the hosted view draws the views (-_collectDamage, -_drawFrameIntoBuffer:).
@interface WKRRunnerWindow : NSWindow
@property (nonatomic) BOOL presented;
@property (nonatomic) BOOL viewsInvalidated;
@end

@implementation WKRRunnerWindow

- (void)setPresented:(BOOL)presented
{
    if (presented == _presented) {
        return;
    }
    _presented = presented;
    [[NSNotificationCenter defaultCenter] postNotificationName:NSWindowDidChangeOcclusionStateNotification object:self];
}

- (BOOL)isVisible
{
    return _presented;
}

- (NSWindowOcclusionState)occlusionState
{
    return _presented ? NSWindowOcclusionStateVisible : 0;
}

- (BOOL)viewsNeedDisplay
{
    return NO;
}

- (void)setViewsNeedDisplay:(BOOL)viewsNeedDisplay
{
    _viewsInvalidated = viewsNeedDisplay;
}

- (void)display
{
}

@end

@interface WKRHostedView () <WebFrameLoadDelegate>
@end

@implementation WKRHostedView {
    WKRChannel *_channel;
    uint32_t _viewID;
    WKRRunnerWindow *_window;
    NSView *_contentView;     // _webView, or what a subclass shows
    WebView *_webView;        // nil in a subclass with its own view

    // the frame buffers the client maps: two, _bufferStride bytes apart
    vm_address_t _buffers;
    vm_size_t _buffersSize;
    vm_size_t _bufferStride;
    CGContextRef _contexts[2];
    uint32_t _surfaceID;
    uint32_t _pixelWidth;
    uint32_t _pixelHeight;
    uint32_t _stride;
    double _scale;

    uint32_t _front;                // the buffer of the last frame sent
    uint32_t _frameSerial;
    BOOL _frameInFlight;            // not acknowledged: the client may still read the other buffer
    WKRPixelRect _damage;           // to draw in the next frame
    WKRPixelRect _previousDamage;   // drawn in the front buffer, missing in the back one
    BOOL _visible;
    NSTimer *_frameTimer;

    // navigation IDs: the one a load was asked with, and the one of the load in progress
    uint32_t _requestedNavigationID;
    uint32_t _currentNavigationID;
}

@synthesize channel = _channel;
@synthesize viewID = _viewID;
@synthesize contentView = _contentView;
@synthesize webView = _webView;

- (instancetype)initWithChannel:(WKRChannel *)channel viewID:(uint32_t)viewID kind:(uint32_t)kind
                          width:(double)width height:(double)height scale:(double)scale
                      frameName:(NSString *)frameName groupName:(NSString *)groupName
{
    if (!(self = [super init])) {
        return nil;
    }
    _channel = channel;
    _viewID = viewID;

    NSRect frame = NSMakeRect(0, 0, MAX(width, 1.0), MAX(height, 1.0));
    _window = [[WKRRunnerWindow alloc] initWithContentRect:frame
                                          styleMask:NSWindowStyleMaskBorderless
                                            backing:NSBackingStoreBuffered
                                              defer:YES];
    _window.releasedWhenClosed = NO;
    (void)kind;    // WKR_VIEW_KIND_MODERN is a subclass (WKRHostedView+Modern.m)
    _contentView = [self makeContentViewWithFrame:frame frameName:frameName groupName:groupName];
    _window.contentView = _contentView;

    _visible = YES;
    _window.presented = YES;
    [self _resizeToWidth:width height:height scale:scale];
    [self _scheduleFrameTimer];
    return self;
}

- (void)dealloc
{
    [self _releaseBuffers];
}

- (void)close
{
    [_frameTimer invalidate];
    _frameTimer = nil;
    [self closeContentView];
    [_window close];
    _contentView = nil;
    _window = nil;
    _channel = NULL;
    [self _releaseBuffers];
}

#pragma mark - Content view

- (NSView *)makeContentViewWithFrame:(NSRect)frame frameName:(NSString *)frameName groupName:(NSString *)groupName
{
    _webView = [[WebView alloc] initWithFrame:frame frameName:frameName groupName:groupName];
    _webView.frameLoadDelegate = self;
    return _webView;
}

- (void)closeContentView
{
    _webView.frameLoadDelegate = nil;
    [_webView close];
    _webView = nil;
}

- (BOOL)capturesContentImage
{
    return NO;
}

- (BOOL)contentNeedsFrame
{
    return NO;
}

- (void)captureContentImage:(void (^)(CGImageRef image))completion
{
    completion(NULL);
}

#pragma mark - Frame buffers

- (void)_releaseBuffers
{
    for (int i = 0; i < 2; i++) {
        if (_contexts[i] != NULL) {
            CGContextRelease(_contexts[i]);
            _contexts[i] = NULL;
        }
    }
    if (_buffers != 0) {
        vm_deallocate(mach_task_self(), _buffers, _buffersSize);
        _buffers = 0;
        _buffersSize = 0;
    }
}

// Makes buffers for the size, and sends the client their memory entry. The client maps the new
// ones and keeps showing the old ones until the first new frame.
- (void)_resizeToWidth:(double)width height:(double)height scale:(double)scale
{
    // also turns NaN and negative sizes into 1
    if (!(width >= 1.0)) {
        width = 1.0;
    }
    if (!(height >= 1.0)) {
        height = 1.0;
    }
    width = MIN(width, (double)WKR_SURFACE_MAX_PIXELS);
    height = MIN(height, (double)WKR_SURFACE_MAX_PIXELS);
    [_window setContentSize:NSMakeSize(width, height)];
    [_contentView setFrame:NSMakeRect(0, 0, width, height)];

    [self _releaseBuffers];
    _scale = WKRSurfaceScale(scale);
    _pixelWidth = WKRSurfacePixels(width, _scale);
    _pixelHeight = WKRSurfacePixels(height, _scale);
    _stride = _pixelWidth * 4;
    _bufferStride = round_page((vm_size_t)_stride * _pixelHeight);
    _buffersSize = _bufferStride * 2;
    if (vm_allocate(mach_task_self(), &_buffers, _buffersSize, VM_FLAGS_ANYWHERE) != KERN_SUCCESS) {
        _buffers = 0;
        _buffersSize = 0;
        return;
    }

    memory_object_size_t entrySize = _buffersSize;
    mach_port_t entry = MACH_PORT_NULL;
    if (mach_make_memory_entry_64(mach_task_self(), &entrySize, _buffers, VM_PROT_READ, &entry, MACH_PORT_NULL) != KERN_SUCCESS) {
        [self _releaseBuffers];
        return;
    }

    CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
    for (int i = 0; i < 2; i++) {
        _contexts[i] = CGBitmapContextCreate((void *)(_buffers + i * _bufferStride), _pixelWidth, _pixelHeight, 8,
                                             _stride, colorSpace,
                                             kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    }
    CGColorSpaceRelease(colorSpace);

    _surfaceID++;
    _front = 0;
    _frameInFlight = NO;
    _previousDamage = WKRPixelRectMake(0, 0, 0, 0);
    [self setNeedsFrame];

    WKRWriter w;
    WKRChannelBeginMessage(_channel, &w, _viewID, 0);
    WKRWriteU32(&w, _surfaceID);
    WKRWriteU32(&w, _pixelWidth);
    WKRWriteU32(&w, _pixelHeight);
    WKRWriteU32(&w, _stride);
    WKRWriteU64(&w, _buffersSize);
    WKRWriteF64(&w, _scale);
    WKRWriteU64(&w, _bufferStride);
    WKRChannelSend(_channel, WKR_MSG_SURFACE, &w, entry, MACH_MSG_TYPE_MOVE_SEND);
}

- (void)setNeedsFrame
{
    _damage = WKRPixelRectMake(0, 0, _pixelWidth, _pixelHeight);
}

- (void)_scheduleFrameTimer
{
    [_frameTimer invalidate];
    _frameTimer = [NSTimer timerWithTimeInterval:(_visible ? WKRFrameInterval : WKRHiddenFrameInterval) target:self
                                        selector:@selector(_frameTimerFired:) userInfo:nil repeats:YES];
    [[NSRunLoop mainRunLoop] addTimer:_frameTimer forMode:NSRunLoopCommonModes];
}

#pragma mark - Drawing

// Adds what the view and its subviews were told to redraw to the damage.
- (void)_collectDamageOfView:(NSView *)view
{
    if (!view.hidden && view.needsDisplay) {
        const NSRect *rects = NULL;
        NSInteger count = 0;
        [view getRectsBeingDrawn:&rects count:&count];
        for (NSInteger i = 0; i < count; i++) {
            NSRect r = NSIntersectionRect([view convertRect:rects[i] toView:_contentView], _contentView.bounds);
            WKRPixelRect pixels = WKRPixelRectFromPoints(r.origin.x, r.origin.y, r.size.width, r.size.height,
                                                         _scale, _pixelWidth, _pixelHeight);
            _damage = WKRPixelRectUnion(_damage, pixels);
        }
    }
    for (NSView *subview in view.subviews) {
        [self _collectDamageOfView:subview];
    }
}

- (void)_markViewClean:(NSView *)view
{
    [view setNeedsDisplay:NO];
    for (NSView *subview in view.subviews) {
        [self _markViewClean:subview];
    }
}

// AppKit never displays the window (WKRRunnerWindow) and never forgets what was invalidated: that is done here.
- (void)_collectDamage
{
    if (!_window.viewsInvalidated) {
        return;
    }
    // as AppKit does before it displays: WebKit lays the page out here, which invalidates more
    [_contentView viewWillDraw];
    [self _collectDamageOfView:_contentView];
    [self _markViewClean:_contentView];
    _window.viewsInvalidated = NO;
}

// Draws the damaged part of the view with its own drawing code into a bitmap, and that into the
// buffer the client is not showing.
- (BOOL)_drawFrameIntoBuffer:(uint32_t)buffer
{
    WKRPixelRect damage = _damage;
    NSRect bounds = _contentView.bounds;
    NSRect points = NSMakeRect(damage.x / _scale, damage.y / _scale, damage.width / _scale, damage.height / _scale);
    points = NSIntersectionRect(points, bounds);
    WKRPixelRect drawn = WKRPixelRectFromPoints(points.origin.x, points.origin.y, points.size.width, points.size.height,
                                                _scale, _pixelWidth, _pixelHeight);
    if (WKRPixelRectIsEmpty(drawn)) {
        return NO;
    }
    NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
                                                                    pixelsWide:drawn.width
                                                                    pixelsHigh:drawn.height
                                                                 bitsPerSample:8
                                                               samplesPerPixel:4
                                                                      hasAlpha:YES
                                                                      isPlanar:NO
                                                                colorSpaceName:NSDeviceRGBColorSpace
                                                                   bytesPerRow:0
                                                                  bitsPerPixel:0];
    if (rep == nil) {
        return NO;
    }

    // what the last frame changed is missing in this buffer
    uint8_t *front = (uint8_t *)_buffers + _front * _bufferStride;
    uint8_t *back = (uint8_t *)_buffers + buffer * _bufferStride;
    if (!WKRPixelRectIsEmpty(_previousDamage)) {
        for (uint32_t y = _previousDamage.y; y < _previousDamage.y + _previousDamage.height; y++) {
            size_t offset = (size_t)y * _stride + (size_t)_previousDamage.x * 4;
            memcpy(back + offset, front + offset, (size_t)_previousDamage.width * 4);
        }
    }

    // cacheDisplayInRect: starts from a transparent bitmap and handles the flipped view: the
    // first row of the image is the top of the rectangle
    [_contentView cacheDisplayInRect:points toBitmapImageRep:rep];
    CGImageRef image = rep.CGImage;
    // the context's origin is at the bottom left of the buffer
    CGRect target = CGRectMake(drawn.x, _pixelHeight - drawn.y - drawn.height, drawn.width, drawn.height);
    CGContextClearRect(_contexts[buffer], target);
    if (image != NULL) {
        CGContextDrawImage(_contexts[buffer], target, image);
    }
    CGContextFlush(_contexts[buffer]);
    _damage = drawn;
    return YES;
}

- (void)_frameTimerFired:(NSTimer *)timer
{
    if (_channel == NULL || _contexts[0] == NULL || _contexts[1] == NULL) {
        return;
    }
    // also while nothing can be drawn, or the invalid rectangles would pile up
    [self _collectDamage];
    BOOL captures = [self capturesContentImage];
    if (captures && !_frameInFlight && [self contentNeedsFrame]) {
        [self setNeedsFrame];
    }
    if (_frameInFlight || WKRPixelRectIsEmpty(_damage)) {
        return;
    }

    uint32_t buffer = 1 - _front;
    if (captures) {
        // the back buffer is the capture's until its frame is sent; a resize makes new buffers
        _frameInFlight = YES;
        uint32_t surfaceID = _surfaceID;
        __weak WKRHostedView *weakSelf = self;
        [self captureContentImage:^(CGImageRef image) {
            [weakSelf _captured:image buffer:buffer surfaceID:surfaceID];
        }];
        return;
    }
    if (![self _drawFrameIntoBuffer:buffer]) {
        _damage = WKRPixelRectMake(0, 0, 0, 0);
        return;
    }
    [self _sendFrameInBuffer:buffer];
}

// A whole picture of the view for the buffer the client is not showing.
- (void)_captured:(CGImageRef)image buffer:(uint32_t)buffer surfaceID:(uint32_t)surfaceID
{
    // closed, or resized while the capture was running (the new buffers are not in flight)
    if (_channel == NULL || surfaceID != _surfaceID || _contexts[buffer] == NULL) {
        return;
    }
    _frameInFlight = NO;
    if (image == NULL) {
        return;
    }
    CGRect all = CGRectMake(0, 0, _pixelWidth, _pixelHeight);
    CGContextClearRect(_contexts[buffer], all);
    CGContextDrawImage(_contexts[buffer], all, image);
    CGContextFlush(_contexts[buffer]);
    _damage = WKRPixelRectMake(0, 0, _pixelWidth, _pixelHeight);
    [self _sendFrameInBuffer:buffer];
}

// Sends the frame drawn into the buffer, whose damage is _damage.
- (void)_sendFrameInBuffer:(uint32_t)buffer
{
    _front = buffer;
    _previousDamage = _damage;
    _damage = WKRPixelRectMake(0, 0, 0, 0);

    _frameSerial++;
    _frameInFlight = YES;
    WKRWriter w;
    WKRChannelBeginMessage(_channel, &w, _viewID, 0);
    WKRWriteU32(&w, _surfaceID);
    WKRWriteU32(&w, _frameSerial);
    WKRWriteRect(&w, _previousDamage.x / _scale, _previousDamage.y / _scale,
                 _previousDamage.width / _scale, _previousDamage.height / _scale);
    WKRWriteU32(&w, buffer);
    WKRChannelSend(_channel, WKR_MSG_FRAME_READY, &w, MACH_PORT_NULL, 0);
}

#pragma mark - Messages

// Offers the message to the categories of the areas. Each reads from the start of the body.
- (BOOL)_handleAreaMessage:(WKRMessage *)message
{
    WKRReader body = message->body;
    BOOL handled = NO;
    if ([self respondsToSelector:@selector(handleLegacyMessage:)]) {
        handled = [self handleLegacyMessage:message];
    }
    if (!handled && [self respondsToSelector:@selector(handleInputMessage:)]) {
        message->body = body;
        handled = [self handleInputMessage:message];
    }
    if (!handled && [self respondsToSelector:@selector(handleScriptMessage:)]) {
        message->body = body;
        handled = [self handleScriptMessage:message];
    }
    if (!handled) {
        message->body = body;
    }
    return handled;
}

- (void)handleMessage:(WKRMessage *)message
{
    if ([self _handleAreaMessage:message]) {
        return;
    }
    WKRReader *r = &message->body;
    switch (message->msgID) {
    case WKR_MSG_VIEW_RESIZE: {
        double width = WKRReadF64(r);
        double height = WKRReadF64(r);
        double scale = WKRReadF64(r);
        if (!r->failed) {
            [self _resizeToWidth:width height:height scale:scale];
        }
        break;
    }
    case WKR_MSG_FRAME_ACK: {
        uint32_t surfaceID = WKRReadU32(r);
        uint32_t serial = WKRReadU32(r);
        if (!r->failed && surfaceID == _surfaceID && serial == _frameSerial) {
            _frameInFlight = NO;
        }
        break;
    }
    case WKR_MSG_LOAD_REQUEST: {
        uint32_t navigationID = WKRReadU32(r);
        NSString *URLString = stringFromReader(r);
        // method, body, headers, cache policy and timeout: WP-B
        NSURL *URL = URLString ? [NSURL URLWithString:URLString] : nil;
        if (r->failed || URL == nil) {
            WKRChannelReplyStatus(_channel, message, WKR_STATUS_BAD_MESSAGE);
            break;
        }
        _requestedNavigationID = navigationID;
        [_webView.mainFrame loadRequest:[NSURLRequest requestWithURL:URL]];
        break;
    }
    case WKR_MSG_LOAD_DATA: {
        uint32_t navigationID = WKRReadU32(r);
        uint32_t length = 0;
        int isNull = 0;
        const uint8_t *bytes = WKRReadBytes(r, &length, &isNull);
        NSString *MIMEType = stringFromReader(r);
        NSString *encodingName = stringFromReader(r);
        NSString *baseURLString = stringFromReader(r);
        if (r->failed) {
            WKRChannelReplyStatus(_channel, message, WKR_STATUS_BAD_MESSAGE);
            break;
        }
        NSData *data = isNull ? [NSData data] : [NSData dataWithBytes:bytes length:length];
        NSURL *baseURL = baseURLString ? [NSURL URLWithString:baseURLString] : nil;
        _requestedNavigationID = navigationID;
        [_webView.mainFrame loadData:data MIMEType:MIMEType ?: @"text/html" textEncodingName:encodingName baseURL:baseURL];
        break;
    }
    case WKR_MSG_STOP_LOADING:
        [_webView stopLoading:nil];
        break;
    case WKR_MSG_RELOAD: {
        uint32_t navigationID = WKRReadU32(r);
        uint32_t fromOrigin = WKRReadU32(r);
        _requestedNavigationID = navigationID;
        if (fromOrigin) {
            [_webView reloadFromOrigin:nil];
        } else {
            [_webView reload:nil];
        }
        break;
    }
    case WKR_MSG_GO: {
        uint32_t navigationID = WKRReadU32(r);
        int32_t steps = WKRReadI32(r);
        _requestedNavigationID = navigationID;
        if (steps < 0) {
            [_webView goBack];
        } else if (steps > 0) {
            [_webView goForward];
        }
        break;
    }
    case WKR_MSG_VIEW_STATE: {
        // the key state of the client's window is handleInputMessage:'s (WKRHostedView+Input.m)
        BOOL visible = WKRReadU32(r) != 0;
        if (!r->failed && visible != _visible) {
            _visible = visible;
            _window.presented = visible;
            [self _scheduleFrameTimer];
        }
        break;
    }
    case WKR_MSG_VIEW_DRAWS_BACKGROUND: {
        BOOL draws = WKRReadU32(r) != 0;
        if (!r->failed) {
            [_webView setDrawsBackground:draws];
            [self setNeedsFrame];
        }
        break;
    }
    default:
        WKRChannelReplyStatus(_channel, message, WKR_STATUS_UNSUPPORTED);
        break;
    }
}

#pragma mark - Input (WKRHostedView+Input.m)

- (NSView *)inputContentView { return _contentView; }
- (WKRChannel *)inputChannel { return _channel; }
- (uint32_t)inputViewID { return _viewID; }

#pragma mark - Frame load delegate

- (void)_sendNavigationMessage:(uint32_t)msgID navigationID:(uint32_t)navigationID writer:(void (^)(WKRWriter *w))fields
{
    if (_channel == NULL) {
        return;
    }
    WKRWriter w;
    WKRChannelBeginMessage(_channel, &w, _viewID, 0);
    WKRWriteU32(&w, navigationID);
    WKRWriteU32(&w, WKR_MAIN_FRAME_ID);
    if (fields) {
        fields(&w);
    }
    WKRChannelSend(_channel, msgID, &w, MACH_PORT_NULL, 0);
}

- (void)_sendBackForwardState
{
    if (_channel == NULL) {
        return;
    }
    WKRWriter w;
    WKRChannelBeginMessage(_channel, &w, _viewID, 0);
    WKRWriteU32(&w, _webView.canGoBack ? 1 : 0);
    WKRWriteU32(&w, _webView.canGoForward ? 1 : 0);
    WKRChannelSend(_channel, WKR_MSG_BACK_FORWARD_STATE, &w, MACH_PORT_NULL, 0);
}

- (void)webView:(WebView *)sender didStartProvisionalLoadForFrame:(WebFrame *)frame
{
    if (frame != sender.mainFrame) {
        return;    // subframes: WP-B
    }
    _currentNavigationID = _requestedNavigationID;
    _requestedNavigationID = 0;
    NSString *URL = frame.provisionalDataSource.request.URL.absoluteString;
    [self _sendNavigationMessage:WKR_MSG_DID_START_PROVISIONAL navigationID:_currentNavigationID writer:^(WKRWriter *w) {
        writeString(w, URL);
    }];
}

- (void)webView:(WebView *)sender didCommitLoadForFrame:(WebFrame *)frame
{
    if (frame != sender.mainFrame) {
        return;
    }
    WebDataSource *dataSource = frame.dataSource;
    NSString *URL = dataSource.request.URL.absoluteString;
    NSString *MIMEType = dataSource.response.MIMEType;
    [self _sendNavigationMessage:WKR_MSG_DID_COMMIT navigationID:_currentNavigationID writer:^(WKRWriter *w) {
        writeString(w, URL);
        writeString(w, MIMEType);
    }];
    [self _sendBackForwardState];
    [self setNeedsFrame];
}

- (void)webView:(WebView *)sender didFinishLoadForFrame:(WebFrame *)frame
{
    if (frame != sender.mainFrame) {
        return;
    }
    [self _sendNavigationMessage:WKR_MSG_DID_FINISH navigationID:_currentNavigationID writer:nil];
    _currentNavigationID = 0;
    [self setNeedsFrame];
}

- (void)_frame:(WebFrame *)frame ofView:(WebView *)sender didFail:(NSError *)error provisional:(BOOL)provisional
{
    if (frame != sender.mainFrame) {
        return;
    }
    [self _sendNavigationMessage:WKR_MSG_DID_FAIL navigationID:_currentNavigationID writer:^(WKRWriter *w) {
        WKRWriteU32(w, provisional ? 1 : 0);
        writeString(w, error.domain);
        WKRWriteI64(w, error.code);
        writeString(w, error.localizedDescription);
        id failingURL = error.userInfo[NSURLErrorFailingURLStringErrorKey];
        writeString(w, [failingURL isKindOfClass:[NSString class]] ? failingURL : nil);
    }];
    _currentNavigationID = 0;
}

- (void)webView:(WebView *)sender didFailProvisionalLoadWithError:(NSError *)error forFrame:(WebFrame *)frame
{
    [self _frame:frame ofView:sender didFail:error provisional:YES];
}

- (void)webView:(WebView *)sender didFailLoadWithError:(NSError *)error forFrame:(WebFrame *)frame
{
    [self _frame:frame ofView:sender didFail:error provisional:NO];
}

- (void)webView:(WebView *)sender didReceiveTitle:(NSString *)title forFrame:(WebFrame *)frame
{
    if (frame != sender.mainFrame || _channel == NULL) {
        return;
    }
    WKRWriter w;
    WKRChannelBeginMessage(_channel, &w, _viewID, 0);
    WKRWriteU32(&w, WKR_MAIN_FRAME_ID);
    writeString(&w, title);
    WKRChannelSend(_channel, WKR_MSG_DID_RECEIVE_TITLE, &w, MACH_PORT_NULL, 0);
}

@end
