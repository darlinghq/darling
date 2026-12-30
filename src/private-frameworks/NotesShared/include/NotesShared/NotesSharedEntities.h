/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef NOTESSHAREDENTITIES_H
#define NOTESSHAREDENTITIES_H

#import <CoreData/CoreData.h>

__attribute__((visibility("default")))
@interface ICCloudSyncingObject : NSManagedObject
+ (NSURL *)temporaryAssetDirectoryURL;
+ (BOOL)hasAnySharedObjectInContext:(NSManagedObjectContext *)context;
+ (NSPredicate *)predicateForVisibleObjects;
+ (NSPredicate *)predicateForPasswordProtectedObjects;
+ (NSPredicate *)predicateForUnmarkedForDeletionObjects;
+ (void)enumerateAllCloudObjectsInContext:(NSManagedObjectContext *)context
                                predicate:(NSPredicate *)predicate
                          sortDescriptors:(NSArray *)sortDescriptors
          relationshipKeyPathsForPrefetching:(NSArray *)keyPaths
                                batchSize:(NSUInteger)batchSize
                           saveAfterBatch:(BOOL)saveAfterBatch
                               usingBlock:(id)block;
@end

__attribute__((visibility("default")))
@interface ICNoteContainer : ICCloudSyncingObject
@end

__attribute__((visibility("default")))
@interface ICAccount : ICNoteContainer
+ (NSArray *)allActiveAccountsInContext:(NSManagedObjectContext *)context;
+ (NSArray *)allActiveAccountsInContextSortedByAccountType:(NSManagedObjectContext *)context;
+ (NSArray *)allActiveCloudKitAccountsInContext:(NSManagedObjectContext *)context;
+ (ICAccount *)cloudKitAccountInContext:(NSManagedObjectContext *)context;
+ (ICAccount *)defaultAccountInContext:(NSManagedObjectContext *)context;
+ (ICAccount *)localAccountInContext:(NSManagedObjectContext *)context;
+ (BOOL)isCloudKitAccountAvailable;
@end

__attribute__((visibility("default")))
@interface ICBaseAttachment : ICCloudSyncingObject
+ (NSArray *)attachmentsMatchingPredicate:(NSPredicate *)predicate context:(NSManagedObjectContext *)context;
@end

__attribute__((visibility("default")))
@interface ICAttachment : ICBaseAttachment
+ (NSPredicate *)predicateForAllPaperKitBackedAttachments;
+ (NSPredicate *)predicateForAttachmentBrowserWithContext:(NSManagedObjectContext *)context;
+ (void)enumerateAttachmentsInContext:(NSManagedObjectContext *)context
                            batchSize:(NSUInteger)batchSize
                          visibleOnly:(BOOL)visibleOnly
                       saveAfterBatch:(BOOL)saveAfterBatch
                           usingBlock:(id)block;
@end

__attribute__((visibility("default")))
@interface ICAttachmentPreviewImage : NSManagedObject
+ (void)enumerateAttachmentPreviewImagesInContext:(NSManagedObjectContext *)context
                                        batchSize:(NSUInteger)batchSize
                                   saveAfterBatch:(BOOL)saveAfterBatch
                                       usingBlock:(id)block;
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
+ (void)regenerateStandardizedContentForAllHashtagsInContext:(NSManagedObjectContext *)context hasChanges:(void *)hasChanges;
@end

__attribute__((visibility("default")))
@interface ICInlineAttachment : ICBaseAttachment
+ (void)enumerateInlineAttachmentsInContext:(NSManagedObjectContext *)context
                                    typeUTI:(NSString *)typeUTI
                     tokenContentIdentifier:(NSString *)tokenContentIdentifier
                                  batchSize:(NSUInteger)batchSize
                                visibleOnly:(BOOL)visibleOnly
                             saveAfterBatch:(BOOL)saveAfterBatch
                                 usingBlock:(id)block;
@end

__attribute__((visibility("default")))
@interface ICInvitation : ICCloudSyncingObject
@end

__attribute__((visibility("default")))
@interface ICLegacyTombstone : NSManagedObject
@end

__attribute__((visibility("default")))
@interface ICMedia : ICCloudSyncingObject
+ (void)enumerateMediaInContext:(NSManagedObjectContext *)context
                      batchSize:(NSUInteger)batchSize
                 saveAfterBatch:(BOOL)saveAfterBatch
                     usingBlock:(id)block;
@end

__attribute__((visibility("default")))
@interface ICNote : ICCloudSyncingObject
+ (BOOL)containsUnduplicatableNotes:(id)notes;
+ (ICNote *)noteWithUUID:(NSString *)uuid context:(NSManagedObjectContext *)context;
+ (ICNote *)newEmptyNoteWithUUID:(NSString *)uuid folder:(id)folder;
+ (NSArray *)notesMatchingPredicate:(NSPredicate *)predicate context:(NSManagedObjectContext *)context;
+ (void)enumerateNotesInContext:(NSManagedObjectContext *)context
                      batchSize:(NSUInteger)batchSize
                    visibleOnly:(BOOL)visibleOnly
                 saveAfterBatch:(BOOL)saveAfterBatch
                     usingBlock:(id)block;
@end

__attribute__((visibility("default")))
@interface ICNoteData : NSManagedObject
@end

@interface NSManagedObject (ICFaulting)
+ (BOOL)ic_containsFaultingManagedObjects:(id<NSFastEnumeration>)objects;
@end

@interface NSManagedObject (ICFetching)
+ (NSArray *)ic_objectsMatchingPredicate:(NSPredicate *)predicate context:(NSManagedObjectContext *)context;
+ (NSArray *)ic_objectIDsMatchingPredicate:(NSPredicate *)predicate context:(NSManagedObjectContext *)context;
+ (NSArray *)ic_objectIDsMatchingPredicate:(NSPredicate *)predicate sortDescriptors:(NSArray *)sortDescriptors context:(NSManagedObjectContext *)context;
+ (void)ic_enumerateObjectsMatchingPredicate:(NSPredicate *)predicate
                             sortDescriptors:(NSArray *)sortDescriptors
             relationshipKeyPathsForPrefetching:(NSArray *)keyPaths
                                     context:(NSManagedObjectContext *)context
                                   batchSize:(NSUInteger)batchSize
                              saveAfterBatch:(BOOL)saveAfterBatch
                                  usingBlock:(id)block;
@end

@interface NSManagedObjectContext (ICSave)
- (BOOL)ic_save;
@end

#endif
