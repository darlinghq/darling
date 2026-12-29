/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesHTML/NotesHTML.h>

NSString *const ICNFMCErrorKeySSLTrust = @"ICNFMCErrorKeySSLTrust";
NSString *const ICNFMCMimeCompleteTypeAttachment = @"ICNFMCMimeCompleteTypeAttachment";
NSString *const ICNFMCNetworkConfigurationDidChangeNotification = @"ICNFMCNetworkConfigurationDidChangeNotification";
NSString *const NFACAccountPropertyLegacyUID = @"NFACAccountPropertyLegacyUID";
NSString *const NFAccountsDefaultAccountDidChangeNotification = @"NFAccountsDefaultAccountDidChangeNotification";
NSString *const NFActivityPayloadKeyNoteBodyHash = @"NFActivityPayloadKeyNoteBodyHash";
NSString *const NFActivityPayloadKeyNoteIdentifier = @"NFActivityPayloadKeyNoteIdentifier";
NSString *const NFEntityNameAccount = @"Account";
NSString *const NFEntityNameFolder = @"Folder";
NSString *const NFEntityNameIMAPNote = @"IMAPNote";
NSString *const NFEntityNameNote = @"Note";
NSString *const NFEntityNameOfflineAction = @"OfflineAction";
NSString *const NFStringKeyInvalidFolderNameError = @"NFStringKeyInvalidFolderNameError";
NSString *const NFStringKeyNewNoteTitle = @"NFStringKeyNewNoteTitle";

BOOL NFInAppExchangeSyncEnabled(void)
{
	return NO;
}

BOOL NFNewIMAPSyncEnabled(void)
{
	return NO;
}

void *ICNFMCDebugLog(void)
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		NSLog(@"NotesHTML: ICNFMCDebugLog is not implemented");
	});
	return NULL;
}

@implementation ICHTMLSearchIndexerDataSource
@end

@implementation ICNFMCAccountProxy
@end

@implementation ICNFMCActivityMonitor
@end

@implementation ICNFMCKeychainManager
@end

@implementation ICNFMCManagedObjectContextManager
@end

@implementation ICNFMCNetworkController
+ (instancetype)sharedInstance
{
	static id instance;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		instance = [[self alloc] init];
	});
	return instance;
}

+ (NSInteger)networkStatus
{
	return 0;
}
@end

@implementation NFAccount
+ (NSArray *)allAccountsWithContext:(NSManagedObjectContext *)context
{
	(void)context;
	return [NSArray array];
}

+ (NSArray *)allEnabledAccountsWithContext:(NSManagedObjectContext *)context
{
	(void)context;
	return [NSArray array];
}
@end

@implementation NFIMAPAccountProxy
@end

@implementation NFAosImapAccountProxy
@end

@implementation NFAttachment
@end

@implementation NFCrossProcessChangeCoordinator
@end

@implementation NFEWSAccount
@end

@implementation NFEWSAccountProxy
@end

@implementation NFFolder
@end

@implementation NFEWSFolder
@end

@implementation NFNote
+ (BOOL)containsUnduplicatableNotes:(id)notes
{
	(void)notes;
	return NO;
}
@end

@implementation NFEWSNote
@end

@implementation NFIMAPAccount
@end

@implementation NFIMAPNote
@end

@implementation NFLocalAccount
@end

@implementation NFNoteBody
@end

@implementation NFOfflineActionManager
@end

@implementation NFOfflineCoordinator
@end

@implementation NFPersistenceManager
+ (NSPersistentStoreCoordinator *)persistentStoreCoordinator
{
	return nil;
}

+ (NSManagedObjectContext *)managedObjectContext
{
	return nil;
}
@end

@implementation NFTrashFolder
@end

@implementation NotesFramework
@end
