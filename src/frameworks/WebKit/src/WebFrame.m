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
#import <WebKit/WebArchive.h>
#import <WebKit/WebFrameView.h>
#import "WebViewInternal.h"
#ifndef DARLING_WEBKIT_LEGACY_UIKIT
#import "proxy/WKRLegacyDelegates.h"
#endif
#import "WKStubForwarding.h"
#include "WKRLegacyWire.h"

// WebFrame keeps its state in one object, the private pointer of Apple's header (the i386 slice has
// the fragile Objective-C ABI).
@interface WebFramePrivate : NSObject {
@public
    WebView *webView;     // not retained: the web view owns its frames
    WebFrame *parent;     // not retained: the parent owns its children
    NSString *name;
    NSMutableArray *children;
    uint32_t frameID;     // the runner's name of the frame
    WebDataSource *dataSource;
    WebDataSource *provisionalDataSource;
    WebFrameView *frameView;     // made when first asked for
}
@end

@implementation WebFramePrivate
- (instancetype)init {
    self = [super init];
    if (self != nil) {
        children = [[NSMutableArray alloc] init];
    }
    return self;
}

- (void)dealloc {
    [name release];
    [children release];
    [dataSource release];
    [provisionalDataSource release];
    [frameView release];
    [super dealloc];
}
@end

@implementation WebFrame

- (id)_initWithWebView:(WebView *)webView name:(NSString *)name frameID:(uint32_t)frameID {
    self = [super init];
    if (self != nil) {
        _private = [[WebFramePrivate alloc] init];
        _private->webView = webView;
        _private->name = [name copy];
        _private->frameID = frameID;
    }
    return self;
}

- (void)_detachFromWebView {
    _private->webView = nil;
    _private->parent = nil;
    [_private->children makeObjectsPerformSelector:@selector(_detachFromWebView)];
    [_private->dataSource _setFrame:nil];
    [_private->provisionalDataSource _setFrame:nil];
    [_private->frameView _detachFromWebFrame];
}

- (void)dealloc {
    // an application may still hold a data source or the view
    [_private->frameView _detachFromWebFrame];
    [_private->dataSource _setFrame:nil];
    [_private->provisionalDataSource _setFrame:nil];
    [_private->children makeObjectsPerformSelector:@selector(_setParent:) withObject:nil];
    [_private release];
    [super dealloc];
}

- (uint32_t)_frameID { return _private->frameID; }

- (void)_setName:(NSString *)name {
    NSString *copy = [name copy];
    [_private->name release];
    _private->name = copy;
}

- (void)_setParent:(WebFrame *)parent {
    if (parent != nil && _private->parent != parent) {
        [parent->_private->children addObject:self];
    }
    _private->parent = parent;
}

- (void)_removeChild:(WebFrame *)child {
    child->_private->parent = nil;
    [_private->children removeObjectIdenticalTo:child];
}

- (void)_removeAllChildren {
    [_private->children makeObjectsPerformSelector:@selector(_setParent:) withObject:nil];
    [_private->children removeAllObjects];
}

- (WebDataSource *)_provisionalDataSourceCreating:(NSURLRequest *)request {
    if (request != nil) {
        [_private->provisionalDataSource _setFrame:nil];
        [_private->provisionalDataSource release];
        _private->provisionalDataSource = [[WebDataSource alloc] initWithRequest:request];
        [_private->provisionalDataSource _setFrame:self];
        [_private->provisionalDataSource _setLoading:YES];
    }
    return _private->provisionalDataSource;
}

- (void)_commitDataSource {
    if (_private->provisionalDataSource != nil) {
        [_private->dataSource _setFrame:nil];
        [_private->dataSource release];
        _private->dataSource = _private->provisionalDataSource;
        _private->provisionalDataSource = nil;
    }
}

- (void)_endProvisionalDataSource {
    [_private->provisionalDataSource _setLoading:NO];
    [_private->provisionalDataSource _setFrame:nil];
    [_private->provisionalDataSource release];
    _private->provisionalDataSource = nil;
}

#ifdef DARLING_WEBKIT_LEGACY_UIKIT
// No engine shows the pages of a Mac Catalyst WebView.
- (NSData *)_pageData { return nil; }
- (WebArchive *)_archiveOfKind:(uint32_t)kind { return nil; }
- (NSData *)_PDFOfKind:(uint32_t)kind rect:(NSRect)rect documentSize:(NSSize *)size { return nil; }
- (void)_sendArchive:(WebArchive *)archive action:(uint32_t)action {}
#else
- (NSData *)_pageData {
    WKRRemoteView *remote = [_private->webView webViewState]->remote;
    return _private->webView ? [remote legacyDataOfFrame:_private->frameID] : nil;
}

