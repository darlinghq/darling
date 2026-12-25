/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <CryptoTokenKit/TKSmartCard.h>
#import "TKReply.h"

// Darling has no smart card service, so there is never a reader or a card.

@implementation TKSmartCardSlot

- (TKSmartCardSlotState)state
{
	return TKSmartCardSlotStateMissing;
}

- (TKSmartCardATR *)ATR
{
	return nil;
}

// GUESS: a slot made with -init has an empty name and takes no data.
- (NSString *)name
{
	return @"";
}

- (NSInteger)maxInputLength
{
	return 0;
}

- (NSInteger)maxOutputLength
{
	return 0;
}

- (TKSmartCard *)makeSmartCard
{
	return nil;
}

@end

@implementation TKSmartCardSlotManager

// Differs from the documentation, which gives nil to a process without the com.apple.security.smartcard
// entitlement: every process gets a manager that lists no slots.
+ (TKSmartCardSlotManager *)defaultManager
{
	static TKSmartCardSlotManager *manager;
	static dispatch_once_t once;

	dispatch_once(&once, ^{
		NSLog(@"CryptoTokenKit: Darling has no smart card service, so there are no reader slots");
		manager = [[TKSmartCardSlotManager alloc] init];
	});
	return manager;
}

- (NSArray *)slotNames
{
	return [NSArray array];
}

- (void)getSlotWithName:(NSString *)name reply:(void (^)(TKSmartCardSlot *slot))reply
{
	TKCallReply(reply, ^{
		reply(nil);
	});
}

- (TKSmartCardSlot *)slotNamed:(NSString *)name
{
	return nil;
}

@end
