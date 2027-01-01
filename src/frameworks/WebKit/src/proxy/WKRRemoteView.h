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

// The proxy side of one web view hosted by the runner: it creates the view there, forwards loads,
// geometry, visibility and -drawsBackground of the host view, maps the frame buffers and draws the
// shown one into the host view, and reports navigation to its owner. Main thread only. See WKRClient.h for the language rules of this directory.

#ifdef DARLING_WEBKIT_UIKIT
#import <UIKit/UIView.h>
typedef UIView WKRHostView;
#else
#import <AppKit/AppKit.h>
typedef NSView WKRHostView;
#endif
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
#ifdef DARLING_WEBKIT_UIKIT
- (void)remoteView:(WKRRemoteView *)view didPresentFrame:(CGImageRef)image scale:(CGFloat)scale;
#endif
@end

// What the owner may implement in addition.
@interface NSObject (WKRRemoteViewOwnerAreas)
// A message of the view that is none of the ones above (the areas of other work packages; see
// WKRProtocol.h). YES if it was dealt with, including any reply.
- (BOOL)remoteView:(WKRRemoteView *)view handleMessage:(WKRMessage *)message;
@end

// One surface of the runner, as mapped here.
typedef struct WKRMappedSurface {
    vm_address_t address;        // 0 for none
    vm_size_t size;
    vm_size_t distance;          // from buffer 0 to buffer 1
    uint32_t surfaceID;
    uint32_t width;              // pixels
    uint32_t height;
    uint32_t stride;
    double scale;
} WKRMappedSurface;

@interface WKRRemoteView : NSObject {
@private
    WKRHostView *_hostView;           // not retained: it owns us
    id _owner;                   // not retained
    uint32_t _kind;
    NSString *_frameName;
    NSString *_groupName;
    uint32_t _viewID;            // 0 while there is no view in a runner
    uint32_t _nextNavigationID;

    WKRMappedSurface _shown;           // drawn
    WKRMappedSurface _next;            // of another size, until its first frame arrives
    uint32_t _front;             // the buffer of _shown that holds the latest frame
    NSTimer *_stateTimer;        // watches the host view while there is a view in the runner

    // what the runner was last told of the host view
    NSSize _sentSize;
    double _sentScale;
    BOOL _sentVisible;
#ifdef DARLING_WEBKIT_UIKIT
    BOOL _sentKeyWindow;
    BOOL _sentActive;
    CGImageRef _frameImage;
    NSString *_dataStoreIdentifier;
    BOOL _persistentDataStore;
    NSArray *_urlSchemes;
#endif
    BOOL _sentDrawsBackground;
}

// Whether views can be hosted at all: a runner is installed.
+ (BOOL)isAvailable;

- (id)initWithHostView:(WKRHostView *)hostView owner:(id)owner kind:(uint32_t)kind
             frameName:(NSString *)frameName groupName:(NSString *)groupName;

// The navigation ID of the load, or 0 if no runner could take it.
- (uint32_t)loadURLString:(NSString *)URLString;
- (uint32_t)loadData:(NSData *)data MIMEType:(NSString *)MIMEType encodingName:(NSString *)encodingName baseURL:(NSURL *)baseURL;
- (uint32_t)reloadFromOrigin:(BOOL)fromOrigin;
- (uint32_t)goBy:(int)steps;
- (void)stopLoading;

// The host view's size or window (backing scale) changed.
- (void)hostViewGeometryDidChange;
// The ID of the view in the runner, 0 while there is none; -ensureViewID creates it (and starts
// the runner) if needed.
- (uint32_t)viewID;
- (uint32_t)ensureViewID;
#ifdef DARLING_WEBKIT_UIKIT
- (void)usePersistentDataStore:(BOOL)persistent identifier:(NSString *)identifier;
// The schemes of the configuration's handlers; told to the runner when the view is created.
- (void)useURLSchemes:(NSArray *)schemes;
- (CGImageRef)currentFrameImage;
- (double)currentFrameScale;
#else
// Draws the latest frame into the current graphics context of the host view.
- (void)drawRect:(NSRect)rect;
#endif
- (id)owner;

// Called by the client.
- (void)handleMessage:(WKRMessage *)message;
- (void)runnerDidDisconnect;      // forgets the view in the dead runner
- (void)tellOwnerOfDisconnect;

// Destroys the view in the runner; no more owner calls.
- (void)invalidate;

@end
