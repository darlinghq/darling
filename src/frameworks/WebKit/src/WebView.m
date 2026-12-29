#import <WebKit/WebView.h>
#import <WebKit/WebFrame.h>
#import <objc/message.h>
#import "WebViewInternal.h"
#import "WKStubForwarding.h"
#import "proxy/WKRRemoteView.h"
#import "proxy/WKRInput.h"
#import "proxy/WKRLegacyDelegates.h"
#include "WKRLegacyWire.h"

NSString *WebElementImageKey = @"WebElementImage";
NSString *WebElementImageURLKey = @"WebElementImageURL";
NSString *WebElementLinkLabelKey = @"WebElementLinkLabel";
NSString *WebElementLinkTargetFrameKey = @"WebElementTargetFrame";
NSString *WebElementLinkTitleKey = @"WebElementLinkTitle";
NSString *WebElementLinkURLKey = @"WebElementLinkURL";

NSString *const WebViewDidBeginEditingNotification = @"WebViewDidBeginEditingNotification";
NSString *const WebViewDidChangeSelectionNotification = @"WebViewDidChangeSelectionNotification";

NSString *WebViewProgressStartedNotification = @"WebProgressStartedNotification";
NSString *WebViewProgressEstimateChangedNotification = @"WebProgressEstimateChangedNotification";
NSString *WebViewProgressFinishedNotification = @"WebProgressFinishedNotification";

NSString *WebElementDOMNodeKey = @"WebElementDOMNode";
NSString *WebElementFrameKey = @"WebElementFrame";
NSString *WebElementIsSelectedKey = @"WebElementIsSelected";

NSString *WebActionElementKey = @"WebActionElementKey";
NSString *WebActionModifierFlagsKey = @"WebActionModifierFlagsKey";
NSString *WebActionOriginalURLKey = @"WebActionOriginalURLKey";

@interface WebPreferences : NSObject
+ (WebPreferences *)standardPreferences;
- (instancetype)initWithIdentifier:(NSString *)anIdentifier;
- (NSString *)identifier;
@end

@implementation WebViewPrivate
- (instancetype)init {
    self = [super init];
    if (self != nil) {
        drawsBackground = YES;
        textSizeMultiplier = 1.0f;
    }
    return self;
}

- (void)dealloc {
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [remote invalidate];
    [remote release];
    [customUserAgent release];
    [applicationNameForUserAgent release];
    [customTextEncodingName release];
    [backForwardList release];
    [[frames allValues] makeObjectsPerformSelector:@selector(_detachFromWebView)];
    [frames release];
    [resources release];
    [historyItems release];
    [mainFrame _detachFromWebView];
    [mainFrame release];
    [frameName release];
    [groupName release];
    [mainFrameURL release];
    [mainFrameTitle release];
    [mainFrameIcon release];
    [preferencesIdentifier release];
    [preferences release];
    [super dealloc];
}

// The frame load delegate methods are informal: each is sent only if the delegate implements it.
- (void)_tellDelegate:(SEL)selector object:(id)object {
    if ([frameLoadDelegate respondsToSelector:selector]) {
        ((void (*)(id, SEL, id, id))objc_msgSend)(frameLoadDelegate, selector, webView, object);
    }
}

- (void)_tellDelegate:(SEL)selector object:(id)first object:(id)second {
    if ([frameLoadDelegate respondsToSelector:selector]) {
        ((void (*)(id, SEL, id, id, id))objc_msgSend)(frameLoadDelegate, selector, webView, first, second);
    }
}

- (void)_setLoading:(BOOL)flag {
    if (loading == flag) {
        return;
    }
    loading = flag;
    [[NSNotificationCenter defaultCenter] postNotificationName:(flag ? WebViewProgressStartedNotification : WebViewProgressFinishedNotification)
                                                        object:webView];
}

- (void)remoteView:(WKRRemoteView *)view didStartProvisionalNavigation:(uint32_t)navigationID URL:(NSString *)URL {
    (void)view;
    (void)URL;
    loadingNavigation = navigationID;
    estimatedProgress = 0;
    [self _setLoading:YES];
    [self _tellDelegate:@selector(webView:didStartProvisionalLoadForFrame:) object:[webView mainFrame]];
}

