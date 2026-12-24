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

@class WebView;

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

@end

// Implemented, if at all, by the category of an area in its own file (WKRHostedView+<Area>.m).
// Each is offered every message of the view before the built-in handling, with the body positioned
// after the common header, and returns YES if it dealt with it (including any reply).
@interface WKRHostedView (Areas)
- (BOOL)handleLegacyMessage:(WKRMessage *)message;
- (BOOL)handleModernMessage:(WKRMessage *)message;
- (BOOL)handleInputMessage:(WKRMessage *)message;
- (BOOL)handleScriptMessage:(WKRMessage *)message;
// The view to host for WKR_VIEW_KIND_MODERN (a WKWebView); without it a WebView is used.
- (NSView *)newModernContentViewWithFrame:(NSRect)frame;
@end
