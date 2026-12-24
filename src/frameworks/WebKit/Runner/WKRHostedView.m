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
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <math.h>

// The runner hosts the WebKit 1 API (WebView) on purpose: it is the API of the proxies it serves.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

// How often a view that needs display is drawn into its buffer, at most.
static const NSTimeInterval WKRFrameInterval = 1.0 / 60.0;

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

@interface WKRHostedView () <WebFrameLoadDelegate>
@end

@implementation WKRHostedView {
    WKRChannel *_channel;
    uint32_t _viewID;
    NSWindow *_window;
    NSView *_contentView;     // _webView, or what a subclass shows
    WebView *_webView;        // nil in a subclass with its own view

    // the frame buffer the client maps
    vm_address_t _buffer;
    vm_size_t _bufferSize;
    uint32_t _surfaceID;
    uint32_t _pixelWidth;
    uint32_t _pixelHeight;
    uint32_t _stride;
    double _scale;
    CGContextRef _context;

    uint32_t _frameSerial;
    BOOL _frameInFlight;      // sent, not acknowledged: the buffer is the client's
    BOOL _needsFrame;
    NSTimer *_frameTimer;

    // navigation IDs: the one a load was asked with, and the one of the load in progress
    uint32_t _requestedNavigationID;
    uint32_t _currentNavigationID;
}

- (instancetype)initWithChannel:(WKRChannel *)channel viewID:(uint32_t)viewID kind:(uint32_t)kind
                          width:(double)width height:(double)height scale:(double)scale
                      frameName:(NSString *)frameName groupName:(NSString *)groupName
{
    if (!(self = [super init])) {
        return nil;
    }
    _channel = channel;
    _viewID = viewID;
    (void)kind;    // WKR_VIEW_KIND_MODERN is a subclass (WKRHostedView+Modern.m)

    NSRect frame = NSMakeRect(0, 0, MAX(width, 1.0), MAX(height, 1.0));
    _window = [[NSWindow alloc] initWithContentRect:frame
                                          styleMask:NSWindowStyleMaskBorderless
                                            backing:NSBackingStoreBuffered
                                              defer:YES];
    _window.releasedWhenClosed = NO;
    _contentView = [self makeContentViewWithFrame:frame frameName:frameName groupName:groupName];
    _window.contentView = _contentView;

    [self _resizeToWidth:width height:height scale:scale];
    _frameTimer = [NSTimer timerWithTimeInterval:WKRFrameInterval target:self selector:@selector(_frameTimerFired:)
                                        userInfo:nil repeats:YES];
    [[NSRunLoop mainRunLoop] addTimer:_frameTimer forMode:NSRunLoopCommonModes];
    return self;
}

