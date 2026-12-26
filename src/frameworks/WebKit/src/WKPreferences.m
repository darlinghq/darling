/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <WebKit/WKPreferences.h>
#import "WKStubForwarding.h"

// The new implementation is 64-bit only, like WebKit2 on macOS; the 32-bit slice keeps the stub.
#if __LP64__

@interface WKPreferences ()
@property (nonatomic) BOOL allowFileAccessFromFileURLs;
@property (nonatomic) BOOL allowUniversalAccessFromFileURLs;
@end

@implementation WKPreferences

@synthesize minimumFontSize = _minimumFontSize;
@synthesize javaScriptCanOpenWindowsAutomatically = _javaScriptCanOpenWindowsAutomatically;
@synthesize javaScriptEnabled = _javaScriptEnabled;
@synthesize tabFocusesLinks = _tabFocusesLinks;
@synthesize fraudulentWebsiteWarningEnabled = _fraudulentWebsiteWarningEnabled;
@synthesize siteSpecificQuirksModeEnabled = _siteSpecificQuirksModeEnabled;
@synthesize textInteractionEnabled = _textInteractionEnabled;
@synthesize elementFullscreenEnabled = _elementFullscreenEnabled;
@synthesize allowFileAccessFromFileURLs = _allowFileAccessFromFileURLs;
@synthesize allowUniversalAccessFromFileURLs = _allowUniversalAccessFromFileURLs;

- (instancetype)init {
    if ((self = [super init])) {
        _javaScriptEnabled = YES;
        _javaScriptCanOpenWindowsAutomatically = YES;
        _fraudulentWebsiteWarningEnabled = YES;
        _siteSpecificQuirksModeEnabled = YES;
        _textInteractionEnabled = YES;
    }
    return self;
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#else

// The 32-bit slice has the fragile Objective-C runtime (no instance variables beyond the public
// header's, which has none) and manual reference counting: the values are associated objects.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#import <objc/runtime.h>

static char kMinimumFontSize, kWindows, kJavaScript, kTabFocus, kAllowFileAccess, kAllowUniversalAccess;

static void setFlag(id object, const void *key, BOOL value) {
    objc_setAssociatedObject(object, key, [NSNumber numberWithBool:value], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@implementation WKPreferences

- (instancetype)init {
    if ((self = [super init])) {
        setFlag(self, &kJavaScript, YES);
        setFlag(self, &kWindows, YES);
    }
    return self;
}

- (CGFloat)minimumFontSize { return (CGFloat)[objc_getAssociatedObject(self, &kMinimumFontSize) doubleValue]; }
- (void)setMinimumFontSize:(CGFloat)size {
    objc_setAssociatedObject(self, &kMinimumFontSize, [NSNumber numberWithDouble:size], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
- (BOOL)javaScriptCanOpenWindowsAutomatically { return [objc_getAssociatedObject(self, &kWindows) boolValue]; }
- (void)setJavaScriptCanOpenWindowsAutomatically:(BOOL)flag { setFlag(self, &kWindows, flag); }
- (BOOL)javaScriptEnabled { return [objc_getAssociatedObject(self, &kJavaScript) boolValue]; }
- (void)setJavaScriptEnabled:(BOOL)flag { setFlag(self, &kJavaScript, flag); }
- (BOOL)tabFocusesLinks { return [objc_getAssociatedObject(self, &kTabFocus) boolValue]; }
- (void)setTabFocusesLinks:(BOOL)flag { setFlag(self, &kTabFocus, flag); }
- (BOOL)allowFileAccessFromFileURLs { return [objc_getAssociatedObject(self, &kAllowFileAccess) boolValue]; }
- (void)setAllowFileAccessFromFileURLs:(BOOL)flag { setFlag(self, &kAllowFileAccess, flag); }
- (BOOL)allowUniversalAccessFromFileURLs { return [objc_getAssociatedObject(self, &kAllowUniversalAccess) boolValue]; }
- (void)setAllowUniversalAccessFromFileURLs:(BOOL)flag { setFlag(self, &kAllowUniversalAccess, flag); }

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#endif
