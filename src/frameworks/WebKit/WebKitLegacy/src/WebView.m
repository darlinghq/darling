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

// There is no engine for this WebView: it keeps its settings, and nothing is loaded, as with a WebView of
// the macOS framework without a WebKit runner.

#import <WebKit/WebView.h>
#import "WebViewInternal.h"
#import "WKStubForwarding.h"
#include "WKRLegacyWire.h"

@interface WebPreferences : NSObject
+ (WebPreferences *)standardPreferences;
- (instancetype)initWithIdentifier:(NSString *)identifier;
- (NSString *)identifier;
@end

@implementation WebView

- (instancetype)init {
    return [self initWithFrame:NSZeroRect frameName:nil groupName:nil];
}

- (instancetype)initWithFrame:(NSRect)frame {
    return [self initWithFrame:frame frameName:nil groupName:nil];
}

- (instancetype)initWithFrame:(NSRect)frame frameName:(NSString *)frameName groupName:(NSString *)groupName {
    self = [super init];
    if (self != nil) {
        _frameName = [frameName copy];
        _groupName = [groupName copy];
    }
    return self;
}

- (void)dealloc {
    [_mainFrame _detachFromWebView];
    [_mainFrame release];
    [_backForwardList _setWebView:nil];
    [_backForwardList release];
    [_preferences release];
    [_preferencesIdentifier release];
    [_frameName release];
    [_groupName release];
    [_customUserAgent release];
    [_applicationNameForUserAgent release];
    [_customTextEncodingName release];
    [super dealloc];
}

- (WebFrame *)mainFrame {
    if (_mainFrame == nil) {
        _mainFrame = [[WebFrame alloc] _initWithWebView:self name:_frameName frameID:WKR_MAIN_FRAME_ID];
    }
    return _mainFrame;
}

- (WebBackForwardList *)backForwardList {
    if (_maintainsNoBackForwardList) {
        return nil;
    }
    if (_backForwardList == nil) {
        _backForwardList = [[WebBackForwardList alloc] init];
        [_backForwardList _setWebView:self];
    }
    return _backForwardList;
}

- (void)setMaintainsBackForwardList:(BOOL)flag { _maintainsNoBackForwardList = !flag; }

// Loading: nothing happens without an engine.
- (void)_loadRequest:(NSURLRequest *)request inFrame:(WebFrame *)frame {}
- (void)_loadData:(NSData *)data MIMEType:(NSString *)MIMEType textEncodingName:(NSString *)encodingName
          baseURL:(NSURL *)baseURL inFrame:(WebFrame *)frame {}
- (void)_frame:(WebFrame *)frame performAction:(uint32_t)action {}

- (BOOL)isLoading { return NO; }
- (double)estimatedProgress { return 0; }
- (BOOL)canGoBack { return NO; }
- (BOOL)canGoForward { return NO; }
- (BOOL)goBack { return NO; }
- (BOOL)goForward { return NO; }
- (BOOL)goToBackForwardItem:(WebHistoryItem *)item { return NO; }
- (void)goBack:(id)sender {}
- (void)goForward:(id)sender {}
- (void)stopLoading:(id)sender { [[self mainFrame] stopLoading]; }
- (void)reload:(id)sender { [[self mainFrame] reload]; }
- (void)reloadFromOrigin:(id)sender { [[self mainFrame] reloadFromOrigin]; }

- (NSString *)mainFrameURL { return nil; }
- (void)setMainFrameURL:(NSString *)URLString {
    NSURL *URL = URLString ? [NSURL URLWithString:URLString] : nil;
    if (URL != nil) {
        [[self mainFrame] loadRequest:[NSURLRequest requestWithURL:URL]];
    }
}
- (NSString *)mainFrameTitle { return @""; }
- (NSString *)stringByEvaluatingJavaScriptFromString:(NSString *)script { return @""; }
- (WebScriptObject *)windowScriptObject { return nil; }

- (NSString *)preferencesIdentifier { return [[_preferencesIdentifier retain] autorelease]; }
- (void)setPreferencesIdentifier:(NSString *)identifier {
    NSString *copy = [identifier length] > 0 ? [identifier copy] : nil;
    [_preferencesIdentifier release];
    _preferencesIdentifier = copy;
    [_preferences release];
    _preferences = copy != nil ? [[WebPreferences alloc] initWithIdentifier:copy] : nil;
}

- (WebPreferences *)preferences {
    return _preferences != nil ? [[_preferences retain] autorelease] : [WebPreferences standardPreferences];
}
- (void)setPreferences:(WebPreferences *)preferences {
    [preferences retain];
    [_preferences release];
    _preferences = preferences;
    NSString *copy = [[preferences identifier] copy];
    [_preferencesIdentifier release];
    _preferencesIdentifier = copy;
}

- (NSString *)groupName { return [[_groupName retain] autorelease]; }
- (void)setGroupName:(NSString *)name {
    NSString *copy = [name copy];
    [_groupName release];
    _groupName = copy;
}

- (NSString *)customUserAgent { return [[_customUserAgent retain] autorelease]; }
- (void)setCustomUserAgent:(NSString *)string {
    NSString *copy = [string copy];
    [_customUserAgent release];
    _customUserAgent = copy;
}
- (NSString *)userAgentForURL:(NSURL *)URL { return _customUserAgent != nil ? [self customUserAgent] : @""; }

- (NSString *)applicationNameForUserAgent { return [[_applicationNameForUserAgent retain] autorelease]; }
- (void)setApplicationNameForUserAgent:(NSString *)name {
    NSString *copy = [name copy];
    [_applicationNameForUserAgent release];
    _applicationNameForUserAgent = copy;
}

- (NSString *)customTextEncodingName { return [[_customTextEncodingName retain] autorelease]; }
- (void)setCustomTextEncodingName:(NSString *)name {
    NSString *copy = [name copy];
    [_customTextEncodingName release];
    _customTextEncodingName = copy;
}

- (id)frameLoadDelegate { return _frameLoadDelegate; }
- (void)setFrameLoadDelegate:(id)delegate { _frameLoadDelegate = delegate; }
- (id)policyDelegate { return _policyDelegate; }
- (void)setPolicyDelegate:(id)delegate { _policyDelegate = delegate; }
- (id)UIDelegate { return _UIDelegate; }
- (void)setUIDelegate:(id)delegate { _UIDelegate = delegate; }
- (id)resourceLoadDelegate { return _resourceLoadDelegate; }
- (void)setResourceLoadDelegate:(id)delegate { _resourceLoadDelegate = delegate; }
- (id)downloadDelegate { return _downloadDelegate; }
- (void)setDownloadDelegate:(id)delegate { _downloadDelegate = delegate; }

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