- (void)dealloc
{
    [self _releaseBuffer];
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
    [self _releaseBuffer];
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

- (BOOL)contentNeedsFrame
{
    return _needsFrame || _window.viewsNeedDisplay;
}

// Draws the whole view (damage tracking: WP-A). The view draws itself with its own drawing
// code into a bitmap, which is copied into the buffer.
- (void)captureContentImage:(void (^)(CGImageRef image))completion
{
    NSRect bounds = _webView.bounds;
    NSBitmapImageRep *rep = [_webView bitmapImageRepForCachingDisplayInRect:bounds];
    if (rep == nil) {
        completion(NULL);
        return;
    }
    [_webView cacheDisplayInRect:bounds toBitmapImageRep:rep];
    completion(rep.CGImage);
}

- (void)setNeedsFrame
{
    _needsFrame = YES;
}

- (WKRChannel *)channel
{
    return _channel;
}

- (uint32_t)viewID
{
    return _viewID;
}

#pragma mark - Frame buffer

- (void)_releaseBuffer
{
    if (_context != NULL) {
        CGContextRelease(_context);
        _context = NULL;
    }
    if (_buffer != 0) {
        vm_deallocate(mach_task_self(), _buffer, _bufferSize);
        _buffer = 0;
        _bufferSize = 0;
    }
}

// Makes a buffer for the size, and sends the client its memory entry. A buffer the client still
// draws from is not touched: the client maps the new one and lets go of the old one.
- (void)_resizeToWidth:(double)width height:(double)height scale:(double)scale
{
    if (scale <= 0) {
        scale = 1.0;
    }
    width = MAX(width, 1.0);
    height = MAX(height, 1.0);
    [_window setContentSize:NSMakeSize(width, height)];
    [_contentView setFrame:NSMakeRect(0, 0, width, height)];

    [self _releaseBuffer];
    _scale = scale;
    _pixelWidth = (uint32_t)ceil(width * scale);
    _pixelHeight = (uint32_t)ceil(height * scale);
    _stride = _pixelWidth * 4;
    _bufferSize = round_page((vm_size_t)_stride * _pixelHeight);
    if (vm_allocate(mach_task_self(), &_buffer, _bufferSize, VM_FLAGS_ANYWHERE) != KERN_SUCCESS) {
        _buffer = 0;
        _bufferSize = 0;
        return;
    }

    memory_object_size_t entrySize = _bufferSize;
    mach_port_t entry = MACH_PORT_NULL;
    if (mach_make_memory_entry_64(mach_task_self(), &entrySize, _buffer, VM_PROT_READ, &entry, MACH_PORT_NULL) != KERN_SUCCESS) {
        [self _releaseBuffer];
        return;
    }

    CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
    _context = CGBitmapContextCreate((void *)_buffer, _pixelWidth, _pixelHeight, 8, _stride, colorSpace,
                                     kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    CGColorSpaceRelease(colorSpace);

    _surfaceID++;
    _frameInFlight = NO;
    _needsFrame = YES;

    WKRWriter w;
    WKRChannelBeginMessage(_channel, &w, _viewID, 0);
    WKRWriteU32(&w, _surfaceID);
    WKRWriteU32(&w, _pixelWidth);
    WKRWriteU32(&w, _pixelHeight);
    WKRWriteU32(&w, _stride);
    WKRWriteU64(&w, _bufferSize);
    WKRWriteF64(&w, _scale);
    WKRChannelSend(_channel, WKR_MSG_SURFACE, &w, entry, MACH_MSG_TYPE_MOVE_SEND);
}

- (void)_frameTimerFired:(NSTimer *)timer
{
    if (_channel == NULL || _context == NULL || _frameInFlight) {
        return;
    }
    if (![self contentNeedsFrame]) {
        return;
    }
    _needsFrame = NO;
    // the buffer is ours until the frame is sent; a capture may finish later
    _frameInFlight = YES;
    uint32_t surfaceID = _surfaceID;
    [self captureContentImage:^(CGImageRef image) {
        [self _sendFrame:image surfaceID:surfaceID];
    }];
}

- (void)_sendFrame:(CGImageRef)image surfaceID:(uint32_t)surfaceID
{
    // closed, or resized while the capture was running
    if (_channel == NULL || _context == NULL || surfaceID != _surfaceID) {
        return;
    }
    if (image == NULL) {
        _frameInFlight = NO;
        return;
    }
    CGRect all = CGRectMake(0, 0, _pixelWidth, _pixelHeight);
    CGContextClearRect(_context, all);
    CGContextDrawImage(_context, all, image);
    CGContextFlush(_context);

    _frameSerial++;
    WKRWriter w;
    WKRChannelBeginMessage(_channel, &w, _viewID, 0);
    WKRWriteU32(&w, _surfaceID);
    WKRWriteU32(&w, _frameSerial);
    WKRWriteRect(&w, 0, 0, _contentView.bounds.size.width, _contentView.bounds.size.height);
    WKRChannelSend(_channel, WKR_MSG_FRAME_READY, &w, MACH_PORT_NULL, 0);
}

#pragma mark - Messages

- (void)handleMessage:(WKRMessage *)message
{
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
    case WKR_MSG_VIEW_STATE:
        // visibility and key state: WP-D
        break;
    default:
        WKRChannelReplyStatus(_channel, message, WKR_STATUS_UNSUPPORTED);
        break;
    }
}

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
    _needsFrame = YES;
}

- (void)webView:(WebView *)sender didFinishLoadForFrame:(WebFrame *)frame
{
    if (frame != sender.mainFrame) {
        return;
    }
    [self _sendNavigationMessage:WKR_MSG_DID_FINISH navigationID:_currentNavigationID writer:nil];
    _currentNavigationID = 0;
    _needsFrame = YES;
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