- (void)remoteView:(WKRRemoteView *)view didCommitNavigation:(uint32_t)navigationID URL:(NSString *)URL MIMEType:(NSString *)MIMEType {
    (void)view;
    (void)navigationID;
    (void)MIMEType;
    [mainFrameURL release];
    mainFrameURL = [URL copy];
    [mainFrameTitle release];
    mainFrameTitle = nil;
    [[webView mainFrame] _commitDataSource];
    [self _tellDelegate:@selector(webView:didCommitLoadForFrame:) object:[webView mainFrame]];
}

- (void)remoteView:(WKRRemoteView *)view didFinishNavigation:(uint32_t)navigationID {
    (void)view;
    if (navigationID == loadingNavigation) {
        loadingNavigation = 0;
    }
    estimatedProgress = 1;
    [self _setLoading:NO];
    [[[webView mainFrame] dataSource] _setLoading:NO];
    [self _tellDelegate:@selector(webView:didFinishLoadForFrame:) object:[webView mainFrame]];
}

- (void)remoteView:(WKRRemoteView *)view didFailNavigation:(uint32_t)navigationID error:(NSError *)error provisional:(BOOL)provisional {
    (void)view;
    if (navigationID == loadingNavigation) {
        loadingNavigation = 0;
    }
    [self _setLoading:NO];
    if (provisional) {
        [[webView mainFrame] _endProvisionalDataSource];
    } else {
        [[[webView mainFrame] dataSource] _setLoading:NO];
    }
    [self _tellDelegate:(provisional ? @selector(webView:didFailProvisionalLoadWithError:forFrame:) : @selector(webView:didFailLoadWithError:forFrame:))
                 object:error object:[webView mainFrame]];
}

- (void)remoteView:(WKRRemoteView *)view didReceiveTitle:(NSString *)title {
    (void)view;
    [mainFrameTitle release];
    mainFrameTitle = [title copy];
    [[[webView mainFrame] dataSource] _setTitle:title];
    [self _tellDelegate:@selector(webView:didReceiveTitle:forFrame:) object:title object:[webView mainFrame]];
}

- (void)remoteView:(WKRRemoteView *)view canGoBack:(BOOL)back canGoForward:(BOOL)forward {
    (void)view;
    canGoBack = back;
    canGoForward = forward;
}

// The runner died: the page is gone, and a load in progress failed.
- (void)remoteViewDidDisconnect:(WKRRemoteView *)view {
    (void)view;
    canGoBack = NO;
    canGoForward = NO;
    // the runner's frames, history and resources are gone with it
    syncedViewID = 0;
    [backForwardList _setItems:[NSArray array] currentIndex:-1];
    [resources removeAllObjects];
    [historyItems release];
    historyItems = nil;
    [[webView mainFrame] _endProvisionalDataSource];
    [[webView mainFrame] _removeAllChildren];
    [[frames allValues] makeObjectsPerformSelector:@selector(_detachFromWebView)];
    [frames removeAllObjects];
    if (loading) {
        NSDictionary *userInfo = [NSDictionary dictionaryWithObject:@"The page could not be loaded because the web content process ended."
                                                             forKey:NSLocalizedDescriptionKey];
        NSError *error = [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorNetworkConnectionLost userInfo:userInfo];
        loadingNavigation = 0;
        [self _setLoading:NO];
        [self _tellDelegate:@selector(webView:didFailLoadWithError:forFrame:) object:error object:[webView mainFrame]];
    }
}
@end

@implementation WebView

