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

// The process's connection to its WebKit runner, shared by all proxy views. Started when the first
// view needs it, started again after the runner died. Main thread only.
//
// This file and the rest of src/proxy are compiled for the i386 slice by clang and for the ppc
// slice by GCC: manual reference counting, no blocks, no properties, no Objective-C literals.

#import <Foundation/Foundation.h>
#include "WKRChannel.h"

@class WKRRemoteView;

// The connection, started if needed; NULL when no runner is available (no 64-bit WebKit, or it
// could not be started).
WKRChannel *WKRClientChannel(void);
// The connection if there is one, never starting a runner.
WKRChannel *WKRClientCurrentChannel(void);
// Whether this installation has a runner at all, without starting it.
BOOL WKRClientRunnerInstalled(void);

// Sends the runner, if there is one, what changed in the cookies since it was last told. Changes are sent as they
// happen; this is for the accept policy, whose changes are not notified of.
void WKRClientSyncCookies(void);

// Views receive the messages addressed to their view ID. The client does not retain them.
uint32_t WKRClientRegisterView(WKRRemoteView *view);
void WKRClientUnregisterView(uint32_t viewID);
// nil if there is none.
WKRRemoteView *WKRClientViewForID(uint32_t viewID);
