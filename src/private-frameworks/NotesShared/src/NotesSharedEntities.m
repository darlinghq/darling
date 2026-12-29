/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesShared/NotesSharedEntities.h>

// Core Data adds accessors from the model. A property declared readonly here would get no setter.
@implementation ICCloudSyncingObject
+ (NSURL *)temporaryAssetDirectoryURL
{
	return nil;
}
@end

@implementation ICNoteContainer
@end

@implementation ICAccount
+ (NSArray *)allActiveAccountsInContext:(NSManagedObjectContext *)context
{
	(void)context;
	return [NSArray array];
}

+ (BOOL)isCloudKitAccountAvailable
{
	return NO;
}
@end

@implementation ICBaseAttachment
@end

@implementation ICAttachment
@end

@implementation ICAttachmentPreviewImage
@end

@implementation ICDeviceMigrationState
+ (instancetype)deviceMigrationStateWithDeviceIdentifier:(NSString *)identifier context:(NSManagedObjectContext *)context
{
	(void)identifier;
	(void)context;
	return nil;
}

+ (NSDictionary *)deviceMigrationStatesByAccountIDInContext:(NSManagedObjectContext *)context
{
	(void)context;
	return [NSDictionary dictionary];
}
@end

@implementation ICFolder
@end

@implementation ICHashtag
@end

@implementation ICInlineAttachment
@end

@implementation ICInvitation
@end

@implementation ICLegacyTombstone
@end

@implementation ICMedia
@end

@implementation ICNote
@end

@implementation ICNoteData
@end

@implementation NSManagedObject (ICFaulting)
+ (BOOL)ic_containsFaultingManagedObjects:(id<NSFastEnumeration>)objects
{
	for (NSManagedObject *object in objects) {
		if ([object isFault])
			return YES;
	}
	return NO;
}
@end