- (WebViewPrivate *)webViewState {
    @synchronized (self) {
        if (_private == nil) {
            _private = [[WebViewPrivate alloc] init];
            _private->webView = self;
            [[NSNotificationCenter defaultCenter] addObserver:_private selector:@selector(_preferencesChanged:)
                                                         name:@"WebPreferencesChangedNotification" object:nil];
        }
    }
    return _private;
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wobjc-designated-initializers"
- (instancetype)initWithFrame:(NSRect)frameRect {
    return [self initWithFrame:frameRect frameName:nil groupName:nil];
}
#pragma clang diagnostic pop

- (instancetype)initWithFrame:(NSRect)frameRect frameName:(NSString *)frameName groupName:(NSString *)groupName {
    self = [super initWithFrame:frameRect];
    if (self != nil) {
        WebViewPrivate *state = [self webViewState];
        state->frameName = [frameName copy];
        state->groupName = [groupName copy];
    }
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder {
    self = [super initWithCoder:coder];
    if (self != nil) {
        (void)[self webViewState];
    }
    return self;
}

- (void)dealloc {
    if (_private != nil) {
        // the view in the runner, and the frame, must not reach this view any more
        [_private->remote invalidate];
        [_private->mainFrame _detachFromWebView];
        _private->webView = nil;
    }
    [_private release];
    [super dealloc];
}

- (NSString *)preferencesIdentifier {
    return [[[self webViewState]->preferencesIdentifier retain] autorelease];
}

- (void)setPreferencesIdentifier:(NSString *)anIdentifier {
    NSString *copy = (anIdentifier != nil && [anIdentifier length] > 0) ? [anIdentifier copy] : nil;
    [[self webViewState]->preferencesIdentifier release];
    [self webViewState]->preferencesIdentifier = copy;
    [[self webViewState]->preferences release];
    if ([self webViewState]->preferencesIdentifier != nil) {
        [self webViewState]->preferences = [[WebPreferences alloc] initWithIdentifier:[self webViewState]->preferencesIdentifier];
    } else {
        [self webViewState]->preferences = nil;
    }
    [[self webViewState] _syncSettings];
}

- (WebPreferences *)preferences {
    if ([self webViewState]->preferences != nil) {
        return [[[self webViewState]->preferences retain] autorelease];
    }
    return [WebPreferences standardPreferences];
}

- (void)setPreferences:(WebPreferences *)prefs {
    if (prefs != [self webViewState]->preferences) {
        [[self webViewState]->preferences release];
        [self webViewState]->preferences = [prefs retain];
    }
    NSString *identCopy = [[[self webViewState]->preferences identifier] copy];
    [[self webViewState]->preferencesIdentifier release];
    [self webViewState]->preferencesIdentifier = identCopy;
    [[self webViewState] _syncSettings];
}

- (BOOL)drawsBackground { return [self webViewState]->drawsBackground; }
- (void)setDrawsBackground:(BOOL)flag {
    [self webViewState]->drawsBackground = flag;
    [[self webViewState] _syncSettings];
    [self setNeedsDisplay:YES];
}

- (BOOL)shouldCloseWithWindow { return [self webViewState]->shouldCloseWithWindow; }
- (void)setShouldCloseWithWindow:(BOOL)flag { [self webViewState]->shouldCloseWithWindow = flag; }

- (id)frameLoadDelegate { return [self webViewState]->frameLoadDelegate; }
- (void)setFrameLoadDelegate:(id)delegate {
    [self webViewState]->frameLoadDelegate = delegate;
    [[self webViewState] _syncSettings];
}

- (id)policyDelegate { return [self webViewState]->policyDelegate; }
- (void)setPolicyDelegate:(id)delegate {
    [self webViewState]->policyDelegate = delegate;
    [[self webViewState] _syncSettings];
}

- (id)UIDelegate { return [self webViewState]->UIDelegate; }
- (void)setUIDelegate:(id)delegate {
    [self webViewState]->UIDelegate = delegate;
    [[self webViewState] _syncSettings];
}

- (BOOL)isFlipped {
    return YES;
}

#pragma mark - Frames and loading

- (WebFrame *)mainFrame {
    WebViewPrivate *state = [self webViewState];
    if (state->mainFrame == nil) {
        state->mainFrame = [[WebFrame alloc] _initWithWebView:self name:state->frameName frameID:WKR_MAIN_FRAME_ID];
    }
    return state->mainFrame;
}

// The view in the runner, or nil when there is no runner.
- (WKRRemoteView *)_remoteView {
    WebViewPrivate *state = [self webViewState];
    if (state->remote == nil && [WKRRemoteView isAvailable]) {
        state->remote = [[WKRRemoteView alloc] initWithHostView:self owner:state kind:WKR_VIEW_KIND_LEGACY
                                                      frameName:state->frameName groupName:state->groupName];
    }
    return state->remote;
}

- (void)_loadRequest:(NSURLRequest *)request inFrame:(WebFrame *)frame {
    WKRRemoteView *remote = [self _remoteView];
    if ([request URL] == nil || [[self webViewState] _prepareRemoteView] == 0) {
        return;
    }
    [remote legacyLoadRequest:request inFrame:[frame _frameID]];
}

- (void)_loadData:(NSData *)data MIMEType:(NSString *)MIMEType textEncodingName:(NSString *)encodingName
          baseURL:(NSURL *)baseURL inFrame:(WebFrame *)frame {
    WKRRemoteView *remote = [self _remoteView];
    if ([[self webViewState] _prepareRemoteView] == 0) {
        return;
    }
    if ([frame _frameID] == WKR_MAIN_FRAME_ID) {
        [remote loadData:data MIMEType:MIMEType encodingName:encodingName baseURL:baseURL];
    } else {
        [remote legacyLoadData:data MIMEType:MIMEType encodingName:encodingName baseURL:baseURL inFrame:[frame _frameID]];
    }
}

- (void)_frame:(WebFrame *)frame performAction:(uint32_t)action {
    if ([frame _frameID] == WKR_MAIN_FRAME_ID) {
        if (action == WKR_FRAME_ACTION_STOP) {
            [[self webViewState]->remote stopLoading];
        } else {
            [[self webViewState]->remote reloadFromOrigin:(action == WKR_FRAME_ACTION_RELOAD_FROM_ORIGIN)];
        }
    } else {
        [[self webViewState]->remote legacyPerformAction:action inFrame:[frame _frameID]];
    }
}

- (NSString *)mainFrameURL {
    return [[[self webViewState]->mainFrameURL retain] autorelease];
}

- (void)setMainFrameURL:(NSString *)URLString {
    NSURL *URL = URLString ? [NSURL URLWithString:URLString] : nil;
    if (URL != nil) {
        [[self mainFrame] loadRequest:[NSURLRequest requestWithURL:URL]];
    }
}

- (NSString *)mainFrameTitle {
    NSString *title = [self webViewState]->mainFrameTitle;
    return title ? [[title retain] autorelease] : @"";
}

// The part of the page the view shows, as the runner's WebView draws it.
- (NSData *)dataWithPDFInsideRect:(NSRect)rect {
    NSData *data = [[self mainFrame] _PDFOfKind:WKR_PDF_VIEW rect:rect documentSize:NULL];
    return data != nil ? data : [super dataWithPDFInsideRect:rect];
}

- (NSImage *)mainFrameIcon {
    NSImage *icon = [self webViewState]->mainFrameIcon;
    return icon != nil ? [[icon retain] autorelease]
                       : [[WebIconDatabase sharedIconDatabase] defaultIconWithSize:WebIconSmallSize];
}

- (BOOL)isLoading {
    return [self webViewState]->loading;
}

- (BOOL)canGoBack {
    return [self webViewState]->canGoBack;
}

- (BOOL)canGoForward {
    return [self webViewState]->canGoForward;
}

- (BOOL)goBack {
    if (![self canGoBack]) {
        return NO;
    }
    return [[self webViewState]->remote goBy:-1] != 0;
}

- (BOOL)goForward {
    if (![self canGoForward]) {
        return NO;
    }
    return [[self webViewState]->remote goBy:1] != 0;
}

- (IBAction)takeStringURLFrom:(id)sender {
    [self setMainFrameURL:[sender stringValue]];
}

- (IBAction)stopLoading:(id)sender {
    (void)sender;
    [[self mainFrame] stopLoading];
}

- (IBAction)reload:(id)sender {
    (void)sender;
    [[self mainFrame] reload];
}

- (IBAction)reloadFromOrigin:(id)sender {
    (void)sender;
    [[self mainFrame] reloadFromOrigin];
}

- (IBAction)goBack:(id)sender {
    (void)sender;
    [self goBack];
}

- (IBAction)goForward:(id)sender {
    (void)sender;
    [self goForward];
}

#pragma mark - Delegates and settings

- (id)resourceLoadDelegate { return [self webViewState]->resourceLoadDelegate; }
- (void)setResourceLoadDelegate:(id)delegate {
    [self webViewState]->resourceLoadDelegate = delegate;
    [[self webViewState] _syncSettings];
}

// Not retained; a download that begins keeps it (proxy/WKRDownload.m).
- (id)downloadDelegate { return [self webViewState]->downloadDelegate; }
- (void)setDownloadDelegate:(id)delegate { [self webViewState]->downloadDelegate = delegate; }

- (NSString *)groupName { return [[[self webViewState]->groupName retain] autorelease]; }
- (void)setGroupName:(NSString *)name {
    // told to the runner when its view is made
    NSString *copy = [name copy];
    [[self webViewState]->groupName release];
    [self webViewState]->groupName = copy;
}

- (NSString *)customUserAgent { return [[[self webViewState]->customUserAgent retain] autorelease]; }
- (void)setCustomUserAgent:(NSString *)string {
    NSString *copy = [string copy];
    [[self webViewState]->customUserAgent release];
    [self webViewState]->customUserAgent = copy;
    [[self webViewState] _syncSettings];
}

- (NSString *)applicationNameForUserAgent { return [[[self webViewState]->applicationNameForUserAgent retain] autorelease]; }
- (void)setApplicationNameForUserAgent:(NSString *)name {
    NSString *copy = [name copy];
    [[self webViewState]->applicationNameForUserAgent release];
    [self webViewState]->applicationNameForUserAgent = copy;
    [[self webViewState] _syncSettings];
}

- (NSString *)customTextEncodingName { return [[[self webViewState]->customTextEncodingName retain] autorelease]; }
- (void)setCustomTextEncodingName:(NSString *)name {
    NSString *copy = [name copy];
    [[self webViewState]->customTextEncodingName release];
    [self webViewState]->customTextEncodingName = copy;
    [[self webViewState] _syncSettings];
}

- (float)textSizeMultiplier { return [self webViewState]->textSizeMultiplier; }
- (void)setTextSizeMultiplier:(float)multiplier {
    [self webViewState]->textSizeMultiplier = multiplier;
    [[self webViewState] _syncSettings];
}

- (BOOL)isEditable { return [self webViewState]->editable; }
- (void)setEditable:(BOOL)flag {
    [self webViewState]->editable = flag;
    [[self webViewState] _syncSettings];
}

// The runner's WebKit builds the user agent; this starts the runner if needed.
- (NSString *)userAgentForURL:(NSURL *)URL {
    if ([self webViewState]->customUserAgent != nil) {
        return [self customUserAgent];
    }
    [self _remoteView];
    if ([[self webViewState] _prepareRemoteView] == 0) {
        return @"";
    }
    return [[self webViewState]->remote legacyUserAgentForURL:URL];
}

- (double)estimatedProgress { return [self webViewState]->estimatedProgress; }

- (WebBackForwardList *)backForwardList {
    WebViewPrivate *state = [self webViewState];
    if (state->maintainsNoBackForwardList) {
        return nil;
    }
    if (state->backForwardList == nil) {
        state->backForwardList = [[WebBackForwardList alloc] init];
        [state->backForwardList _setWebView:self];
    }
    return state->backForwardList;
}

// Only hides the list; the runner keeps its history.
- (void)setMaintainsBackForwardList:(BOOL)flag { [self webViewState]->maintainsNoBackForwardList = !flag; }

- (BOOL)goToBackForwardItem:(WebHistoryItem *)item {
    NSInteger offset = [[self backForwardList] _offsetOfItem:item];
    if (offset == 0) {
        return NO;
    }
    return [[self webViewState]->remote goBy:(int)offset] != 0;
}

- (void)close {
    WebViewPrivate *state = [self webViewState];
    [state->remote invalidate];
    [state->remote release];
    state->remote = nil;
    state->syncedViewID = 0;
    state->frameLoadDelegate = nil;
    state->policyDelegate = nil;
    state->UIDelegate = nil;
    state->resourceLoadDelegate = nil;
    state->downloadDelegate = nil;
    [self setNeedsDisplay:YES];
}

#pragma mark - Display

- (void)drawRect:(NSRect)rect {
    WKRRemoteView *remote = [self webViewState]->remote;
    if ([self webViewState]->drawsBackground) {
        [[NSColor whiteColor] set];
        NSRectFill(rect);
    }
    [remote drawRect:rect];
}

- (void)setFrameSize:(NSSize)newSize {
    [super setFrameSize:newSize];
    [[self webViewState]->remote hostViewGeometryDidChange];
}

- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    [[self webViewState]->remote hostViewGeometryDidChange];
    WKRInputViewDidMoveToWindow(self);
}

#pragma mark - Input hooks (proxy/WKRInput.m has the event, text input and drag methods)

// Not -_remoteView, which creates the view object.
- (WKRRemoteView *)_inputRemoteView {
    return [self webViewState]->remote;
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
