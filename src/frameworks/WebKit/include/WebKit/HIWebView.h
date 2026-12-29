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

// Web content in Carbon windows: an HIView that shows a WebView. 32-bit only, as on macOS.
// Call WebInitForCarbon() (CarbonUtils.h) before creating one.

#ifndef __HIWebView__
#define __HIWebView__

#if !__LP64__

#include <Carbon/Carbon.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef __OBJC__
@class WebView;
#endif

// Creates an HIView that shows web content, not yet in a window: add it to one with HIViewAddSubview().
extern OSStatus HIWebViewCreate(HIViewRef *outControl);

#ifdef __OBJC__
// The WebView of an HIView that HIWebViewCreate() made, for loading pages and setting delegates;
// NULL for any other view.
extern WebView *HIWebViewGetWebView(HIViewRef inView);
#endif

#ifdef __cplusplus
}
#endif

#endif // !__LP64__

#endif // __HIWebView__
