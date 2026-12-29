/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import "CNContactDatabase.h"
#import "CNContactInternal.h"
#import "CNContactStoreInternal.h"
#import <Contacts/CNError.h>
#import <Contacts/CNMutableContact.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#if __LP64__

// Darling's own format, not the one of macOS: a keyed archive of a dictionary. Every contact and group is an archive of its
// own, so one that cannot be decoded, say because its value has a class of another program, does not hide the others.
static NSString * const kContacts = @"contacts"; // identifier -> archived CNContact
static NSString * const kGroups = @"groups"; // identifier -> archived CNGroup
static NSString * const kMembers = @"members"; // group identifier -> identifiers of contacts
static NSString * const kSubgroups = @"subgroups"; // group identifier -> identifiers of groups

NSError *CNContactStoreError(NSInteger code, NSString *identifier, id record)
{
	NSMutableDictionary *info = [NSMutableDictionary dictionary];
	if (identifier != nil)
		[info setObject:@[identifier] forKey:CNErrorUserInfoAffectedRecordIdentifiersKey];
	if (record != nil)
		[info setObject:@[record] forKey:CNErrorUserInfoAffectedRecordsKey];
	return [NSError errorWithDomain:CNErrorDomain code:code userInfo:info];
}

static NSString *directory(void)
{
	NSString *support = [NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES) firstObject];
	return [support stringByAppendingPathComponent:@"AddressBook"];
}

static NSString *databasePath(void)
{
	return [directory() stringByAppendingPathComponent:@"Darling.contacts"];
}

// GUESS: the code for a file that cannot be read or written.
static NSError *fileError(int code)
{
	NSError *reason = [NSError errorWithDomain:NSPOSIXErrorDomain code:code userInfo:nil];
	return [NSError errorWithDomain:CNErrorDomain code:CNErrorCodeCommunicationError userInfo:@{NSUnderlyingErrorKey: reason}];
}

// A lock file of its own, because saving replaces the database file. Closing the descriptor unlocks it.
static int lockDatabase(NSError **error)
{
	[[NSFileManager defaultManager] createDirectoryAtPath:directory() withIntermediateDirectories:YES attributes:@{NSFilePosixPermissions: @0700} error:NULL];
	int fd = open([[databasePath() stringByAppendingString:@".lock"] fileSystemRepresentation], O_RDWR | O_CREAT | O_CLOEXEC, 0600);
	int result = -1;
	if (fd >= 0)
		while ((result = flock(fd, LOCK_EX)) != 0 && errno == EINTR)
			;
	if (result != 0)
	{
		int code = errno;
		if (fd >= 0)
			close(fd);
		if (error != NULL)
			*error = fileError(code);
		return -1;
	}
	return fd;
}

