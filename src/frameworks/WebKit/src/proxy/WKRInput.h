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

// Input of a proxy WebView: forwards events, focus and text input to the view in the runner, and
// applies what the runner reports (cursor, tool tip, context menu, focus). The NSResponder,
// NSTextInputClient and drag destination methods are a category of WebView in WKRInput.m; without
// a view in a runner they behave as NSView does. See WKRClient.h for the language rules.

#import <AppKit/AppKit.h>
#include "WKRChannel.h"

@class WKRRemoteView;

// Hooks. YES: the message was one of the input messages.
BOOL WKRInputHandleMessage(WKRRemoteView *view, WKRMessage *message);
// The host view moved to a window (or out of one).
void WKRInputViewDidMoveToWindow(NSView *hostView);
