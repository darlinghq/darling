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

// The WebView of Mac Catalyst. It is no NSView and no UIView: the open-source WebKit declares it on
// WAKView, which is not implemented here (GUESS: nothing needs the WAKView methods).

#import <Foundation/Foundation.h>

@class WebBackForwardList;
@class WebFrame;
@class WebHistoryItem;
@class WebPreferences;
@class WebScriptObject;

@interface WebView : NSObject {
@private
    WebPreferences *_preferences;
    NSString *_preferencesIdentifier;
    NSString *_frameName;
    NSString *_groupName;
    NSString *_customUserAgent;
    NSString *_applicationNameForUserAgent;
    NSString *_customTextEncodingName;
    WebFrame *_mainFrame;
    WebBackForwardList *_backForwardList;
    BOOL _maintainsNoBackForwardList;
    id _frameLoadDelegate;       // the delegates are not retained
    id _policyDelegate;
    id _UIDelegate;
    id _resourceLoadDelegate;
    id _downloadDelegate;
}
- (instancetype)initWithFrame:(NSRect)frame;
- (instancetype)initWithFrame:(NSRect)frame frameName:(NSString *)frameName groupName:(NSString *)groupName;
- (WebFrame *)mainFrame;
- (WebBackForwardList *)backForwardList;
- (BOOL)goBack;
- (BOOL)goForward;
- (BOOL)goToBackForwardItem:(WebHistoryItem *)item;
@end
