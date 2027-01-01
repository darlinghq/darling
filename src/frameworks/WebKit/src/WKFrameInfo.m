/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import "WKNavigationValues.h"

#if __has_feature(objc_arc)
@implementation WKFrameInfo {
    __weak WKWebView *_webView;
}

@synthesize webView = _webView;

- (instancetype)_initWithRequest:(NSURLRequest *)request mainFrame:(BOOL)mainFrame webView:(WKWebView *)webView {
    if ((self = [super init])) {
        _request = [request copy];
        _mainFrame = mainFrame;
        _webView = webView;
    }
    return self;
}

- (WKSecurityOrigin *)securityOrigin {
    return [[WKSecurityOrigin alloc] _initWithURL:self.request.URL];
}

- (id)copyWithZone:(NSZone *)zone { return self; }

@end
#else
// The 32-bit runner supplies a subclass with the request and main-frame flag.
@implementation WKFrameInfo

- (BOOL)isMainFrame { return NO; }
- (NSURLRequest *)request { return nil; }
- (WKWebView *)webView { return nil; }

- (WKSecurityOrigin *)securityOrigin {
    return [[[WKSecurityOrigin alloc] _initWithURL:self.request.URL] autorelease];
}

- (id)copyWithZone:(NSZone *)zone { return [self retain]; }

@end
#endif
