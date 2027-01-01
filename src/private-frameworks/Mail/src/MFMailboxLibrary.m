/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2027 Darling Developers */

#import <Mail/Mail.h>
#import <darling-stub-forwarding.h>
#include <os/log.h>

#if __has_feature(objc_arc)
#error "MFMailboxLibrary.m must be compiled with MRC (-fno-objc-arc)"
#endif

#define LOG_STUB_ONCE() do { \
	static dispatch_once_t once; \
	dispatch_once(&once, ^{ NSLog(@"Darling: %s is a stub", __func__); }); \
} while (0)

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
+ (NSInteger)libraryStatusAsWriter:(BOOL)writer { (void)writer; LOG_STUB_ONCE(); return 0; }
- (id)persistence { LOG_STUB_ONCE(); return nil; }
- (void)upgradeMessageDirectoriesIfNeeded { LOG_STUB_ONCE(); }
- (void)updateDatabaseValuesIfNeeded { LOG_STUB_ONCE(); }

- (NSArray *)messagesMatchingCriterion:(id)criterion options:(NSUInteger)options searchType:(NSInteger)searchType
{
	(void)criterion;
	(void)options;
	(void)searchType;
	LOG_STUB_ONCE();
	return @[];
}
@end

@implementation MFLibraryStore (Library)
// GUESS: which of the MFLibraryLoad flags are the default is unknown.
+ (NSUInteger)defaultLoadOptions { LOG_STUB_ONCE(); return 0; }
@end

static NSArray *smartMailboxes;

@implementation MFMailbox (Library)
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
	LOG_STUB_ONCE();
	return dictionary;
}

// Reads the name, identifier and children only. Criteria and mailbox type are not read.
- (id)initWithDictionaryRepresentation:(NSDictionary *)dictionary copyUUID:(BOOL)copyUUID
{
	self = [super init];
	if (!self) return nil;
	LOG_STUB_ONCE();
	if (![dictionary isKindOfClass:[NSDictionary class]]) dictionary = nil;
	id name = dictionary[MFMailboxKeyName];
	if ([name isKindOfClass:[NSString class]]) objc_setAssociatedObject(self, @selector(displayName), name, OBJC_ASSOCIATION_COPY);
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
@end

@implementation MFSpecialMailbox (Library)
// GUESS: what the criterion of a special mailbox selects is unknown.
- (MFMessageCriterion *)criterion { LOG_STUB_ONCE(); return nil; }
@end

@implementation MFSyncedSmartMailboxesFile (Library)
+ (MFSyncedSmartMailboxesFile *)syncedSmartMailboxesFile { return DarlingStubSharedObject(self); }
@end

@implementation MFVIPSendersController (Library)
// There is no VIP store, so there are no VIP mailboxes.
- (NSArray *)VIPSendersMailboxes { LOG_STUB_ONCE(); return @[]; }
@end
