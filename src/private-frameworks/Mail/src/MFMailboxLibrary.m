/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2027 Darling Developers */

#import <Mail/Mail.h>
#import <darling-stub-forwarding.h>
#include <os/log.h>

#if __has_feature(objc_arc)
#error "MFMailboxLibrary.m must be compiled with MRC (-fno-objc-arc)"
#endif

// There is no mail store: nothing is kept between processes.
static _Atomic _Bool libraryInitialized;

@implementation MFLibrary (Library)
+ (BOOL)isInitialized { return libraryInitialized; }
- (void)setInitialized:(BOOL)initialized { libraryInitialized = initialized; }

+ (os_log_t)log
{
	static os_log_t log;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ log = os_log_create("org.darlinghq.mail", "MFLibrary"); });
	return log;
}

// GUESS: the meaning of the status codes is unknown.
+ (NSInteger)libraryStatusAsWriter:(BOOL)writer { (void)writer; DARLING_NOT_IMPLEMENTED(); return 0; }
- (id)persistence { DARLING_NOT_IMPLEMENTED(); return nil; }
- (void)upgradeMessageDirectoriesIfNeeded { DARLING_NOT_IMPLEMENTED(); }
- (void)updateDatabaseValuesIfNeeded { DARLING_NOT_IMPLEMENTED(); }

- (NSArray *)messagesMatchingCriterion:(id)criterion options:(NSUInteger)options searchType:(NSInteger)searchType
{
	(void)criterion;
	(void)options;
	(void)searchType;
	DARLING_NOT_IMPLEMENTED();
	return @[];
}
@end

@implementation MFLibraryStore (Library)
// GUESS: which of the MFLibraryLoad flags are the default is unknown.
+ (NSUInteger)defaultLoadOptions { DARLING_NOT_IMPLEMENTED(); return 0; }
@end

static NSArray *smartMailboxes;

@implementation MFMailbox (Library)
// A mailbox is its own copy: Mail uses mailboxes as dictionary keys.
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [self retain]; }

+ (NSArray *)smartMailboxes
{
	@synchronized ([MFMailbox class]) {
		return smartMailboxes ? [[smartMailboxes retain] autorelease] : @[];
	}
}

+ (void)setSmartMailboxes:(NSArray *)mailboxes
{
	@synchronized ([MFMailbox class]) {
		NSArray *copy = [mailboxes copy];
		[smartMailboxes release];
		smartMailboxes = copy;
	}
}

// GUESS: the mapping of persisted mailbox types is unknown; the dictionary is returned unchanged.
+ (NSDictionary *)_switchMailboxTypesFromPersistedTypesForMailboxDictionary:(NSDictionary *)dictionary
{
	DARLING_NOT_IMPLEMENTED();
	return dictionary;
}

// Reads the name, identifier and children only. Criteria and mailbox type are not read.
- (id)initWithDictionaryRepresentation:(NSDictionary *)dictionary copyUUID:(BOOL)copyUUID
{
	self = [super init];
	if (!self) return nil;
	if (![dictionary isKindOfClass:[NSDictionary class]]) dictionary = nil;
	id name = dictionary[MFMailboxKeyName];
	if ([name isKindOfClass:[NSString class]]) {
		objc_setAssociatedObject(self, @selector(displayName), name, OBJC_ASSOCIATION_COPY);
		DARLING_NOT_IMPLEMENTED();
	} else {
		// No keys or values of the dictionary: either can be the user's data.
		static dispatch_once_t once;
		dispatch_once(&once, ^{
			NSLog(@"Darling: %s is a stub; no name in the dictionary (%lu keys; name %d, identifier %d, children %d)",
				__func__, (unsigned long)dictionary.count, dictionary[MFMailboxKeyName] != nil,
				dictionary[MFSmartMailboxKeyID] != nil, dictionary[MFMailboxChildrenKey] != nil);
		});
	}
	id identifier = copyUUID ? dictionary[MFSmartMailboxKeyID] : nil;
	if (![identifier isKindOfClass:[NSString class]]) identifier = NSUUID.UUID.UUIDString;
	objc_setAssociatedObject(self, @selector(persistentUIIdentifier), identifier, OBJC_ASSOCIATION_COPY);
	NSMutableArray *children = [NSMutableArray array];
	id entries = dictionary[MFMailboxChildrenKey];
	if ([entries isKindOfClass:[NSArray class]]) {
		for (id entry in entries) {
			if (![entry isKindOfClass:[NSDictionary class]]) continue;
			MFMailbox *child = [[[self class] alloc] initWithDictionaryRepresentation:entry copyUUID:copyUUID];
			[children addObject:child];
			[child release];
		}
	}
	objc_setAssociatedObject(self, @selector(children), children, OBJC_ASSOCIATION_COPY);
	return self;
}

- (NSString *)displayName { return objc_getAssociatedObject(self, @selector(displayName)); }
- (NSString *)persistentUIIdentifier { return objc_getAssociatedObject(self, @selector(persistentUIIdentifier)); }
- (NSArray *)children
{
	NSArray *children = objc_getAssociatedObject(self, @selector(children));
	return children ? children : @[];
}