- (WebArchive *)_archiveOfKind:(uint32_t)kind {
    WKRRemoteView *remote = [_private->webView webViewState]->remote;
    NSData *data = _private->webView ? [remote legacyArchive:kind ofFrame:_private->frameID] : nil;
    return data != nil ? [[[WebArchive alloc] initWithData:data] autorelease] : nil;
}

- (NSData *)_PDFOfKind:(uint32_t)kind rect:(NSRect)rect documentSize:(NSSize *)size {
    WKRRemoteView *remote = [_private->webView webViewState]->remote;
    return _private->webView != nil ? [remote legacyPDF:kind rect:rect ofFrame:_private->frameID documentSize:size] : nil;
}

- (void)_sendArchive:(WebArchive *)archive action:(uint32_t)action {
    NSData *data = [archive data];
    WebView *webView = _private->webView;
    if (data != nil && webView != nil && [webView _remoteView] != nil && [[webView webViewState] _prepareRemoteView] != 0) {
        [[webView _remoteView] legacySendArchive:data action:action toFrame:_private->frameID];
    }
}
#endif

- (WebFrameView *)frameView {
    if (_private->frameView == nil && _private->webView != nil) {
        _private->frameView = [[WebFrameView alloc] _initWithWebFrame:self];
    }
    return _private->frameView;
}

- (WebView *)webView {
    return _private ? _private->webView : nil;
}

- (NSString *)name {
    NSString *name = _private ? _private->name : nil;
    return name ? [[name retain] autorelease] : @"";
}

- (WebFrame *)parentFrame {
    return _private->parent;
}

- (NSArray *)childFrames {
    return [NSArray arrayWithArray:_private->children];
}

- (WebDataSource *)dataSource {
    return [[_private->dataSource retain] autorelease];
}

- (WebDataSource *)provisionalDataSource {
    return [[_private->provisionalDataSource retain] autorelease];
}

// The frame of this name in this frame and below it, skipping one subtree.
- (WebFrame *)_frameNamed:(NSString *)name skipping:(WebFrame *)skip {
    NSUInteger i, count = [_private->children count];
    if (self == skip) {
        return nil;
    }
    if ([_private->name isEqualToString:name]) {
        return self;
    }
    for (i = 0; i < count; i++) {
        WebFrame *found = [[_private->children objectAtIndex:i] _frameNamed:name skipping:skip];
        if (found != nil) {
            return found;
        }
    }
    return nil;
}

// "_self" and "_current" are this frame, "_parent" and "_top" its ancestors (itself where there is
// none); "_blank" names no existing frame. Other names are looked up below this frame first, then
// in the rest of the page.
- (WebFrame *)findFrameNamed:(NSString *)name {
    WebFrame *frame = self, *found;
    if (name == nil || [name length] == 0 || [name isEqualToString:@"_self"] || [name isEqualToString:@"_current"]) {
        return self;
    }
    if ([name isEqualToString:@"_blank"]) {
        return nil;
    }
    if ([name isEqualToString:@"_parent"]) {
        return _private->parent ? _private->parent : self;
    }
    while (frame->_private->parent != nil) {
        frame = frame->_private->parent;
    }
    if ([name isEqualToString:@"_top"]) {
        return frame;
    }
    found = [self _frameNamed:name skipping:nil];
    return found != nil ? found : [frame _frameNamed:name skipping:self];
}

- (void)loadRequest:(NSURLRequest *)request {
    [_private->webView _loadRequest:request inFrame:self];
}

- (void)loadData:(NSData *)data MIMEType:(NSString *)MIMEType textEncodingName:(NSString *)encodingName baseURL:(NSURL *)URL {
    [_private->webView _loadData:data MIMEType:MIMEType textEncodingName:encodingName baseURL:URL inFrame:self];
}

- (void)loadHTMLString:(NSString *)string baseURL:(NSURL *)URL {
    NSData *data = [(string ? string : @"") dataUsingEncoding:NSUTF8StringEncoding];
    [self loadData:data MIMEType:@"text/html" textEncodingName:@"UTF-8" baseURL:URL];
}

- (void)loadArchive:(WebArchive *)archive {
    [self _sendArchive:archive action:WKR_ARCHIVE_LOAD];
}

- (void)stopLoading {
    [_private->webView _frame:self performAction:WKR_FRAME_ACTION_STOP];
}

- (void)reload {
    [_private->webView _frame:self performAction:WKR_FRAME_ACTION_RELOAD];
}

- (void)reloadFromOrigin {
    [_private->webView _frame:self performAction:WKR_FRAME_ACTION_RELOAD_FROM_ORIGIN];
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
