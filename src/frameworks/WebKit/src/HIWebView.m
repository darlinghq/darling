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

// HIWebView: an HIView (Carbon windows are CG windows here) that shows a WebView which is in no
// NSWindow. The HIView owns the WebView; it draws the WebView into the CGContext of each
// kEventControlDraw and gives it the HIView's size. The WebView asks the HIView for redisplay
// instead of a window. The 32-bit slices only (i386, ppc), as on macOS.
//
// Language: manual reference counting, no blocks, no literals, no properties, declarations at the
// top of blocks (the ppc slice is compiled with GCC).

#if !__LP64__

#import <AppKit/AppKit.h>
#import <WebKit/WebView.h>
#import <WebKit/HIWebView.h>
#import <WebKit/CarbonUtils.h>

// Where an HIView made by HIWebViewCreate() keeps its WebView (a control property)
#define WKR_HIWEBVIEW_CREATOR 'WbKt'
#define WKR_HIWEBVIEW_TAG 'WbVw'

// The WebView of an HIView: its display requests go to the HIView, which has the window.
@interface WKRCarbonWebView : WebView {
@private
    HIViewRef _carbonView;  // not retained: it owns this view
}
- (void)_setCarbonView:(HIViewRef)view;
@end

@implementation WKRCarbonWebView

- (void)_setCarbonView:(HIViewRef)view
{
    _carbonView = view;
}

- (void)setNeedsDisplayInRect:(NSRect)rect
{
    HIRect dirty;
    [super setNeedsDisplayInRect:rect];
    if (_carbonView != NULL) {
        // both are flipped: the rectangle is in the HIView's coordinates as it is
        dirty = CGRectMake(rect.origin.x, rect.origin.y, rect.size.width, rect.size.height);
        HIViewSetNeedsDisplayInRect(_carbonView, &dirty, true);
    }
}

- (void)setNeedsDisplay:(BOOL)flag
{
    [super setNeedsDisplay:flag];
    if (_carbonView != NULL) {
        HIViewSetNeedsDisplay(_carbonView, flag);
    }
}

@end

static WebView *webViewOfControl(HIViewRef view)
{
    WebView *webView = nil;
    ByteCount size = 0;
    if (view == NULL
        || GetControlProperty(view, WKR_HIWEBVIEW_CREATOR, WKR_HIWEBVIEW_TAG, sizeof(webView), &size, &webView) != noErr
        || size != sizeof(webView)) {
        return nil;
    }
    return webView;
}

// Draws the WebView into the HIView's context, as AppKit would into a flipped view's.
static OSStatus drawControl(HIViewRef view, WebView *webView, EventRef event)
{
    CGContextRef context = NULL;
    NSGraphicsContext *graphics;
    NSAutoreleasePool *pool;

    if (GetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, NULL, sizeof(context), NULL, &context) != noErr
        || context == NULL) {
        return eventNotHandledErr;
    }
    (void)view;
    pool = [[NSAutoreleasePool alloc] init];
    graphics = [NSGraphicsContext graphicsContextWithGraphicsPort:context flipped:YES];
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext:graphics];
    [webView drawRect:[webView bounds]];
    [NSGraphicsContext restoreGraphicsState];
    [pool release];
    return noErr;
}

static void resizeWebView(HIViewRef view, WebView *webView)
{
    HIRect bounds;
    if (HIViewGetBounds(view, &bounds) == noErr) {
        [webView setFrame:NSMakeRect(0, 0, bounds.size.width, bounds.size.height)];
    }
}

static OSStatus controlEvent(EventHandlerCallRef call, EventRef event, void *userData)
{
    HIViewRef view = (HIViewRef)userData;
    WebView *webView = webViewOfControl(view);
    (void)call;

    if (webView == nil || GetEventClass(event) != kEventClassControl) {
        return eventNotHandledErr;
    }
    switch (GetEventKind(event)) {
    case kEventControlDraw:
        return drawControl(view, webView, event);
    case kEventControlBoundsChanged:
        resizeWebView(view, webView);
        return eventNotHandledErr;  // others may want to know too
    case kEventControlDispose: {
        WebView *none = nil;
        [(WKRCarbonWebView *)webView _setCarbonView:NULL];
        SetControlProperty(view, WKR_HIWEBVIEW_CREATOR, WKR_HIWEBVIEW_TAG, sizeof(none), &none);
        [webView release];
        return eventNotHandledErr;
    }
    default:
        return eventNotHandledErr;
    }
}

OSStatus HIWebViewCreate(HIViewRef *outControl)
{
    static const EventTypeSpec events[] = {
        { kEventClassControl, kEventControlDraw },
        { kEventClassControl, kEventControlBoundsChanged },
        { kEventClassControl, kEventControlDispose },
    };
    static EventHandlerUPP handler = NULL;
    Rect bounds = { 0, 0, 0, 0 };
    HIViewRef view = NULL;
    WKRCarbonWebView *webView;
    NSAutoreleasePool *pool;
    OSStatus status;

    if (outControl == NULL) {
        return paramErr;
    }
    *outControl = NULL;
    // a WebView needs Cocoa loaded; WebInitForCarbon() does it once
    WebInitForCarbon();

    status = CreateUserPaneControl(NULL, &bounds, 0, &view);
    if (status != noErr) {
        return status;
    }
    pool = [[NSAutoreleasePool alloc] init];
    webView = [[WKRCarbonWebView alloc] initWithFrame:NSMakeRect(0, 0, 0, 0) frameName:nil groupName:nil];
    [pool release];
    if (webView == nil) {
        DisposeControl(view);
        return memFullErr;
    }
    [webView _setCarbonView:view];
    status = SetControlProperty(view, WKR_HIWEBVIEW_CREATOR, WKR_HIWEBVIEW_TAG, sizeof(webView), &webView);
    if (status == noErr) {
        if (handler == NULL) {
            handler = NewEventHandlerUPP(controlEvent);
        }
        status = InstallEventHandler(GetControlEventTarget(view), handler, GetEventTypeCount(events), events, view, NULL);
    }
    if (status != noErr) {
        [webView _setCarbonView:NULL];
        [webView release];
        DisposeControl(view);
        return status;
    }
    *outControl = view;
    return noErr;
}

WebView *HIWebViewGetWebView(HIViewRef inView)
{
    return webViewOfControl(inView);
}

#endif // !__LP64__
