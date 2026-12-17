#import <WebKit/WebView.h>
#import "WKStubForwarding.h"

NSString *WebElementImageKey = @"WebElementImage";
NSString *WebElementImageURLKey = @"WebElementImageURL";
NSString *WebElementLinkLabelKey = @"WebElementLinkLabel";
NSString *WebElementLinkTargetFrameKey = @"WebElementTargetFrame";
NSString *WebElementLinkTitleKey = @"WebElementLinkTitle";
NSString *WebElementLinkURLKey = @"WebElementLinkURL";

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

@implementation WebView {
    NSString *_preferencesIdentifier;
    WebPreferences *_preferences;
    BOOL _drawsBackground;
    BOOL _shouldCloseWithWindow;
    id _frameLoadDelegate;
    id _policyDelegate;
    id _UIDelegate;
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wobjc-designated-initializers"
- (instancetype)initWithFrame:(NSRect)frameRect {
    return [self initWithFrame:frameRect frameName:nil groupName:nil];
}
#pragma clang diagnostic pop

- (instancetype)initWithFrame:(NSRect)frameRect frameName:(NSString *)frameName groupName:(NSString *)groupName {
    (void)frameName;
    (void)groupName;
    self = [super initWithFrame:frameRect];
    if (self != nil) {
        _drawsBackground = YES;
    }
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder {
    self = [super initWithCoder:coder];
    if (self != nil) {
        _drawsBackground = YES;
    }
    return self;
}

- (void)dealloc {
    [_preferencesIdentifier release];
    [_preferences release];
    [super dealloc];
}

- (NSString *)preferencesIdentifier {
    return [[_preferencesIdentifier retain] autorelease];
}

- (void)setPreferencesIdentifier:(NSString *)anIdentifier {
    NSString *copy = (anIdentifier != nil && [anIdentifier length] > 0) ? [anIdentifier copy] : nil;
    [_preferencesIdentifier release];
    _preferencesIdentifier = copy;
    [_preferences release];
    if (_preferencesIdentifier != nil) {
        _preferences = [[WebPreferences alloc] initWithIdentifier:_preferencesIdentifier];
    } else {
        _preferences = nil;
    }
}

- (WebPreferences *)preferences {
    if (_preferences != nil) {
        return [[_preferences retain] autorelease];
    }
    return [WebPreferences standardPreferences];
}

- (void)setPreferences:(WebPreferences *)prefs {
    if (prefs != _preferences) {
        [_preferences release];
        _preferences = [prefs retain];
    }
    NSString *identCopy = [[_preferences identifier] copy];
    [_preferencesIdentifier release];
    _preferencesIdentifier = identCopy;
}

- (BOOL)drawsBackground { return _drawsBackground; }
- (void)setDrawsBackground:(BOOL)flag { _drawsBackground = flag; }

- (BOOL)shouldCloseWithWindow { return _shouldCloseWithWindow; }
- (void)setShouldCloseWithWindow:(BOOL)flag { _shouldCloseWithWindow = flag; }

- (id)frameLoadDelegate { return _frameLoadDelegate; }
- (void)setFrameLoadDelegate:(id)delegate { _frameLoadDelegate = delegate; }

- (id)policyDelegate { return _policyDelegate; }
- (void)setPolicyDelegate:(id)delegate { _policyDelegate = delegate; }

- (id)UIDelegate { return _UIDelegate; }
- (void)setUIDelegate:(id)delegate { _UIDelegate = delegate; }

- (BOOL)isFlipped {
    return YES;
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
