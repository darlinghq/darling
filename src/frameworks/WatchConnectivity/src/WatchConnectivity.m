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

#import <WatchConnectivity/WatchConnectivity.h>

// A Mac has no paired watch: isSupported answers NO, which the documentation tells apps to check before using the
// default session, and the session stays not activated, unpaired and unreachable.

@interface WCSession ()
- (instancetype)initPrivate;
@end

@implementation WCSession

+ (BOOL)isSupported
{
	return NO;
}

+ (WCSession *)defaultSession
{
	static WCSession *shared;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		shared = [[WCSession alloc] initPrivate];
	});
	return shared;
}

- (instancetype)initPrivate
{
	return [super init];
}

- (WCSessionActivationState)activationState { return WCSessionActivationStateNotActivated; }
- (BOOL)isPaired { return NO; }
- (BOOL)isWatchAppInstalled { return NO; }
- (BOOL)isReachable { return NO; }

- (void)activateSession
{
}

@end
