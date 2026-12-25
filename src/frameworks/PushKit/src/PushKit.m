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

#import <PushKit/PushKit.h>

// There is no push service connection, so a registry never gets credentials: the delegate is never told about a
// token and pushTokenForType: answers nil, as it does before a token has been received.

PKPushType const PKPushTypeVoIP = @"PKPushTypeVoIP";
PKPushType const PKPushTypeComplication = @"PKPushTypeComplication";
PKPushType const PKPushTypeFileProvider = @"PKPushTypeFileProvider";

@implementation PKPushCredentials
@end

@implementation PKPushPayload
@end

@implementation PKPushRegistry {
	dispatch_queue_t _queue;
}

- (instancetype)initWithQueue:(dispatch_queue_t)queue
{
	if (!(self = [super init]))
		return nil;
	_queue = queue ?: dispatch_get_main_queue();
	return self;
}

- (NSData *)pushTokenForType:(PKPushType)type
{
	return nil;
}

@end