static int writeDatabase(NSData *data)
{
	NSString *temporary = [databasePath() stringByAppendingString:@".new"]; // only used under the lock
	int fd = open([temporary fileSystemRepresentation], O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	if (fd < 0)
		return errno;
	const char *bytes = [data bytes];
	size_t left = [data length];
	int code = 0;
	while (left > 0 && code == 0)
	{
		ssize_t written = write(fd, bytes, left);
		if (written >= 0)
		{
			bytes += written;
			left -= written;
		}
		else if (errno != EINTR)
			code = errno;
	}
	if (code == 0 && fsync(fd) != 0)
		code = errno;
	if (close(fd) != 0 && code == 0)
		code = errno;
	if (code == 0 && rename([temporary fileSystemRepresentation], [databasePath() fileSystemRepresentation]) != 0)
		code = errno;
	if (code != 0)
		unlink([temporary fileSystemRepresentation]);
	return code;
}

static BOOL isTable(id table, Class valueClass)
{
	if (![table isKindOfClass:[NSDictionary class]])
		return NO;
	for (id key in table)
	{
		id value = [table objectForKey:key];
		if (![key isKindOfClass:[NSString class]] || ![value isKindOfClass:valueClass])
			return NO;
		if ([value isKindOfClass:[NSSet class]])
			for (id member in value)
				if (![member isKindOfClass:[NSString class]])
					return NO;
	}
	return YES;
}

// Once per process: every fetch reads the file.
static void reportUnreadable(NSString *identifier, NSError *reason)
{
	static NSMutableSet *reported;
	@synchronized ([CNContactDatabase class])
	{
		if (reported == nil)
			reported = [[NSMutableSet alloc] init];
		if ([reported containsObject:identifier])
			return;
		[reported addObject:identifier];
	}
	NSLog(@"Contacts: the record %@ cannot be read: %@", identifier, reason);
}

@implementation CNContactDatabase {
	NSMutableDictionary *_tables; // what the file holds
	NSMutableDictionary *_records; // identifier -> CNContact or CNGroup, those that could be decoded
}

- (void)dealloc
{
	[_tables release];
	[_records release];
	[super dealloc];
}

- (BOOL)_loadWithError:(NSError **)error
{
	_tables = [[NSMutableDictionary alloc] init];
	_records = [[NSMutableDictionary alloc] init];
	NSDictionary *classes = @{kContacts: [NSData class], kGroups: [NSData class], kMembers: [NSSet class], kSubgroups: [NSSet class]};
	for (NSString *name in classes)
		[_tables setObject:[NSMutableDictionary dictionary] forKey:name];
	NSError *reason = nil;
	NSData *data = [NSData dataWithContentsOfFile:databasePath() options:0 error:&reason];
	if (data == nil && [[reason domain] isEqual:NSCocoaErrorDomain] && ([reason code] == NSFileReadNoSuchFileError || [reason code] == NSFileNoSuchFileError))
		return YES;
	NSDictionary *stored = nil;
	if (data != nil)
	{
		NSSet *allowed = [NSSet setWithObjects:[NSDictionary class], [NSSet class], [NSString class], [NSData class], nil];
		stored = [NSKeyedUnarchiver unarchivedObjectOfClasses:allowed fromData:data error:&reason];
	}
	BOOL valid = [stored isKindOfClass:[NSDictionary class]];
	for (NSString *name in classes)
	{
		if (!valid || !isTable([stored objectForKey:name], [classes objectForKey:name]))
		{
			// An unreadable file is never replaced by an empty one: a save starts with loading.
			if (error != NULL)
				*error = [NSError errorWithDomain:CNErrorDomain code:CNErrorCodeCommunicationError userInfo:reason != nil ? @{NSUnderlyingErrorKey: reason} : nil];
			return NO;
		}
		[_tables setObject:[NSMutableDictionary dictionaryWithDictionary:[stored objectForKey:name]] forKey:name];
	}
	for (NSString *name in @[kContacts, kGroups])
	{
		NSDictionary *table = [_tables objectForKey:name];
		for (NSString *identifier in table)
		{
			id record = [NSKeyedUnarchiver unarchivedObjectOfClass:name == kContacts ? [CNContact class] : [CNGroup class] fromData:[table objectForKey:identifier] error:&reason];
			if ([[record identifier] isEqual:identifier])
				[_records setObject:record forKey:identifier];
			else
				reportUnreadable(identifier, reason);
		}
	}
	return YES;
}

+ (instancetype)databaseWithError:(NSError **)error
{
	// No lock: a save puts a complete file in place.
	CNContactDatabase *database = [[[self alloc] init] autorelease];
	return [database _loadWithError:error] ? database : nil;
}

// GUESS: one container of the local type. Its identifier only has to be the same in every process.
+ (CNContainer *)container
{
	return [[[CNContainer alloc] initWithIdentifier:@"Darling-Local" name:@"Local contacts" type:CNContainerTypeLocal] autorelease];
}

- (id)_recordOfClass:(Class)cls withIdentifier:(NSString *)identifier
{
	id record = identifier != nil ? [_records objectForKey:identifier] : nil;
	return [record isKindOfClass:cls] ? record : nil;
}

- (NSArray *)_recordsOfClass:(Class)cls
{
	NSMutableArray *records = [NSMutableArray array];
	for (id record in [_records allValues])
		if ([record isKindOfClass:cls])
			[records addObject:record];
	return records;
}

- (NSArray *)contacts
{
	return [self _recordsOfClass:[CNContact class]];
}

- (CNContact *)contactWithIdentifier:(NSString *)identifier
{
	return [self _recordOfClass:[CNContact class] withIdentifier:identifier];
}

- (NSArray *)groups
{
	return [self _recordsOfClass:[CNGroup class]];
}

- (CNGroup *)groupWithIdentifier:(NSString *)identifier
{
	return [self _recordOfClass:[CNGroup class] withIdentifier:identifier];
}

- (NSSet *)memberIdentifiersOfGroup:(NSString *)identifier
{
	return identifier != nil ? [[_tables objectForKey:kMembers] objectForKey:identifier] : nil;
}

- (NSSet *)subgroupIdentifiersOfGroup:(NSString *)identifier
{
	return identifier != nil ? [[_tables objectForKey:kSubgroups] objectForKey:identifier] : nil;
}

- (void)_setIdentifier:(NSString *)identifier inGroup:(NSString *)group ofTable:(NSString *)name present:(BOOL)present
{
	NSMutableDictionary *table = [_tables objectForKey:name];
	NSMutableSet *set = [NSMutableSet setWithSet:[table objectForKey:group] ?: [NSSet set]];
	if (present)
		[set addObject:identifier];
	else
		[set removeObject:identifier];
	[table setObject:set forKey:group];
}

- (void)_removeIdentifier:(NSString *)identifier fromAllGroupsOfTable:(NSString *)name
{
	for (NSString *group in [[_tables objectForKey:name] allKeys])
		[self _setIdentifier:identifier inGroup:group ofTable:name present:NO];
}

- (BOOL)_group:(NSString *)group contains:(NSString *)other
{
	NSMutableArray *groups = [NSMutableArray arrayWithObject:group];
	for (NSUInteger i = 0; i < [groups count]; i++)
	{
		if ([[groups objectAtIndex:i] isEqual:other])
			return YES;
		for (NSString *subgroup in [self subgroupIdentifiersOfGroup:[groups objectAtIndex:i]])
			if (![groups containsObject:subgroup])
				[groups addObject:subgroup];
	}
	return NO;
}

// The stored contact with the keys that the given one has. Keys that were not fetched keep their stored value.
- (CNContact *)_contactByUpdatingWith:(CNContact *)contact
{
	NSMutableDictionary *values = [NSMutableDictionary dictionaryWithDictionary:[[self contactWithIdentifier:[contact identifier]] _values]];
	for (NSString *key in CNContactAllKeys())
	{
		if (![contact isKeyAvailable:key])
			continue;
		id value = [[contact _values] objectForKey:key];
		if (value != nil)
			[values setObject:value forKey:key];
		else
			[values removeObjectForKey:key];
	}
	// Both follow from the image; see CNContactStore.m.
	[values removeObjectForKey:CNContactImageDataAvailableKey];
	[values removeObjectForKey:CNContactThumbnailImageDataKey];
	return [[[CNContact alloc] initWithIdentifier:[contact identifier] values:values availableKeys:nil] autorelease];
}

// An existing record that is added and a missing one that is changed have a documented code. GUESS: the others are chosen by
// their names, and removing something that is not in the group is no error.
- (NSInteger)_errorOfAction:(CNSaveAction)action object:(id)object other:(id)other
{
	NSString *identifier = [object identifier];
	BOOL isContact = action <= CNSaveDeleteContact || action >= CNSaveAddMember;
	BOOL exists = isContact ? [self contactWithIdentifier:identifier] != nil : [self groupWithIdentifier:identifier] != nil;
	if (action == CNSaveAddContact || action == CNSaveAddGroup)
	{
		// Also when the stored one cannot be read: it is not replaced.
		if (exists || [[_tables objectForKey:kContacts] objectForKey:identifier] != nil || [[_tables objectForKey:kGroups] objectForKey:identifier] != nil)
			return CNErrorCodeInsertedRecordAlreadyExists;
		return other == nil || [other isEqual:[[CNContactDatabase container] identifier]] ? 0 : CNErrorCodeParentRecordDoesNotExist;
	}
	if (!exists)
		return CNErrorCodeRecordDoesNotExist;
	if (action >= CNSaveAddSubgroup && [self groupWithIdentifier:[other identifier]] == nil)
		return CNErrorCodeParentRecordDoesNotExist;
	if (action == CNSaveAddSubgroup && [self _group:identifier contains:[other identifier]])
		return CNErrorCodeContainmentCycle;
	return 0;
}

- (BOOL)_storeRecord:(id)record inTable:(NSString *)name
{
	NSError *reason = nil;
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:record requiringSecureCoding:YES error:&reason];
	// Only what can be read again is saved.
	record = data != nil ? [NSKeyedUnarchiver unarchivedObjectOfClass:name == kContacts ? [CNContact class] : [CNGroup class] fromData:data error:&reason] : nil;
	if (record == nil)
	{
		NSLog(@"Contacts: a record cannot be saved: %@", reason);
		return NO;
	}
	[[_tables objectForKey:name] setObject:data forKey:[record identifier]];
	[_records setObject:record forKey:[record identifier]];
	return YES;
}

