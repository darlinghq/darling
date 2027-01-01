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

// The proxy side of JavaScript: WebScriptObject (and so DOMObject) instances that stand for
// objects of the runner, the client's own objects that scripts of a page use, and the
// stringByEvaluatingJavaScriptFromString: and windowScriptObject of the proxy views.
// Main thread only. See WKRClient.h for the language rules of this directory.

#import <Foundation/Foundation.h>
#import <WebKit/WebView.h>
#import <WebKit/WebFrame.h>
#import <WebKit/WebScriptObject.h>
#import <WebKit/DOMCore.h>
#include <stdint.h>
#ifndef DARLING_WEBKIT_LEGACY_UIKIT
#include "WKRChannel.h"
#endif
#include "WKRValue.h"

#ifndef DARLING_WEBKIT_LEGACY_UIKIT
@interface WebView (WKRScript)
- (NSString *)stringByEvaluatingJavaScriptFromString:(NSString *)script;
- (WebScriptObject *)windowScriptObject;
- (DOMDocument *)mainFrameDocument;
// The selection and its editing (WebView.h of macOS)
- (DOMRange *)selectedDOMRange;
- (NSSelectionAffinity)selectionAffinity;
- (void)setSelectedDOMRange:(DOMRange *)range affinity:(NSSelectionAffinity)affinity;
- (DOMCSSStyleDeclaration *)computedStyleForElement:(DOMElement *)element pseudoElement:(NSString *)pseudoElement;
- (DOMCSSStyleDeclaration *)styleDeclarationWithText:(NSString *)text;
- (DOMCSSStyleDeclaration *)typingStyle;
- (void)setTypingStyle:(DOMCSSStyleDeclaration *)style;
- (void)applyStyle:(DOMCSSStyleDeclaration *)style;
- (void)replaceSelectionWithNode:(DOMNode *)node;
- (void)replaceSelectionWithText:(NSString *)text;
- (void)replaceSelectionWithMarkupString:(NSString *)markupString;
- (void)deleteSelection;
@end

@interface WebFrame (WKRScript)
- (WebScriptObject *)windowObject;
- (DOMDocument *)DOMDocument;
@end
#endif

// The state of a WebScriptObject that stands for an object of the runner.
@interface WebScriptObjectPrivate : NSObject {
@public
    uint32_t viewID;       // the view of the runner the handle belongs to
    uint32_t handle;       // 0: the window object of the main frame
    uint32_t references;   // received from the runner, given back on dealloc
}
@end

// What the proxy of a runner object asks of it. The result is converted as WebScriptObject's
// methods document (null is nil, undefined is WebUndefined); nil too if the runner is gone.
id WKRScriptRequest(WebScriptObject *object, uint32_t operation, NSString *name, uint32_t index, NSArray *values);
// The frame of a WKR_DOM_FRAME array in the view the object belongs to.
WebFrame *WKRScriptFrame(WebScriptObject *object, NSArray *frame);
// Gives the references of a dealloc'ed proxy back.
void WKRScriptProxyWasReleased(WebScriptObject *object, WebScriptObjectPrivate *state);
// The exception the client method being called by a script raises (+throwException:).
BOOL WKRScriptSetException(NSString *description);

#ifndef DARLING_WEBKIT_LEGACY_UIKIT
// Called by the client: a script message addressed to a view (NO if it is not one), and the view
// having gone away (destroyed, or the runner died).
BOOL WKRScriptHandleMessage(uint32_t viewID, NSView *hostView, WKRChannel *channel, WKRMessage *message);
void WKRScriptViewWasRemoved(uint32_t viewID);
#endif
