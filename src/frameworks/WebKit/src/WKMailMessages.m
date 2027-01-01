/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

// Private WebKit messages that Mail sends. This stub hands none of them to a web view, so they are
// stubs unless a comment says otherwise (see ../PROVENANCE.md). The types are those of WebKit's own headers.
// Only for the 64-bit macOS framework.
#if __LP64__ && !defined(DARLING_WEBKIT_UIKIT)

#import <WebKit/WKPreferences.h>
#import <WebKit/WKUserContentController.h>
#import <WebKit/WKWebView.h>
#import <WebKit/WKWebViewConfiguration.h>
#import <WebKit/WKWebpagePreferences.h>
#import <WebKit/_WKUserStyleSheet.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>

@implementation WKPreferences (DarlingMail)
- (void)_setPunchOutWhiteBackgroundsInDarkMode:(BOOL)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
- (void)_setEditableLinkBehavior:(NSInteger)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
// WebKit's own default.
- (NSUInteger)_defaultFontSize {
    DARLING_NOT_IMPLEMENTED();
    return 16;
}
@end

@implementation WKWebViewConfiguration (DarlingMail)
- (void)_setGroupIdentifier:(NSString *)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
- (void)_setAttachmentElementEnabled:(BOOL)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
- (void)_setAttachmentFileWrapperClass:(Class)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
- (void)_setImageControlsEnabled:(BOOL)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
- (void)_setColorFilterEnabled:(BOOL)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
- (void)_setUndoManagerAPIEnabled:(BOOL)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
- (void)_setAdditionalSupportedImageTypes:(NSArray<NSString *> *)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
@end

@implementation WKWebpagePreferences (DarlingMail)
- (void)_setNetworkConnectionIntegrityPolicy:(NSUInteger)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
@end

@implementation WKUserContentController (DarlingMail)
- (void)_addUserStyleSheet:(_WKUserStyleSheet *)userStyleSheet {
    (void)userStyleSheet;
    DARLING_NOT_IMPLEMENTED();
}
- (void)_removeUserStyleSheet:(_WKUserStyleSheet *)userStyleSheet {
    (void)userStyleSheet;
    DARLING_NOT_IMPLEMENTED();
}
@end

@implementation WKWebView (DarlingMail)
- (void)_setUseSystemAppearance:(BOOL)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
- (void)_setUsePlatformFindUI:(BOOL)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
- (void)_setAlwaysShowsVerticalScroller:(BOOL)value {
    (void)value;
    DARLING_NOT_IMPLEMENTED();
}
// This stub has no web process to name, no remote object registry and no spelling document.
- (pid_t)_webProcessIdentifier {
    DARLING_NOT_IMPLEMENTED();
    return 0;
}
- (id)_remoteObjectRegistry {
    DARLING_NOT_IMPLEMENTED();
    return nil;
}
- (NSInteger)_spellCheckerDocumentTag {
    DARLING_NOT_IMPLEMENTED();
    return 0;
}
// Kept and read back; no event ever happens.
- (NSUInteger)_observedRenderingProgressEvents {
    return [objc_getAssociatedObject(self, @selector(_observedRenderingProgressEvents)) unsignedIntegerValue];
}
- (void)_setObservedRenderingProgressEvents:(NSUInteger)events {
    objc_setAssociatedObject(self, @selector(_observedRenderingProgressEvents), @(events), OBJC_ASSOCIATION_RETAIN);
}
@end

#endif
