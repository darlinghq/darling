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

// One web view the runner hosts for a client's proxy view: a real WebView in a window that is never
// shown, drawn into a frame buffer the client maps.
@interface WKRHostedView : NSObject

- (instancetype)initWithChannel:(WKRChannel *)channel viewID:(uint32_t)viewID kind:(uint32_t)kind
                          width:(double)width height:(double)height scale:(double)scale
                      frameName:(NSString *)frameName groupName:(NSString *)groupName;

// Handles a message addressed to this view.
- (void)handleMessage:(WKRMessage *)message;

// Releases the web view and the buffer; no more messages are sent for the view.
- (void)close;

// For subclasses that show another kind of view (WKRModernHostedView).
- (NSView *)makeContentViewWithFrame:(NSRect)frame frameName:(NSString *)frameName groupName:(NSString *)groupName;
- (void)closeContentView;
// Whether the timer should capture a new frame now.
- (BOOL)contentNeedsFrame;
// Calls completion once, on the main thread, with the picture of the view or NULL.
- (void)captureContentImage:(void (^)(CGImageRef image))completion;
- (void)setNeedsFrame;
- (WKRChannel *)channel;
- (uint32_t)viewID;

@end

// The registry of the runner's views (WKRRunnerMain.m), for a view created for a page's new window.
void WKRRunnerAddView(uint32_t viewID, WKRHostedView *view);
