/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesShared/NotesSharedEntities.h>

// Core Data adds accessors from the model. A property declared readonly here would get no setter.
@implementation ICCloudSyncingObject
+ (NSURL *)temporaryAssetDirectoryURL
{
	return nil;
}

+ (BOOL)hasAnySharedObjectInContext:(NSManagedObjectContext *)context
{
	(void)context;
	return NO;
}

+ (NSPredicate *)predicateForVisibleObjects
{
	return [NSPredicate predicateWithValue:YES];
}

+ (NSPredicate *)predicateForPasswordProtectedObjects
{
	return [NSPredicate predicateWithValue:NO];
}

+ (NSPredicate *)predicateForUnmarkedForDeletionObjects
{
	return [NSPredicate predicateWithValue:YES];
}

+ (void)enumerateAllCloudObjectsInContext:(NSManagedObjectContext *)context
                                predicate:(NSPredicate *)predicate
                          sortDescriptors:(NSArray *)sortDescriptors
          relationshipKeyPathsForPrefetching:(NSArray *)keyPaths
                                batchSize:(NSUInteger)batchSize
                           saveAfterBatch:(BOOL)saveAfterBatch
                               usingBlock:(id)block
{
	(void)context;
	(void)predicate;
	(void)sortDescriptors;
	(void)keyPaths;
	(void)batchSize;
	(void)saveAfterBatch;
	(void)block;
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

+ (NSArray *)allActiveAccountsInContextSortedByAccountType:(NSManagedObjectContext *)context
{
	(void)context;
	return [NSArray array];
}

+ (NSArray *)allActiveCloudKitAccountsInContext:(NSManagedObjectContext *)context
{
	(void)context;
	return [NSArray array];
}

+ (ICAccount *)cloudKitAccountInContext:(NSManagedObjectContext *)context
{
	(void)context;
	return nil;
}

+ (ICAccount *)defaultAccountInContext:(NSManagedObjectContext *)context
{
	(void)context;
	return nil;
}

+ (ICAccount *)localAccountInContext:(NSManagedObjectContext *)context
{
	(void)context;
	return nil;
}

+ (BOOL)isCloudKitAccountAvailable
{
	return NO;
}
@end

@implementation ICBaseAttachment
+ (NSArray *)attachmentsMatchingPredicate:(NSPredicate *)predicate context:(NSManagedObjectContext *)context
{
	(void)predicate;
	(void)context;
	return [NSArray array];
}
@end

@implementation ICAttachment
+ (NSPredicate *)predicateForAllPaperKitBackedAttachments
{
	return [NSPredicate predicateWithValue:NO];
}

+ (NSPredicate *)predicateForAttachmentBrowserWithContext:(NSManagedObjectContext *)context
{
	(void)context;
	return [NSPredicate predicateWithValue:NO];
}

+ (void)enumerateAttachmentsInContext:(NSManagedObjectContext *)context
                            batchSize:(NSUInteger)batchSize
                          visibleOnly:(BOOL)visibleOnly
                       saveAfterBatch:(BOOL)saveAfterBatch
                           usingBlock:(id)block
{
	(void)context;
	(void)batchSize;
	(void)visibleOnly;
	(void)saveAfterBatch;
	(void)block;
}
@end

@implementation ICAttachmentPreviewImage
+ (void)enumerateAttachmentPreviewImagesInContext:(NSManagedObjectContext *)context
                                        batchSize:(NSUInteger)batchSize
                                   saveAfterBatch:(BOOL)saveAfterBatch
                                       usingBlock:(id)block
{
	(void)context;
	(void)batchSize;
	(void)saveAfterBatch;
	(void)block;
}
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
+ (void)regenerateStandardizedContentForAllHashtagsInContext:(NSManagedObjectContext *)context hasChanges:(void *)hasChanges
{
	(void)context;
	(void)hasChanges;
}
@end

@implementation ICInlineAttachment
+ (void)enumerateInlineAttachmentsInContext:(NSManagedObjectContext *)context
                                    typeUTI:(NSString *)typeUTI
                     tokenContentIdentifier:(NSString *)tokenContentIdentifier
                                  batchSize:(NSUInteger)batchSize
                                visibleOnly:(BOOL)visibleOnly
                             saveAfterBatch:(BOOL)saveAfterBatch
                                 usingBlock:(id)block
{
	(void)context;
	(void)typeUTI;
	(void)tokenContentIdentifier;
	(void)batchSize;
	(void)visibleOnly;
	(void)saveAfterBatch;
	(void)block;
}
@end

@implementation ICInvitation
@end

@implementation ICLegacyTombstone
@end

@implementation ICMedia
+ (void)enumerateMediaInContext:(NSManagedObjectContext *)context
                      batchSize:(NSUInteger)batchSize
                 saveAfterBatch:(BOOL)saveAfterBatch
                     usingBlock:(id)block
{
	(void)context;
	(void)batchSize;
	(void)saveAfterBatch;
	(void)block;
}
@end

@implementation ICNote
+ (BOOL)containsUnduplicatableNotes:(id)notes
{
	(void)notes;
	return NO;
}

+ (ICNote *)noteWithUUID:(NSString *)uuid context:(NSManagedObjectContext *)context
{
	(void)uuid;
	(void)context;
	return nil;
}

+ (ICNote *)newEmptyNoteWithUUID:(NSString *)uuid folder:(id)folder
{
	(void)uuid;
	(void)folder;
	return nil;
}

+ (NSArray *)notesMatchingPredicate:(NSPredicate *)predicate context:(NSManagedObjectContext *)context
{
	(void)predicate;
	(void)context;
	return [NSArray array];
}

+ (void)enumerateNotesInContext:(NSManagedObjectContext *)context
                      batchSize:(NSUInteger)batchSize
                    visibleOnly:(BOOL)visibleOnly
                 saveAfterBatch:(BOOL)saveAfterBatch
                     usingBlock:(id)block
{
	(void)context;
	(void)batchSize;
	(void)visibleOnly;
	(void)saveAfterBatch;
	(void)block;
}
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

@implementation NSManagedObject (ICFetching)
+ (NSArray *)ic_objectsMatchingPredicate:(NSPredicate *)predicate context:(NSManagedObjectContext *)context
{
	(void)predicate;
	(void)context;
	return [NSArray array];
}

+ (NSArray *)ic_objectIDsMatchingPredicate:(NSPredicate *)predicate context:(NSManagedObjectContext *)context
{
	(void)predicate;
	(void)context;
	return [NSArray array];
}

+ (NSArray *)ic_objectIDsMatchingPredicate:(NSPredicate *)predicate sortDescriptors:(NSArray *)sortDescriptors context:(NSManagedObjectContext *)context
{
	(void)predicate;
	(void)sortDescriptors;
	(void)context;
	return [NSArray array];
}

+ (void)ic_enumerateObjectsMatchingPredicate:(NSPredicate *)predicate
                             sortDescriptors:(NSArray *)sortDescriptors
             relationshipKeyPathsForPrefetching:(NSArray *)keyPaths
                                     context:(NSManagedObjectContext *)context
                                   batchSize:(NSUInteger)batchSize
                              saveAfterBatch:(BOOL)saveAfterBatch
                                  usingBlock:(id)block
{
	(void)predicate;
	(void)sortDescriptors;
	(void)keyPaths;
	(void)context;
	(void)batchSize;
	(void)saveAfterBatch;
	(void)block;
}
@end

@implementation NSManagedObjectContext (ICSave)
- (BOOL)ic_save
{
	if (![self hasChanges])
		return YES;
	NSError *error = nil;
	return [self save:&error];
}
@end
