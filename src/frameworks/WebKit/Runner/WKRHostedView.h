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

#import <AppKit/AppKit.h>
#include "WKRChannel.h"

@class WebView, WebFrame;

// One web view the runner hosts for a client's proxy view: a real WebView in a window that is never
// shown, drawn into frame buffers the client maps.
@interface WKRHostedView : NSObject

- (instancetype)initWithChannel:(WKRChannel *)channel viewID:(uint32_t)viewID kind:(uint32_t)kind
                          width:(double)width height:(double)height scale:(double)scale
                      frameName:(NSString *)frameName groupName:(NSString *)groupName;

// Handles a message addressed to this view.
- (void)handleMessage:(WKRMessage *)message;

// Releases the web view and the buffers; no more messages are sent for the view.
- (void)close;

// For the categories that handle an area's messages.
@property (nonatomic, readonly) WKRChannel *channel;    // NULL after -close
@property (nonatomic, readonly) uint32_t viewID;
@property (nonatomic, readonly) NSView *contentView;    // what is drawn: the web view of either kind
@property (nonatomic, readonly) WebView *webView;       // nil for a view of the modern kind
// The whole view is drawn again in the next frame (changes that do not invalidate any view).
- (void)setNeedsFrame;

// For a subclass that shows another kind of view (WKRModernHostedView). The base class makes and
// closes a WebView and draws what its views invalidated.
- (NSView *)makeContentViewWithFrame:(NSRect)frame frameName:(NSString *)frameName groupName:(NSString *)groupName;
- (void)closeContentView;
// YES: the view cannot be drawn in this process (its page is composited elsewhere); each frame is
// a whole picture from -captureContentImage:, taken when -contentNeedsFrame says so.
- (BOOL)capturesContentImage;
- (BOOL)contentNeedsFrame;
// Calls completion once, on the main thread, with the picture of the view or NULL.
- (void)captureContentImage:(void (^)(CGImageRef image))completion;

@end

// The frames of the view as the client names them (WKRHostedView+Legacy.m).
@interface WKRHostedView (Frames)
- (WebFrame *)frameWithIdentifier:(uint32_t)identifier;
- (void)writeFrame:(WebFrame *)frame to:(WKRWriter *)w;
// The ID, the parent's ID and the name (WKR_DOM_FRAME).
- (NSArray *)packedFrame:(WebFrame *)frame;
@end

// Implemented, if at all, by the category of an area in its own file (WKRHostedView+<Area>.m).
// Each is offered every message of the view before the built-in handling, with the body positioned
// after the common header, and returns YES if it dealt with it (including any reply).
@interface WKRHostedView (Areas)
- (BOOL)handleLegacyMessage:(WKRMessage *)message;
- (BOOL)handleInputMessage:(WKRMessage *)message;
- (BOOL)handleScriptMessage:(WKRMessage *)message;
@end

// The registry of the runner's views (WKRRunnerMain.m), for a view created for a page's new window.
void WKRRunnerAddView(uint32_t viewID, WKRHostedView *view);

// Tells the client of changed cookies, if there are any, before what it is told next.
void WKRRunnerSendCookies(void);
