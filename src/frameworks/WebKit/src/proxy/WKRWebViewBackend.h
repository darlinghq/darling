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

// The page is a real WKWebView in the WebKit runner. Both AppKit and UIKit hosts use this client.

#if (!__LP64__ && !defined(__ppc__)) || defined(DARLING_WEBKIT_UIKIT)

#import "WKRRemoteView.h"
#import "../WKWebViewBackend.h"

@class WKRWebViewRemoteView;

@interface WKRWebViewBackend : NSObject <WKWebViewRemoteBackend, WKRRemoteViewOwner> {
@private
    id <WKWebViewRemoteBackendClient> _client;   // not retained: it owns us
    WKRHostView *_view;                               // the client, as a view
    WKWebViewConfiguration *_configuration;
    WKRWebViewRemoteView *_remote;
    NSMutableDictionary *_navigations;           // navigation ID -> WKNavigation
    WKNavigation *_pageNavigation;               // the one the page started itself
    NSMutableDictionary *_evaluations;           // request ID -> completion handler
    NSMutableSet *_questions;                    // question IDs not yet answered
    uint32_t _nextRequestID;
#ifdef DARLING_WEBKIT_UIKIT
    NSMutableDictionary *_snapshots;
    NSMutableDictionary *_schemeTasks;           // task ID -> WKRSchemeTaskClient
#endif
}

// Whether a runner is installed.
+ (BOOL)isAvailable;

#ifdef DARLING_WEBKIT_UIKIT
- (uint32_t)existingViewID;
#endif

@end

#endif