- (void)_removeRecord:(NSString *)identifier fromTable:(NSString *)name
{
	[[_tables objectForKey:name] removeObjectForKey:identifier];
	[_records removeObjectForKey:identifier];
}

- (BOOL)_performAction:(CNSaveAction)action object:(id)object other:(id)other
{
	NSString *identifier = [object identifier];
	switch (action)
	{
		case CNSaveAddContact:
		case CNSaveUpdateContact:
			return [self _storeRecord:[self _contactByUpdatingWith:object] inTable:kContacts];
		case CNSaveDeleteContact:
			[self _removeRecord:identifier fromTable:kContacts];
			[self _removeIdentifier:identifier fromAllGroupsOfTable:kMembers];
			break;
		case CNSaveAddGroup:
		case CNSaveUpdateGroup:
			return [self _storeRecord:[[object copy] autorelease] inTable:kGroups];
		case CNSaveDeleteGroup:
			[self _removeRecord:identifier fromTable:kGroups];
			[[_tables objectForKey:kMembers] removeObjectForKey:identifier];
			[[_tables objectForKey:kSubgroups] removeObjectForKey:identifier];
			[self _removeIdentifier:identifier fromAllGroupsOfTable:kSubgroups];
			break;
		case CNSaveAddSubgroup:
		case CNSaveRemoveSubgroup:
			[self _setIdentifier:identifier inGroup:[other identifier] ofTable:kSubgroups present:action == CNSaveAddSubgroup];
			break;
		case CNSaveAddMember:
		case CNSaveRemoveMember:
			[self _setIdentifier:identifier inGroup:[other identifier] ofTable:kMembers present:action == CNSaveAddMember];
			break;
	}
	return YES;
}

