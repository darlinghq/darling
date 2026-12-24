#import <WebKit/WebView.h>
#import <WebKit/WebFrame.h>
#import <objc/message.h>
#import "WebViewInternal.h"
#import "WKStubForwarding.h"
#import "proxy/WKRRemoteView.h"
#import "proxy/WKRInput.h"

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

// Class stub: Darling's WebKit has no legacy HTML view, so -isKindOfClass: checks against it fail.
@implementation WebHTMLView
@end

@interface WebPreferences : NSObject
+ (WebPreferences *)standardPreferences;
- (instancetype)initWithIdentifier:(NSString *)anIdentifier;
- (NSString *)identifier;
@end

// WebView keeps its state in one object, as Apple's header declares a single private pointer: on the
// legacy (fragile) Objective-C ABI of the i386 slice an @implementation cannot add instance variables.
// It is also the owner of the view in the WebKit runner, when there is one.
@interface WebViewPrivate : NSObject <WKRRemoteViewOwner> {
@public
    WebView *webView;             // not retained: it owns this object
    NSString *preferencesIdentifier;
    WebPreferences *preferences;
    BOOL drawsBackground;
    BOOL shouldCloseWithWindow;
    id frameLoadDelegate;
    id policyDelegate;
    id UIDelegate;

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
}
@end

@implementation WebViewPrivate
- (instancetype)init {
    self = [super init];
    if (self != nil) {
        drawsBackground = YES;
    }
    return self;
}

- (void)dealloc {
    [remote invalidate];
    [remote release];
    [mainFrame _detachFromWebView];
    [mainFrame release];
    [frameName release];
    [groupName release];
    [mainFrameURL release];
    [mainFrameTitle release];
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
    [self _tellDelegate:@selector(webView:didCommitLoadForFrame:) object:[webView mainFrame]];
}

- (void)remoteView:(WKRRemoteView *)view didFinishNavigation:(uint32_t)navigationID {
    (void)view;
    if (navigationID == loadingNavigation) {
        loadingNavigation = 0;
    }
    [self _setLoading:NO];
    [self _tellDelegate:@selector(webView:didFinishLoadForFrame:) object:[webView mainFrame]];
}

- (void)remoteView:(WKRRemoteView *)view didFailNavigation:(uint32_t)navigationID error:(NSError *)error provisional:(BOOL)provisional {
    (void)view;
    if (navigationID == loadingNavigation) {
        loadingNavigation = 0;
    }
    [self _setLoading:NO];
    [self _tellDelegate:(provisional ? @selector(webView:didFailProvisionalLoadWithError:forFrame:) : @selector(webView:didFailLoadWithError:forFrame:))
                 object:error object:[webView mainFrame]];
}

- (void)remoteView:(WKRRemoteView *)view didReceiveTitle:(NSString *)title {
    (void)view;
    [mainFrameTitle release];
    mainFrameTitle = [title copy];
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
}

- (BOOL)drawsBackground { return [self webViewState]->drawsBackground; }
- (void)setDrawsBackground:(BOOL)flag { [self webViewState]->drawsBackground = flag; }

- (BOOL)shouldCloseWithWindow { return [self webViewState]->shouldCloseWithWindow; }
- (void)setShouldCloseWithWindow:(BOOL)flag { [self webViewState]->shouldCloseWithWindow = flag; }

- (id)frameLoadDelegate { return [self webViewState]->frameLoadDelegate; }
- (void)setFrameLoadDelegate:(id)delegate { [self webViewState]->frameLoadDelegate = delegate; }

- (id)policyDelegate { return [self webViewState]->policyDelegate; }
- (void)setPolicyDelegate:(id)delegate { [self webViewState]->policyDelegate = delegate; }

- (id)UIDelegate { return [self webViewState]->UIDelegate; }
- (void)setUIDelegate:(id)delegate { [self webViewState]->UIDelegate = delegate; }

- (BOOL)isFlipped {
    return YES;
}

#pragma mark - Frames and loading

- (WebFrame *)mainFrame {
    WebViewPrivate *state = [self webViewState];
    if (state->mainFrame == nil) {
        state->mainFrame = [[WebFrame alloc] _initWithWebView:self name:state->frameName];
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

- (void)_loadURLString:(NSString *)URLString {
    [[self _remoteView] loadURLString:URLString];
}

- (void)_loadData:(NSData *)data MIMEType:(NSString *)MIMEType textEncodingName:(NSString *)encodingName baseURL:(NSURL *)baseURL {
    [[self _remoteView] loadData:data MIMEType:MIMEType encodingName:encodingName baseURL:baseURL];
}

- (void)_stopLoading {
    [[self webViewState]->remote stopLoading];
}

- (void)_reloadFromOrigin:(BOOL)fromOrigin {
    [[self webViewState]->remote reloadFromOrigin:fromOrigin];
}

- (NSString *)mainFrameURL {
    return [[[self webViewState]->mainFrameURL retain] autorelease];
}

- (void)setMainFrameURL:(NSString *)URLString {
    [self _loadURLString:URLString];
}

- (NSString *)mainFrameTitle {
    NSString *title = [self webViewState]->mainFrameTitle;
    return title ? [[title retain] autorelease] : @"";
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
    [self _stopLoading];
}

- (IBAction)reload:(id)sender {
    (void)sender;
    [self _reloadFromOrigin:NO];
}

- (IBAction)reloadFromOrigin:(id)sender {
    (void)sender;
    [self _reloadFromOrigin:YES];
}

- (IBAction)goBack:(id)sender {
    (void)sender;
    [self goBack];
}

- (IBAction)goForward:(id)sender {
    (void)sender;
    [self goForward];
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
