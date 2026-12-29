/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef NOTESSHAREDENTITIES_H
#define NOTESSHAREDENTITIES_H

#import <CoreData/CoreData.h>

__attribute__((visibility("default")))
@interface ICCloudSyncingObject : NSManagedObject
+ (NSURL *)temporaryAssetDirectoryURL;
@end

__attribute__((visibility("default")))
@interface ICNoteContainer : ICCloudSyncingObject
@end

__attribute__((visibility("default")))
@interface ICAccount : ICNoteContainer
+ (NSArray *)allActiveAccountsInContext:(NSManagedObjectContext *)context;
+ (BOOL)isCloudKitAccountAvailable;
@end

__attribute__((visibility("default")))
@interface ICBaseAttachment : ICCloudSyncingObject
@end

__attribute__((visibility("default")))
@interface ICAttachment : ICBaseAttachment
@end

__attribute__((visibility("default")))
@interface ICAttachmentPreviewImage : NSManagedObject
@end

__attribute__((visibility("default")))
@interface ICDeviceMigrationState : NSManagedObject
+ (instancetype)deviceMigrationStateWithDeviceIdentifier:(NSString *)identifier context:(NSManagedObjectContext *)context;
+ (NSDictionary *)deviceMigrationStatesByAccountIDInContext:(NSManagedObjectContext *)context;
@end

__attribute__((visibility("default")))
@interface ICFolder : ICNoteContainer
@end

__attribute__((visibility("default")))
@interface ICHashtag : ICCloudSyncingObject
@end

__attribute__((visibility("default")))
@interface ICInlineAttachment : ICBaseAttachment
@end

__attribute__((visibility("default")))
@interface ICInvitation : ICCloudSyncingObject
@end

__attribute__((visibility("default")))
@interface ICLegacyTombstone : NSManagedObject
@end

__attribute__((visibility("default")))
@interface ICMedia : ICCloudSyncingObject
@end

__attribute__((visibility("default")))
@interface ICNote : ICCloudSyncingObject
@end

__attribute__((visibility("default")))
@interface ICNoteData : NSManagedObject
@end

@interface NSManagedObject (ICFaulting)
+ (BOOL)ic_containsFaultingManagedObjects:(id<NSFastEnumeration>)objects;
@end

#endif
