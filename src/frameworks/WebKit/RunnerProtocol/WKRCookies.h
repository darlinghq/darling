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

// The cookies of the client and its runner are one set, as on macOS, where WebKit runs in the process: a change to
// the shared NSHTTPCookieStorage of either goes to the other. Both sides compile this file. Main thread, except where
// noted.

#import <Foundation/Foundation.h>

// Calls changed (on any thread) after every change to the cookies of this process.
void WKRCookiesObserve(void (*changed)(void));

// What changed since the other side last knew, as the body of a message, or nil if nothing did. With everything set,
// all cookies, for a runner that was just started.
NSData *WKRCookiesTakeChanges(BOOL everything);

// Applies what the other side sent.
void WKRCookiesApplyChanges(NSData *changes);
