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

// The proxy side of one web view hosted by the runner: it creates the view there, forwards loads
// and geometry, maps the frame buffer and draws it into the host view, and reports navigation to
// its owner. Main thread only. See WKRClient.h for the language rules of this directory.

#import <AppKit/AppKit.h>
#include "WKRChannel.h"

@class WKRRemoteView;

// What the owner (the WebView or WKWebView proxy) is told, on the main thread.
@protocol WKRRemoteViewOwner
- (void)remoteView:(WKRRemoteView *)view didStartProvisionalNavigation:(uint32_t)navigationID URL:(NSString *)URL;
- (void)remoteView:(WKRRemoteView *)view didCommitNavigation:(uint32_t)navigationID URL:(NSString *)URL MIMEType:(NSString *)MIMEType;
- (void)remoteView:(WKRRemoteView *)view didFinishNavigation:(uint32_t)navigationID;
- (void)remoteView:(WKRRemoteView *)view didFailNavigation:(uint32_t)navigationID error:(NSError *)error provisional:(BOOL)provisional;
- (void)remoteView:(WKRRemoteView *)view didReceiveTitle:(NSString *)title;
- (void)remoteView:(WKRRemoteView *)view canGoBack:(BOOL)canGoBack canGoForward:(BOOL)canGoForward;
// The runner went away: the view shows nothing until it is used again (which starts a new runner).
- (void)remoteViewDidDisconnect:(WKRRemoteView *)view;
@end

@interface WKRRemoteView : NSObject {
@private
    NSView *_hostView;           // not retained: it owns us
    id _owner;                   // not retained
    uint32_t _kind;
    NSString *_frameName;
    NSString *_groupName;
    uint32_t _viewID;            // 0 while there is no view in a runner
    uint32_t _nextNavigationID;

    vm_address_t _surface;
    vm_size_t _surfaceSize;
    uint32_t _surfaceID;
    uint32_t _surfaceWidth;
    uint32_t _surfaceHeight;
    uint32_t _surfaceStride;
    uint32_t _pendingFrame;      // a frame to acknowledge once drawn, or 0
}

// Whether views can be hosted at all: a runner is installed.
+ (BOOL)isAvailable;

- (id)initWithHostView:(NSView *)hostView owner:(id)owner kind:(uint32_t)kind
             frameName:(NSString *)frameName groupName:(NSString *)groupName;

// The navigation ID of the load, or 0 if no runner could take it.
- (uint32_t)loadURLString:(NSString *)URLString;
- (uint32_t)loadData:(NSData *)data MIMEType:(NSString *)MIMEType encodingName:(NSString *)encodingName baseURL:(NSURL *)baseURL;
- (uint32_t)reloadFromOrigin:(BOOL)fromOrigin;
- (uint32_t)goBy:(int)steps;
- (void)stopLoading;

// The host view's size or window (backing scale) changed.
- (void)hostViewGeometryDidChange;
// Draws the latest frame into the current graphics context of the host view.
- (void)drawRect:(NSRect)rect;

// Called by the client.
- (void)handleMessage:(WKRMessage *)message;
- (void)runnerDidDisconnect;

// Destroys the view in the runner; no more owner calls.
- (void)invalidate;

@end
