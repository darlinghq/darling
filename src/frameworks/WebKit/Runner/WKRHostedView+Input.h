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

#import "WKRHostedView.h"
#import <WebKit/WebKit.h>

@interface WKRHostedView (Input)
// Handles the input messages (0x575204xx); takes the window key state from WKR_MSG_VIEW_STATE but
// returns NO for it, so the base class sees the visibility. NO for any other message.
- (BOOL)handleInputMessage:(WKRMessage *)message;
@end

// Implemented with the instance variables, in WKRHostedView.m.
@interface WKRHostedView (InputAccess)
- (NSView *)inputContentView;    // the WebView or WKWebView
- (WKRChannel *)inputChannel;
- (uint32_t)inputViewID;
@end
