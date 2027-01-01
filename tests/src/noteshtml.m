// CFLAGS: -Isrc/private-frameworks/NotesHTML/include -fno-objc-arc -Wall -Wextra -framework Foundation -F/System/Library/PrivateFrameworks -framework NotesHTML -framework CoreData -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <NotesHTML/NotesHTML.h>
#import <objc/message.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static void checkFolderName(void)
{
	NSAttributeDescription *name = [[[NSAttributeDescription alloc] init] autorelease];
	[name setName:@"name"];
	[name setAttributeType:NSStringAttributeType];
	NSEntityDescription *entity = [[[NSEntityDescription alloc] init] autorelease];
	[entity setName:NFEntityNameFolder];
	[entity setManagedObjectClassName:@"NFFolder"];
	[entity setProperties:[NSArray arrayWithObject:name]];
	NSManagedObjectModel *model = [[[NSManagedObjectModel alloc] init] autorelease];
	[model setEntities:[NSArray arrayWithObject:entity]];
	NSPersistentStoreCoordinator *coordinator = [[[NSPersistentStoreCoordinator alloc] initWithManagedObjectModel:model] autorelease];
	expect([coordinator addPersistentStoreWithType:NSInMemoryStoreType configuration:nil URL:nil options:nil error:NULL] != nil, "in-memory store");
	NSManagedObjectContext *context = [[[NSManagedObjectContext alloc] init] autorelease];
	[context setPersistentStoreCoordinator:coordinator];

	id folder = [NSEntityDescription insertNewObjectForEntityForName:NFEntityNameFolder inManagedObjectContext:context];
	expect([folder isKindOfClass:[NFFolder class]], "folder class");
	SEL setter = NSSelectorFromString(@"setName:");
	expect([folder respondsToSelector:setter], "setName: exists");
	if ([folder respondsToSelector:setter]) {
		((void (*)(id, SEL, id))objc_msgSend)(folder, setter, @"Shopping");
		expect([[folder valueForKey:@"name"] isEqual:@"Shopping"], "name stored");
	}
}

static void checkMethods(void)
{
	expect([NFPersistenceManager persistentStoreCoordinator] == nil, "no HTML store coordinator");
	expect([NFPersistenceManager managedObjectContext] == nil, "no HTML store context");
	expect([ICNFMCNetworkController sharedInstance] != nil && [ICNFMCNetworkController sharedInstance] == [ICNFMCNetworkController sharedInstance], "network controller");
	expect([ICNFMCNetworkController networkStatus] == 0, "network status");
	expect([[NFAccount allAccountsWithContext:nil] isEqual:[NSArray array]], "no legacy HTML accounts");
	expect([[NFAccount allEnabledAccountsWithContext:nil] isEqual:[NSArray array]], "no enabled legacy HTML accounts");
	expect(![NFNote containsUnduplicatableNotes:nil] && ![NFNote containsUnduplicatableNotes:[NSArray array]], "no unduplicatable legacy notes");
}

