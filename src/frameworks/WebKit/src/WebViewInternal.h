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

// What WebFrame and WebView of the stub use of each other. Not installed.
//
// When a WebKit runner is installed (the real WebKit is built, but not for this slice), a WebView
// shows the pages of a WebView the runner hosts (src/proxy). Without one, the classes keep the
// behaviour of the stub: nothing is loaded.

#import <WebKit/WebView.h>
#import <WebKit/WebFrame.h>

@interface WebView (WebViewInternal)
- (void)_loadURLString:(NSString *)URLString;
- (void)_loadData:(NSData *)data MIMEType:(NSString *)MIMEType textEncodingName:(NSString *)encodingName baseURL:(NSURL *)baseURL;
- (void)_stopLoading;
- (void)_reloadFromOrigin:(BOOL)fromOrigin;
@end

@interface WebFrame (WebFrameInternal)
// The main frame of webView, which does not retain its web view.
- (id)_initWithWebView:(WebView *)webView name:(NSString *)name;
- (void)_detachFromWebView;
@end
