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

// What the shared DOM and script classes ask of a WebKit runner, answered as without one. Nothing makes
// DOM or script objects that stand for something here.

#import "WKRDOM.h"

id WKRDOMInvoke(WebScriptObject *object, SEL selector, NSArray *arguments) { return nil; }
id WKRWebViewInvoke(WebView *webView, SEL selector, NSArray *arguments) { return nil; }
NSArray *WKRDOMArguments(unsigned count, ...) { return nil; }
NSRect WKRDOMRect(id result) { return NSZeroRect; }

id WKRScriptRequest(WebScriptObject *object, uint32_t operation, NSString *name, uint32_t index, NSArray *values) { return nil; }
void WKRScriptProxyWasReleased(WebScriptObject *object, WebScriptObjectPrivate *state) {}
BOOL WKRScriptSetException(NSString *description) { return NO; }