+ (BOOL)executeSaveRequest:(CNSaveRequest *)request error:(NSError **)error
{
	int lock = lockDatabase(error);
	if (lock < 0)
		return NO;
	__block NSError *failure = nil;
	@try
	{
		CNContactDatabase *database = [self databaseWithError:&failure];
		if (database != nil)
		{
			[request enumerateSteps:^(CNSaveAction action, id object, id other, BOOL *stop) {
				NSInteger code = [database _errorOfAction:action object:object other:other];
				if (code == 0 && ![database _performAction:action object:object other:other])
					code = CNErrorCodeValidationTypeMismatch;
				if (code == 0)
					return;
				failure = CNContactStoreError(code, [object identifier], object);
				*stop = YES;
			}];
		}
		if (failure == nil)
		{
			NSError *reason = nil;
			NSData *data = [NSKeyedArchiver archivedDataWithRootObject:database->_tables requiringSecureCoding:YES error:&reason];
			int code = data != nil ? writeDatabase(data) : 0;
			if (data == nil)
				failure = [NSError errorWithDomain:CNErrorDomain code:CNErrorCodeCommunicationError userInfo:reason != nil ? @{NSUnderlyingErrorKey: reason} : nil];
			else if (code != 0)
				failure = fileError(code);
		}
	}
	@finally
	{
		close(lock);
	}
	if (failure != nil && error != NULL)
		*error = failure;
	return failure == nil;
}

@end

#endif
