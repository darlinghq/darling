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

#import <Foundation/Foundation.h>
#include "WKRChannel.h"

// The download delegate of a hosted WebView: it reports its downloads to the client, whose delegate
// decides. The downloads go on when the view is closed.
@interface WKRRunnerDownloadDelegate : NSObject
- (instancetype)initWithChannel:(WKRChannel *)channel viewID:(uint32_t)viewID;
@end

// What the client can have changed, applied to WebKit's own request (WKRHostedView+Legacy.m).
NSURLRequest *WKRMergedRequest(NSURLRequest *original, NSURLRequest *changed);

// Handles a message of the client about a download. NO: it is not one.
BOOL WKRRunnerHandleDownloadMessage(WKRChannel *channel, WKRMessage *message);
