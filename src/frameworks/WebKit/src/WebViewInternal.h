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
// What the classes of the legacy API of the stub use of each other. Not installed.
//
// When a WebKit runner is installed (the real WebKit is built, but not for this slice), a WebView
// shows the pages of a WebView the runner hosts (src/proxy). Without one, the classes keep the
// behaviour of the stub: nothing is loaded.

#import <WebKit/WebView.h>
#import <WebKit/WebFrame.h>
#import <WebKit/WebDataSource.h>
#import <WebKit/WebBackForwardList.h>
#import <WebKit/WebHistoryItem.h>
#import <WebKit/WebResource.h>
#import <WebKit/WebFrameView.h>
#ifndef DARLING_WEBKIT_LEGACY_UIKIT
#import <WebKit/WebIconDatabase.h>
#import "proxy/WKRRemoteView.h"
#endif

#ifndef DARLING_WEBKIT_LEGACY_UIKIT
// WebView keeps its state in one object, as Apple's header declares a single private pointer: on the
// legacy (fragile) Objective-C ABI of the i386 slice an @implementation cannot add instance variables.
// It is also the owner of the view in the WebKit runner, when there is one.
@interface WebViewPrivate : NSObject <WKRRemoteViewOwner> {
@public
    WebView *webView;             // not retained: it owns this object
    NSString *preferencesIdentifier;
    id preferences;               // a WebPreferences
    BOOL drawsBackground;
    BOOL shouldCloseWithWindow;
    id frameLoadDelegate;
    id policyDelegate;
    id UIDelegate;
    id resourceLoadDelegate;
    id downloadDelegate;

    NSString *frameName;
    NSString *groupName;
    WebFrame *mainFrame;
    WKRRemoteView *remote;        // created by the first load, if a runner is installed
    NSString *mainFrameURL;       // of the committed page
    NSString *mainFrameTitle;
    uint32_t loadingNavigation;   // the navigation in progress, or 0
    BOOL loading;
    BOOL canGoBack;
    BOOL canGoForward;

    NSString *customUserAgent;
    NSString *applicationNameForUserAgent;
    NSString *customTextEncodingName;
    float textSizeMultiplier;
    BOOL editable;
    double estimatedProgress;

    WebBackForwardList *backForwardList;
    BOOL maintainsNoBackForwardList;
    NSMutableDictionary *frames;       // NSNumber frame ID -> WebFrame, subframes only
    NSDictionary *historyItems;       // NSNumber item ID -> WebHistoryItem
    NSMutableDictionary *resources;    // NSNumber resource ID -> the delegate's identifier
    NSImage *mainFrameIcon;            // the last one a page brought, or nil
    uint32_t syncedViewID;             // the runner view the settings were last sent to
}
@end

@interface WebViewPrivate (Delegates)
// Informal delegate methods of the frame load delegate, sent only if it implements them.
- (void)_tellDelegate:(SEL)selector object:(id)object;
- (void)_tellDelegate:(SEL)selector object:(id)first object:(id)second;
@end
#endif

@interface WebView (WebViewInternal)
#ifndef DARLING_WEBKIT_LEGACY_UIKIT
- (WebViewPrivate *)webViewState;
// The view in the runner, or nil when there is no runner; made if needed.
- (WKRRemoteView *)_remoteView;
#endif
- (void)_loadRequest:(NSURLRequest *)request inFrame:(WebFrame *)frame;
- (void)_loadData:(NSData *)data MIMEType:(NSString *)MIMEType textEncodingName:(NSString *)encodingName
          baseURL:(NSURL *)baseURL inFrame:(WebFrame *)frame;
- (void)_frame:(WebFrame *)frame performAction:(uint32_t)action;
@end

@interface WebFrame (WebFrameInternal)
// A frame of webView, which does not retain its web view. The web view owns the frames.
- (id)_initWithWebView:(WebView *)webView name:(NSString *)name frameID:(uint32_t)frameID;
- (void)_detachFromWebView;
- (uint32_t)_frameID;
- (void)_setName:(NSString *)name;
- (void)_setParent:(WebFrame *)parent;
- (void)_removeAllChildren;
- (void)_removeChild:(WebFrame *)child;
// The data source of the load in progress; -_commitDataSource makes it the committed one.
- (WebDataSource *)_provisionalDataSourceCreating:(NSURLRequest *)request;
- (void)_commitDataSource;
- (void)_endProvisionalDataSource;
- (NSData *)_pageData;
// WKR_ARCHIVE_*: the page of the frame, or an archive whose subresources are those of the page.
- (WebArchive *)_archiveOfKind:(uint32_t)kind;
- (void)_sendArchive:(WebArchive *)archive action:(uint32_t)action;
// WKR_PDF_*. size may be NULL.
- (NSData *)_PDFOfKind:(uint32_t)kind rect:(NSRect)rect documentSize:(NSSize *)size;
@end

@interface WebDataSource (WebDataSourceInternal)
- (void)_setFrame:(WebFrame *)frame;
- (void)_setRequest:(NSURLRequest *)request initialRequest:(NSURLRequest *)initialRequest
           response:(NSURLResponse *)response unreachableURL:(NSURL *)unreachableURL;
- (void)_setLoading:(BOOL)flag;
- (void)_setTitle:(NSString *)title;
@end

@interface WebResource (WebResourceInternal)
// The resource in the property list of a web archive. nil if it is not one.
- (id)_initWithPropertyList:(id)list;
- (NSDictionary *)_propertyListWithFrameName:(BOOL)flag;
@end

@interface WebFrameView (WebFrameViewInternal)
- (id)_initWithWebFrame:(WebFrame *)frame;
- (void)_detachFromWebFrame;
@end

#ifndef DARLING_WEBKIT_LEGACY_UIKIT
@interface WebHTMLView (WebHTMLViewInternal)
- (id)_initWithWebFrame:(WebFrame *)frame;
- (void)_detachFromWebFrame;
- (void)_updateSize;
- (double)_scaleOf:(NSPrintInfo *)printInfo;
@end

@interface WebIconDatabase (WebIconDatabaseInternal)
- (void)_setIcon:(NSImage *)icon iconURL:(NSString *)iconURL forURL:(NSString *)URL;
@end
#endif

@interface WebBackForwardList (WebBackForwardListInternal)
- (void)_setWebView:(WebView *)webView;
- (void)_setItems:(NSArray *)items currentIndex:(NSInteger)current;
- (NSInteger)_offsetOfItem:(WebHistoryItem *)item;
@end

@interface WebHistoryItem (WebHistoryItemInternal)
- (void)_setOriginalURLString:(NSString *)URLString;
@end