int main(void)
{
	@autoreleasepool {
		expect([ICNFMCErrorKeySSLTrust isEqualToString:@"ICNFMCErrorKeySSLTrust"], "ICNFMCErrorKeySSLTrust");
		expect([ICNFMCMimeCompleteTypeAttachment isEqualToString:@"ICNFMCMimeCompleteTypeAttachment"], "ICNFMCMimeCompleteTypeAttachment");
		expect([ICNFMCNetworkConfigurationDidChangeNotification isEqualToString:@"ICNFMCNetworkConfigurationDidChangeNotification"], "ICNFMCNetworkConfigurationDidChangeNotification");
		expect([NFACAccountPropertyLegacyUID isEqualToString:@"NFACAccountPropertyLegacyUID"], "NFACAccountPropertyLegacyUID");
		expect([NFAccountsDefaultAccountDidChangeNotification isEqualToString:@"NFAccountsDefaultAccountDidChangeNotification"], "NFAccountsDefaultAccountDidChangeNotification");
		expect([NFActivityPayloadKeyNoteBodyHash isEqualToString:@"NFActivityPayloadKeyNoteBodyHash"], "NFActivityPayloadKeyNoteBodyHash");
		expect([NFActivityPayloadKeyNoteIdentifier isEqualToString:@"NFActivityPayloadKeyNoteIdentifier"], "NFActivityPayloadKeyNoteIdentifier");
		expect([NFEntityNameAccount isEqualToString:@"Account"], "NFEntityNameAccount");
		expect([NFEntityNameFolder isEqualToString:@"Folder"], "NFEntityNameFolder");
		expect([NFEntityNameIMAPNote isEqualToString:@"IMAPNote"], "NFEntityNameIMAPNote");
		expect([NFEntityNameNote isEqualToString:@"Note"], "NFEntityNameNote");
		expect([NFEntityNameOfflineAction isEqualToString:@"OfflineAction"], "NFEntityNameOfflineAction");
		expect([NFStringKeyInvalidFolderNameError isEqualToString:@"NFStringKeyInvalidFolderNameError"], "NFStringKeyInvalidFolderNameError");
		expect([NFStringKeyNewNoteTitle isEqualToString:@"NFStringKeyNewNoteTitle"], "NFStringKeyNewNoteTitle");
		expect(NFInAppExchangeSyncEnabled() == NO, "NFInAppExchangeSyncEnabled");
		expect(NFNewIMAPSyncEnabled() == NO, "NFNewIMAPSyncEnabled");
		expect(ICNFMCDebugLog() == NULL, "ICNFMCDebugLog");
		expect([ICHTMLSearchIndexerDataSource superclass] == [NSObject class], "ICHTMLSearchIndexerDataSource superclass");
		expect([ICNFMCAccountProxy superclass] == [NSObject class], "ICNFMCAccountProxy superclass");
		expect([ICNFMCActivityMonitor superclass] == [NSObject class], "ICNFMCActivityMonitor superclass");
		expect([ICNFMCKeychainManager superclass] == [NSObject class], "ICNFMCKeychainManager superclass");
		expect([ICNFMCManagedObjectContextManager superclass] == [NSObject class], "ICNFMCManagedObjectContextManager superclass");
		expect([ICNFMCNetworkController superclass] == [NSObject class], "ICNFMCNetworkController superclass");
		expect([NFAccount superclass] == [NSManagedObject class], "NFAccount superclass");
		expect([NFIMAPAccountProxy superclass] == [ICNFMCAccountProxy class], "NFIMAPAccountProxy superclass");
		expect([NFAosImapAccountProxy superclass] == [NFIMAPAccountProxy class], "NFAosImapAccountProxy superclass");
		expect([NFAttachment superclass] == [NSManagedObject class], "NFAttachment superclass");
		expect([NFCrossProcessChangeCoordinator superclass] == [NSObject class], "NFCrossProcessChangeCoordinator superclass");
		expect([NFEWSAccount superclass] == [NFAccount class], "NFEWSAccount superclass");
		expect([NFEWSAccountProxy superclass] == [ICNFMCAccountProxy class], "NFEWSAccountProxy superclass");
		expect([NFFolder superclass] == [NSManagedObject class], "NFFolder superclass");
		expect([NFEWSFolder superclass] == [NFFolder class], "NFEWSFolder superclass");
		expect([NFNote superclass] == [NSManagedObject class], "NFNote superclass");
		expect([NFEWSNote superclass] == [NFNote class], "NFEWSNote superclass");
		expect([NFIMAPAccount superclass] == [NFAccount class], "NFIMAPAccount superclass");
		expect([NFIMAPNote superclass] == [NFNote class], "NFIMAPNote superclass");
		expect([NFLocalAccount superclass] == [NFAccount class], "NFLocalAccount superclass");
		expect([NFNoteBody superclass] == [NSManagedObject class], "NFNoteBody superclass");
		expect([NFOfflineActionManager superclass] == [NSObject class], "NFOfflineActionManager superclass");
		expect([NFOfflineCoordinator superclass] == [NSObject class], "NFOfflineCoordinator superclass");
		expect([NFPersistenceManager superclass] == [NSObject class], "NFPersistenceManager superclass");
		expect([NFTrashFolder superclass] == [NFFolder class], "NFTrashFolder superclass");
		expect([NotesFramework superclass] == [NSObject class], "NotesFramework superclass");
		checkFolderName();
		checkMethods();
	}
	return failures ? 1 : 0;
}
