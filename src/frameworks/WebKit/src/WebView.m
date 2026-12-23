#import <WebKit/WebView.h>
#import "WKStubForwarding.h"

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
@interface WebViewPrivate : NSObject {
@public
    NSString *preferencesIdentifier;
    WebPreferences *preferences;
    BOOL drawsBackground;
    BOOL shouldCloseWithWindow;
    id frameLoadDelegate;
    id policyDelegate;
    id UIDelegate;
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
    [preferencesIdentifier release];
    [preferences release];
    [super dealloc];
}
@end

@implementation WebView

- (WebViewPrivate *)webViewState {
    @synchronized (self) {
        if (_private == nil) {
            _private = [[WebViewPrivate alloc] init];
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
    (void)frameName;
    (void)groupName;
    self = [super initWithFrame:frameRect];
    if (self != nil) {
        (void)[self webViewState];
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

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
