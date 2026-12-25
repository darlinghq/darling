#import <Cocoa/Cocoa.h>
#import <WebKit/WebDocument.h>

extern NSString *WebElementImageKey;
extern NSString *WebElementImageURLKey;
extern NSString *WebElementLinkLabelKey;
extern NSString *WebElementLinkTargetFrameKey;
extern NSString *WebElementLinkTitleKey;
extern NSString *WebElementLinkURLKey;
extern NSString *WebElementDOMNodeKey;
extern NSString *WebElementFrameKey;
extern NSString *WebElementIsSelectedKey;

extern NSString *WebActionElementKey;
extern NSString *WebActionModifierFlagsKey;
extern NSString *WebActionOriginalURLKey;

@class WebBackForwardList;
@class WebHistoryItem;
@class WebFrame;
@class WebPreferences;
@class WebViewPrivate;

@interface WebView : NSView {
@private
    WebViewPrivate *_private;
}
- (instancetype)initWithFrame:(NSRect)frameRect frameName:(NSString *)frameName groupName:(NSString *)groupName;
@property (nonatomic, copy) NSString *preferencesIdentifier;
@property (nonatomic, retain) WebPreferences *preferences;
@property (nonatomic) BOOL drawsBackground;
@property (nonatomic) BOOL shouldCloseWithWindow;
@property (nonatomic, assign) id frameLoadDelegate;
@property (nonatomic, assign) id policyDelegate;
@property (nonatomic, assign, setter=setUIDelegate:) id UIDelegate;

- (WebFrame *)mainFrame;
- (NSString *)mainFrameURL;
- (void)setMainFrameURL:(NSString *)URLString;
- (NSString *)mainFrameTitle;
- (NSImage *)mainFrameIcon;
- (BOOL)isLoading;
- (BOOL)canGoBack;
- (BOOL)canGoForward;
- (BOOL)goBack;
- (BOOL)goForward;

- (IBAction)takeStringURLFrom:(id)sender;
- (IBAction)stopLoading:(id)sender;
- (IBAction)reload:(id)sender;
- (IBAction)reloadFromOrigin:(id)sender;
- (IBAction)goBack:(id)sender;
- (IBAction)goForward:(id)sender;

@property (nonatomic, assign) id resourceLoadDelegate;
@property (nonatomic, assign) id downloadDelegate;
@property (nonatomic, copy) NSString *customUserAgent;
@property (nonatomic, copy) NSString *applicationNameForUserAgent;
@property (nonatomic, copy) NSString *customTextEncodingName;
@property (nonatomic) float textSizeMultiplier;
@property (nonatomic, getter=isEditable) BOOL editable;
@property (nonatomic, copy) NSString *groupName;

- (NSString *)userAgentForURL:(NSURL *)URL;
- (double)estimatedProgress;
- (WebBackForwardList *)backForwardList;
- (void)setMaintainsBackForwardList:(BOOL)flag;
- (BOOL)goToBackForwardItem:(WebHistoryItem *)item;
- (void)close;
@end

@class WebHTMLViewPrivate;

// The document view of an HTML page (WebFrameView -documentView).
@interface WebHTMLView : NSView <WebDocumentView> {
@package
    WebHTMLViewPrivate *_private;
}
@end

extern NSString *const WebViewDidBeginEditingNotification;
extern NSString *const WebViewDidChangeSelectionNotification;

extern NSString *WebViewProgressStartedNotification;
extern NSString *WebViewProgressEstimateChangedNotification;
extern NSString *WebViewProgressFinishedNotification;