// What a mailbox answers with no mail store. MFSpecialMailbox overrides some of these.
- (NSString *)displayNameUsingAccountNameIfSpecial:(BOOL)useAccountName allowOrphanedAlertString:(BOOL)allowAlert
{
	(void)useAccountName;
	(void)allowAlert;
	return self.displayName;
}
- (BOOL)isSpecialMailbox { return NO; }
- (BOOL)isDraftsMailbox { return NO; }
- (BOOL)isOutbox { return NO; }
- (BOOL)isSentMailbox { return NO; }
- (MFMailbox *)selfOrOnlyVisibleChildHidingGmail:(BOOL)hidingGmail { (void)hidingGmail; return self; }
- (id)account { return [MFLocalAccount localAccount]; }
- (NSMutableArray *)mutableCopyOfChildren { return [self.children mutableCopy]; }
- (NSMutableArray *)mutableCopyOfChildrenIncludingHiddenChildren:(BOOL)includeHidden hidingGmail:(BOOL)hidingGmail
{
	(void)includeHidden;
	(void)hidingGmail;
	return [self.children mutableCopy];
}
- (NSUInteger)displayCount { return 0; }
- (BOOL)hasMessages { return NO; }
- (BOOL)isPlaceholder { return NO; }
- (BOOL)isSpotlightMailbox { return NO; }
- (MFMailbox *)parent { return nil; }
- (NSString *)accountRelativePath { return @""; }
- (NSURL *)URL { return nil; }
- (id)userInfoObjectForKey:(id)key { (void)key; return nil; }
- (void)enumerateVisibleChildrenHidingGmail:(BOOL)hidingGmail usingBlock:(void (^)(id child, NSUInteger idx, BOOL *stop))block
{
	(void)hidingGmail;
	[self.children enumerateObjectsUsingBlock:block];
}
@end

@implementation MFSpecialMailbox (Library)
// GUESS: what the criterion of a special mailbox selects is unknown.
- (MFMessageCriterion *)criterion { DARLING_NOT_IMPLEMENTED(); return nil; }
@end

@implementation MFSyncedSmartMailboxesFile (Library)
+ (MFSyncedSmartMailboxesFile *)syncedSmartMailboxesFile { return DarlingStubSharedObject(self); }
@end

@implementation MFVIPSendersController (Library)
// There is no VIP store, so there are no VIP mailboxes.
- (NSArray *)VIPSendersMailboxes { DARLING_NOT_IMPLEMENTED(); return @[]; }
@end

// A number that a caller set earlier; 0 before that.
static NSInteger numberFor(id object, SEL key) { return [objc_getAssociatedObject(object, key) integerValue]; }
static void setNumber(id object, SEL key, NSInteger value) { objc_setAssociatedObject(object, key, @(value), OBJC_ASSOCIATION_RETAIN); }

// These only keep what the caller sets: nothing here searches or sorts messages yet.
@implementation MFMessageCriterion (Library)
- (NSInteger)criterionType { return numberFor(self, @selector(criterionType)); }
- (void)setCriterionType:(NSInteger)type { setNumber(self, @selector(criterionType), type); }
- (NSInteger)qualifier { return numberFor(self, @selector(qualifier)); }
- (void)setQualifier:(NSInteger)qualifier { setNumber(self, @selector(qualifier), qualifier); }
- (NSInteger)specialMailboxTypeCode { return numberFor(self, @selector(specialMailboxTypeCode)); }
- (void)setSpecialMailboxTypeCode:(NSInteger)code { setNumber(self, @selector(specialMailboxTypeCode), code); }
@end

@implementation MFMessageSortingInformation (Library)
- (id)sortValues { return objc_getAssociatedObject(self, @selector(sortValues)); }
- (void)setSortValues:(id)values { objc_setAssociatedObject(self, @selector(sortValues), values, OBJC_ASSOCIATION_RETAIN); }
- (BOOL)skipAutomaticSecondarySort { return numberFor(self, @selector(skipAutomaticSecondarySort)) != 0; }
- (void)setSkipAutomaticSecondarySort:(BOOL)skip { setNumber(self, @selector(skipAutomaticSecondarySort), skip); }
@end

@implementation MFMessageSortingValue (Library)
+ (id)copySortDataForMessages:(id)messages sortOrders:(id)sortOrders includeDataForAutomaticSecondarySort:(BOOL)include withDelegate:(id)delegate
{
	(void)messages;
	(void)sortOrders;
	(void)include;
	(void)delegate;
	DARLING_NOT_IMPLEMENTED();
	return nil;
}
@end

@implementation MFMessageThread (Library)
// Threads are not expanded: every element is returned as it is.
+ (NSArray *)messagesByExpandingThreads:(id<NSFastEnumeration>)messages
{
	DARLING_NOT_IMPLEMENTED();
	NSMutableArray *result = [NSMutableArray array];
	for (id message in messages) [result addObject:message];
	return result;
}
@end
