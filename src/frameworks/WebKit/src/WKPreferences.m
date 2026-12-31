/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
 Copyright (C) 2026 Marco Rolappe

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

@implementation WKPreferences {
    BOOL _developerExtras, _fullScreen, _javaScriptClipboard, _domPaste;
    BOOL _allowFileAccess;
    BOOL _allowsPictureInPicture;
}

@synthesize minimumFontSize = _minimumFontSize;
@synthesize javaScriptCanOpenWindowsAutomatically = _javaScriptCanOpenWindowsAutomatically;
@synthesize javaScriptEnabled = _javaScriptEnabled;
#ifndef DARLING_WEBKIT_UIKIT
@synthesize tabFocusesLinks = _tabFocusesLinks;
#endif
@synthesize fraudulentWebsiteWarningEnabled = _fraudulentWebsiteWarningEnabled;
@synthesize siteSpecificQuirksModeEnabled = _siteSpecificQuirksModeEnabled;
@synthesize textInteractionEnabled = _textInteractionEnabled;
@synthesize elementFullscreenEnabled = _elementFullscreenEnabled;

- (instancetype)init {
    if ((self = [super init])) {
        _javaScriptEnabled = YES;
#ifndef DARLING_WEBKIT_UIKIT
        _javaScriptCanOpenWindowsAutomatically = YES;
#endif
        _fraudulentWebsiteWarningEnabled = YES;
        _siteSpecificQuirksModeEnabled = YES;
        _textInteractionEnabled = YES;
#ifdef DARLING_WEBKIT_UIKIT
        // QUIRK: a Mac Catalyst program does not suspend inactive views. Observed on macOS
        // 26.7.3 (black box). Test: tests/src/wkwebview_values.m.
        // Not @available: its runtime helper is not linked into the frameworks.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
        _inactiveSchedulingPolicy = WKInactiveSchedulingPolicyNone;
#pragma clang diagnostic pop
#endif
    }
    return self;
}

#ifndef DARLING_WEBKIT_UIKIT
// Java and plug-ins are no longer supported.
- (BOOL)javaEnabled { return NO; }
- (void)setJavaEnabled:(BOOL)enabled {}
- (BOOL)plugInsEnabled { return NO; }
- (void)setPlugInsEnabled:(BOOL)enabled {}
#endif

// Programs reach these by key-value coding; on macOS there are no public accessors. The values
// are only stored: the renderer is not told.
- (BOOL)_developerExtrasEnabled { return _developerExtras; }
- (void)_setDeveloperExtrasEnabled:(BOOL)flag { _developerExtras = flag; }
- (BOOL)_fullScreenEnabled { return _fullScreen; }
- (void)_setFullScreenEnabled:(BOOL)flag { _fullScreen = flag; }
- (BOOL)_javaScriptCanAccessClipboard { return _javaScriptClipboard; }
- (void)_setJavaScriptCanAccessClipboard:(BOOL)flag { _javaScriptClipboard = flag; }
// The getter is spelled differently on macOS too, so "DOMPasteAllowed" can be set but not read.
- (BOOL)_domPasteAllowed { return _domPaste; }
- (void)_setDOMPasteAllowed:(BOOL)flag { _domPaste = flag; }

static NSArray<NSString *> *boolPreferenceKeys(void) {
    return @[@"javaScriptCanOpenWindowsAutomatically", @"javaScriptEnabled", @"shouldPrintBackgrounds",
#ifndef DARLING_WEBKIT_UIKIT
        @"tabFocusesLinks",
#endif
        @"fraudulentWebsiteWarningEnabled", @"siteSpecificQuirksModeEnabled",
        @"textInteractionEnabled", @"elementFullscreenEnabled"];
}

+ (BOOL)supportsSecureCoding { return YES; }

- (void)encodeWithCoder:(NSCoder *)coder {
    [coder encodeDouble:_minimumFontSize forKey:@"minimumFontSize"];
    [coder encodeInteger:_inactiveSchedulingPolicy forKey:@"inactiveSchedulingPolicy"];
    for (NSString *key in boolPreferenceKeys()) {
        [coder encodeBool:[[self valueForKey:key] boolValue] forKey:key];
    }
}

- (instancetype)initWithCoder:(NSCoder *)coder {
    if ((self = [self init])) {
        if ([coder containsValueForKey:@"minimumFontSize"]) {
            _minimumFontSize = [coder decodeDoubleForKey:@"minimumFontSize"];
        }
        if ([coder containsValueForKey:@"inactiveSchedulingPolicy"]) {
            NSInteger policy = [coder decodeIntegerForKey:@"inactiveSchedulingPolicy"];
            if (policy >= 0 && policy <= 2) {
                _inactiveSchedulingPolicy = policy;
            }
        }
        for (NSString *key in boolPreferenceKeys()) {
            if ([coder containsValueForKey:key]) {
                [self setValue:[NSNumber numberWithBool:[coder decodeBoolForKey:key]] forKey:key];
            }
        }
    }
    return self;
}

// Programs reach these by key-value coding, under the names without the underscore; on macOS
// only the underscored accessors exist. The values are only stored: the renderer is not told.
- (BOOL)_allowFileAccessFromFileURLs { return _allowFileAccess; }
- (void)_setAllowFileAccessFromFileURLs:(BOOL)flag { _allowFileAccess = flag; }
- (BOOL)_allowsPictureInPictureMediaPlayback { return _allowsPictureInPicture; }
- (void)_setAllowsPictureInPictureMediaPlayback:(BOOL)flag { _allowsPictureInPicture = flag; }

@end

#else

// The 32-bit slice has the fragile Objective-C runtime (no instance variables beyond the public
// header's, which has none) and manual reference counting: the values are associated objects.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#pragma clang diagnostic ignored "-Wprotocol"
#import <objc/runtime.h>

static char kMinimumFontSize, kWindows, kJavaScript, kTabFocus, kAllowFileAccess, kPictureInPicture;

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
static char kDeveloperExtras, kFullScreen, kJavaScriptClipboard, kDOMPaste;
// Only stored, see above.
- (BOOL)_developerExtrasEnabled { return [objc_getAssociatedObject(self, &kDeveloperExtras) boolValue]; }
- (void)_setDeveloperExtrasEnabled:(BOOL)flag { setFlag(self, &kDeveloperExtras, flag); }
- (BOOL)_fullScreenEnabled { return [objc_getAssociatedObject(self, &kFullScreen) boolValue]; }
- (void)_setFullScreenEnabled:(BOOL)flag { setFlag(self, &kFullScreen, flag); }
- (BOOL)_javaScriptCanAccessClipboard { return [objc_getAssociatedObject(self, &kJavaScriptClipboard) boolValue]; }
- (void)_setJavaScriptCanAccessClipboard:(BOOL)flag { setFlag(self, &kJavaScriptClipboard, flag); }
- (BOOL)_domPasteAllowed { return [objc_getAssociatedObject(self, &kDOMPaste) boolValue]; }
- (void)_setDOMPasteAllowed:(BOOL)flag { setFlag(self, &kDOMPaste, flag); }
- (BOOL)_allowFileAccessFromFileURLs { return [objc_getAssociatedObject(self, &kAllowFileAccess) boolValue]; }
- (void)_setAllowFileAccessFromFileURLs:(BOOL)flag { setFlag(self, &kAllowFileAccess, flag); }
- (BOOL)_allowsPictureInPictureMediaPlayback { return [objc_getAssociatedObject(self, &kPictureInPicture) boolValue]; }
- (void)_setAllowsPictureInPictureMediaPlayback:(BOOL)flag { setFlag(self, &kPictureInPicture, flag); }

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#endif
