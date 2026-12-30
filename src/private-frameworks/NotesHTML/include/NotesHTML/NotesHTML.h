/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef NOTESHTML_H
#define NOTESHTML_H

#import <CoreData/CoreData.h>
#import <Foundation/Foundation.h>

__attribute__((visibility("default"))) extern NSString *const ICNFMCErrorKeySSLTrust;
__attribute__((visibility("default"))) extern NSString *const ICNFMCMimeCompleteTypeAttachment;
__attribute__((visibility("default"))) extern NSString *const ICNFMCNetworkConfigurationDidChangeNotification;
__attribute__((visibility("default"))) extern NSString *const NFACAccountPropertyLegacyUID;
__attribute__((visibility("default"))) extern NSString *const NFAccountsDefaultAccountDidChangeNotification;
__attribute__((visibility("default"))) extern NSString *const NFActivityPayloadKeyNoteBodyHash;
__attribute__((visibility("default"))) extern NSString *const NFActivityPayloadKeyNoteIdentifier;
__attribute__((visibility("default"))) extern NSString *const NFEntityNameAccount;
__attribute__((visibility("default"))) extern NSString *const NFEntityNameFolder;
__attribute__((visibility("default"))) extern NSString *const NFEntityNameIMAPNote;
__attribute__((visibility("default"))) extern NSString *const NFEntityNameNote;
__attribute__((visibility("default"))) extern NSString *const NFEntityNameOfflineAction;
__attribute__((visibility("default"))) extern NSString *const NFStringKeyInvalidFolderNameError;
__attribute__((visibility("default"))) extern NSString *const NFStringKeyNewNoteTitle;

__attribute__((visibility("default"))) BOOL NFInAppExchangeSyncEnabled(void);
__attribute__((visibility("default"))) BOOL NFNewIMAPSyncEnabled(void);
__attribute__((visibility("default"))) void *ICNFMCDebugLog(void);

__attribute__((visibility("default")))
@interface ICHTMLSearchIndexerDataSource : NSObject
@end

__attribute__((visibility("default")))
@interface ICNFMCAccountProxy : NSObject
@end

__attribute__((visibility("default")))
@interface ICNFMCActivityMonitor : NSObject
@end

__attribute__((visibility("default")))
@interface ICNFMCKeychainManager : NSObject
@end

__attribute__((visibility("default")))
@interface ICNFMCManagedObjectContextManager : NSObject
@end

__attribute__((visibility("default")))
@interface ICNFMCNetworkController : NSObject
+ (instancetype)sharedInstance;
+ (NSInteger)networkStatus;
@end

__attribute__((visibility("default")))
@interface NFAccount : NSManagedObject
+ (NSArray *)allAccountsWithContext:(NSManagedObjectContext *)context;
+ (NSArray *)allEnabledAccountsWithContext:(NSManagedObjectContext *)context;
@end

__attribute__((visibility("default")))
@interface NFIMAPAccountProxy : ICNFMCAccountProxy
@end

__attribute__((visibility("default")))
@interface NFAosImapAccountProxy : NFIMAPAccountProxy
@end

__attribute__((visibility("default")))
@interface NFAttachment : NSManagedObject
@end

__attribute__((visibility("default")))
@interface NFCrossProcessChangeCoordinator : NSObject
@end

__attribute__((visibility("default")))
@interface NFEWSAccount : NFAccount
@end

__attribute__((visibility("default")))
@interface NFEWSAccountProxy : ICNFMCAccountProxy
@end

__attribute__((visibility("default")))
@interface NFFolder : NSManagedObject
@end

__attribute__((visibility("default")))
@interface NFEWSFolder : NFFolder
@end

__attribute__((visibility("default")))
@interface NFNote : NSManagedObject
+ (BOOL)containsUnduplicatableNotes:(id)notes;
@end

__attribute__((visibility("default")))
@interface NFEWSNote : NFNote
@end

__attribute__((visibility("default")))
@interface NFIMAPAccount : NFAccount
@end

__attribute__((visibility("default")))
@interface NFIMAPNote : NFNote
@end

__attribute__((visibility("default")))
@interface NFLocalAccount : NFAccount
@end

__attribute__((visibility("default")))
@interface NFNoteBody : NSManagedObject
@end

__attribute__((visibility("default")))
@interface NFOfflineActionManager : NSObject
@end

__attribute__((visibility("default")))
@interface NFOfflineCoordinator : NSObject
@end

__attribute__((visibility("default")))
@interface NFPersistenceManager : NSObject
// nil: there is no HTML store.
+ (NSPersistentStoreCoordinator *)persistentStoreCoordinator;
+ (NSManagedObjectContext *)managedObjectContext;
@end

__attribute__((visibility("default")))
@interface NFTrashFolder : NFFolder
@end

__attribute__((visibility("default")))
@interface NotesFramework : NSObject
@end

#endif
