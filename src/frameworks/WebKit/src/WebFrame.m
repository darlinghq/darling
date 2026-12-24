/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <WebKit/WebFrame.h>
#import "WebViewInternal.h"
#import "WKStubForwarding.h"

// WebFrame keeps its state in one object, the private pointer of Apple's header (the i386 slice has
// the fragile Objective-C ABI).
@interface WebFramePrivate : NSObject {
@public
    WebView *webView;     // not retained: the web view owns its frames
    NSString *name;
}
@end

@implementation WebFramePrivate
- (void)dealloc {
    [name release];
    [super dealloc];
}
@end

@implementation WebFrame

- (id)_initWithWebView:(WebView *)webView name:(NSString *)name {
    self = [super init];
    if (self != nil) {
        _private = [[WebFramePrivate alloc] init];
        _private->webView = webView;
        _private->name = [name copy];
    }
    return self;
}

- (void)_detachFromWebView {
    _private->webView = nil;
}

- (void)dealloc {
    [_private release];
    [super dealloc];
}

- (WebView *)webView {
    return _private ? _private->webView : nil;
}

- (NSString *)name {
    NSString *name = _private ? _private->name : nil;
    return name ? [[name retain] autorelease] : @"";
}

// Only the main frame exists in the proxy so far (subframe handles: WP-B).
- (WebFrame *)parentFrame {
    return nil;
}

- (NSArray *)childFrames {
    return [NSArray array];
}

- (void)loadRequest:(NSURLRequest *)request {
    [[self webView] _loadURLString:[[request URL] absoluteString]];
}

- (void)loadData:(NSData *)data MIMEType:(NSString *)MIMEType textEncodingName:(NSString *)encodingName baseURL:(NSURL *)URL {
    [[self webView] _loadData:data MIMEType:MIMEType textEncodingName:encodingName baseURL:URL];
}

- (void)loadHTMLString:(NSString *)string baseURL:(NSURL *)URL {
    NSData *data = [(string ? string : @"") dataUsingEncoding:NSUTF8StringEncoding];
    [self loadData:data MIMEType:@"text/html" textEncodingName:@"UTF-8" baseURL:URL];
}

- (void)stopLoading {
    [[self webView] _stopLoading];
}

- (void)reload {
    [[self webView] _reloadFromOrigin:NO];
}

- (void)reloadFromOrigin {
    [[self webView] _reloadFromOrigin:YES];
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
