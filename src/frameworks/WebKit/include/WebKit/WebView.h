#import <Cocoa/Cocoa.h>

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

@class WebPreferences;

@interface WebView : NSView {
@private
    // Declared here rather than in the implementation: the fragile 32-bit runtime needs the layout in the header.
    NSString *_preferencesIdentifier;
    WebPreferences *_preferences;
    BOOL _drawsBackground;
    BOOL _shouldCloseWithWindow;
    id _frameLoadDelegate;
    id _policyDelegate;
    id _UIDelegate;
}
- (instancetype)initWithFrame:(NSRect)frameRect frameName:(NSString *)frameName groupName:(NSString *)groupName;
@property (nonatomic, copy) NSString *preferencesIdentifier;
@property (nonatomic, retain) WebPreferences *preferences;
@property (nonatomic) BOOL drawsBackground;
@property (nonatomic) BOOL shouldCloseWithWindow;
@property (nonatomic, assign) id frameLoadDelegate;
@property (nonatomic, assign) id policyDelegate;
@property (nonatomic, assign, setter=setUIDelegate:) id UIDelegate;
@end

@interface WebHTMLView : NSObject
@end

extern NSString *const WebViewDidChangeSelectionNotification;

extern NSString *WebViewProgressStartedNotification;
extern NSString *WebViewProgressEstimateChangedNotification;
extern NSString *WebViewProgressFinishedNotification;
