/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

// The DOM classes of the proxies: each method is carried out by the same method of the runner's
// DOM object, whose handle the proxy holds (WKR_SCRIPT_DOM_INVOKE of WKRValue.h).

#ifdef DARLING_WEBKIT_LEGACY_UIKIT
#import <Foundation/Foundation.h>
#import <WebKit/DOM.h>
@class WebView;
#else
#import <AppKit/AppKit.h>
#endif
#import "WKRScript.h"

// Performs the selector on the runner's object. Raises the DOM exception it raised, if any; nil if
// the runner is gone. A numeric result is an NSNumber.
id WKRDOMInvoke(WebScriptObject *object, SEL selector, NSArray *arguments);
// The same for a method of the real WebView (WKR_SCRIPT_VIEW_INVOKE).
id WKRWebViewInvoke(WebView *webView, SEL selector, NSArray *arguments);
// The arguments, each an object or nil.
NSArray *WKRDOMArguments(unsigned count, ...);
NSRect WKRDOMRect(id result);

#define NUM(value) [NSNumber numberWithDouble:(value)]

#define GET_OBJECT(type, name) \
- (type)name \
{ \
    return WKRDOMInvoke(self, _cmd, nil); \
}
#define SET_OBJECT(type, name) \
- (void)name:(type)value \
{ \
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, value)); \
}
#define GET_NUMBER(type, name, conversion) \
- (type)name \
{ \
    return [WKRDOMInvoke(self, _cmd, nil) conversion]; \
}
#define SET_NUMBER(type, name) \
- (void)name:(type)value \
{ \
    WKRDOMInvoke(self, _cmd, WKRDOMArguments(1, NUM(value))); \
}
