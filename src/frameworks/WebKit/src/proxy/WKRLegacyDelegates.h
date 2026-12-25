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

// The legacy (WebKit 1) API of the proxy over the runner: what WebView asks of its view in the
// runner, and the runner's events and delegate questions. See WKRClient.h for the language rules.

#import "../WebViewInternal.h"

@interface WKRRemoteView (WKRLegacy)
// A load with every field of the request, in the frame named.
- (void)legacyLoadRequest:(NSURLRequest *)request inFrame:(uint32_t)frameID;
- (void)legacyLoadData:(NSData *)data MIMEType:(NSString *)MIMEType encodingName:(NSString *)encodingName
               baseURL:(NSURL *)baseURL inFrame:(uint32_t)frameID;
- (void)legacyPerformAction:(uint32_t)action inFrame:(uint32_t)frameID;
- (NSData *)legacyDataOfFrame:(uint32_t)frameID;
- (NSString *)legacyUserAgentForURL:(NSURL *)URL;
- (BOOL)legacyAttach;
@end

@interface WebViewPrivate (WKRLegacy)
// Makes the view in the runner and sends it the settings if it is new. 0 without a runner.
- (uint32_t)_prepareRemoteView;
// Sends settings, preferences and the delegate mask again, if there is a view to send them to.
- (void)_syncSettings;
- (void)_preferencesChanged:(NSNotification *)notification;
@end

// Page icons, file inputs, archives and PDF (WKRLegacyLoading.m).
@interface WKRRemoteView (WKRLegacyLoading)
// kind and action: WKR_ARCHIVE_*.
- (NSData *)legacyArchive:(uint32_t)kind ofFrame:(uint32_t)frameID;
- (void)legacySendArchive:(NSData *)data action:(uint32_t)action toFrame:(uint32_t)frameID;
// kind: WKR_PDF_*. size may be NULL.
- (NSData *)legacyPDF:(uint32_t)kind rect:(NSRect)rect ofFrame:(uint32_t)frameID documentSize:(NSSize *)size;
@end

@interface WebViewPrivate (WKRLegacyLoading)
- (BOOL)_wantsOpenPanel;
- (BOOL)_handleLoadingMessage:(WKRMessage *)message;
// Tells the observers and the frame load delegate.
- (void)_setMainFrameIcon:(NSImage *)icon;
@end
