/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AppleMediaServices/AppleMediaServices.h>

@implementation ACAccountStore (AppleMediaServices)

// GUESS: one store for each media type, holding what the process itself puts in it.
+ (ACAccountStore *)ams_sharedAccountStore
{
	return [self ams_sharedAccountStoreForMediaType:nil];
}

+ (ACAccountStore *)ams_sharedAccountStoreForMediaType:(NSString *)mediaType
{
	static NSMutableDictionary<id, ACAccountStore *> *stores;
	@synchronized ([ACAccountStore class]) {
		if (stores == nil)
			stores = [NSMutableDictionary new];
		id key = mediaType ?: [NSNull null];
		if (stores[key] == nil)
			stores[key] = [ACAccountStore new];
		return stores[key];
	}
}

@end
