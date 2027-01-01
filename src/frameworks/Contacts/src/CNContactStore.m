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

#import <Contacts/CNChangeHistoryFetchRequest.h>
#import <Contacts/CNContactStore.h>
#import <Contacts/CNContactFetchRequest.h>
#import <Contacts/CNError.h>
#import <Contacts/CNLabeledValue.h>
#import <Contacts/CNMutableContact.h>
#import <Contacts/CNPhoneNumber.h>
#import "CNContactDatabase.h"
#import "CNContactInternal.h"
#import "CNContactStoreInternal.h"
#import <darling-stub-forwarding.h>
#include <dispatch/dispatch.h>
#include <notify.h>
#include <stdio.h>
#include <unistd.h>

// 64-bit only, like CNContact. The 32-bit slice keeps the forwarding stub.
#if __LP64__

// Tells every process of the user, this one included, that the database changed.
static char changed[64];
static BOOL receivesChanges;

// GUESS: no object, and one notification for every save, also for one without steps.
static void postChange(void)
{
	[[NSNotificationCenter defaultCenter] postNotificationName:CNContactStoreDidChangeNotification object:nil];
}

static NSArray *wordsOfString(NSString *string)
{
	NSMutableArray *words = [NSMutableArray array];
	for (NSString *word in [string componentsSeparatedByCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]])
		if ([word length] != 0)
			[words addObject:word];
	return words;
}

// macOS describes this predicate as a prefix search without case and diacritics (black-box observation on 26.7.3, tier 2).
// GUESS: every word has to start a word of one of these names; no word finds nothing.
static BOOL matchesName(CNContact *contact, NSString *name)
{
	NSMutableArray *names = [NSMutableArray array];
	for (NSString *key in @[CNContactNamePrefixKey, CNContactGivenNameKey, CNContactMiddleNameKey, CNContactFamilyNameKey, CNContactPreviousFamilyNameKey,
		CNContactNameSuffixKey, CNContactNicknameKey, CNContactOrganizationNameKey, CNContactPhoneticGivenNameKey, CNContactPhoneticMiddleNameKey,
		CNContactPhoneticFamilyNameKey, CNContactPhoneticOrganizationNameKey])
		[names addObjectsFromArray:wordsOfString([contact valueForKey:key])];
	NSArray *words = wordsOfString(name);
	for (NSString *word in words)
	{
		BOOL found = NO;
		for (NSString *candidate in names)
			if ([candidate rangeOfString:word options:NSAnchoredSearch | NSCaseInsensitiveSearch | NSDiacriticInsensitiveSearch].location != NSNotFound)
			{
				found = YES;
				break;
			}
		if (!found)
			return NO;
	}
	return [words count] != 0;
}

static NSString *digitsOfString(NSString *string)
{
	NSMutableString *digits = [NSMutableString string];
	for (NSUInteger i = 0; i < [string length]; i++)
	{
		unichar c = [string characterAtIndex:i];
		if (c >= '0' && c <= '9')
			[digits appendFormat:@"%C", c];
	}
	return digits;
}

// GUESS: the digits are equal, or the shorter number has at least seven and ends the longer one, which then has a country or
// area code more.
static BOOL matchesPhoneNumber(CNContact *contact, CNPhoneNumber *number)
{
	NSString *wanted = digitsOfString([number stringValue]);
	for (CNLabeledValue *value in [contact phoneNumbers])
	{
		NSString *digits = digitsOfString([(CNPhoneNumber *)[value value] stringValue]);
		BOOL shorter = [digits length] < [wanted length];
		NSString *a = shorter ? digits : wanted, *b = shorter ? wanted : digits;
		if ([a length] != 0 && ([a isEqual:b] || ([a length] >= 7 && [b hasSuffix:a])))
			return YES;
	}
	return NO;
}

// GUESS: the whole address without case.
static BOOL matchesEmailAddress(CNContact *contact, NSString *address)
{
	for (CNLabeledValue *value in [contact emailAddresses])
		if ([address length] != 0 && [(NSString *)[value value] caseInsensitiveCompare:address] == NSOrderedSame)
			return YES;
	return NO;
}

static BOOL failed(NSError **error, NSInteger code, NSString *identifier)
{
	if (error != NULL)
		*error = CNContactStoreError(code, identifier, nil);
	return NO;
}

// The documentation allows only the predicates of the framework's own classes.
static BOOL isKind(NSPredicate *predicate, CNPredicateKind first, CNPredicateKind last, NSError **error)
{
	if (predicate == nil)
		return YES;
	if ([predicate isKindOfClass:[CNPredicate class]] && [(CNPredicate *)predicate kind] >= first && [(CNPredicate *)predicate kind] <= last)
		return YES;
	return failed(error, CNErrorCodePredicateInvalid, nil);
}

// GUESS: the order is open; here it can differ from call to call.
static NSArray *contactsMatching(CNContactDatabase *database, CNPredicate *predicate)
{
	if (predicate == nil)
		return [database contacts];
	id argument = [predicate argument];
	NSMutableArray *result = [NSMutableArray array];
	switch ([predicate kind])
	{
		case CNPredicateKindContactsWithIdentifiers:
		case CNPredicateKindContactsInGroup:
		{
			BOOL inGroup = [predicate kind] == CNPredicateKindContactsInGroup;
			NSArray *identifiers = inGroup ? [[database memberIdentifiersOfGroup:argument] allObjects] : argument;
			for (NSString *identifier in [NSOrderedSet orderedSetWithArray:identifiers ?: @[]])
			{
				CNContact *contact = [database contactWithIdentifier:identifier];
				if (contact != nil)
					[result addObject:contact];
			}
			return result;
		}
		case CNPredicateKindContactsInContainer:
			return [argument isEqual:[[CNContactDatabase container] identifier]] ? [database contacts] : result;
		default:
			break;
	}
	for (CNContact *contact in [database contacts])
	{
		CNPredicateKind kind = [predicate kind];
		if ((kind == CNPredicateKindContactsWithName && matchesName(contact, argument))
			|| (kind == CNPredicateKindContactsWithEmailAddress && matchesEmailAddress(contact, argument))
			|| (kind == CNPredicateKindContactsWithPhoneNumber && matchesPhoneNumber(contact, argument)))
			[result addObject:contact];
	}
	return result;
}

static CNContact *contactWithKeys(CNContact *contact, NSSet *keys, Class cls)
{
	NSMutableDictionary *values = [NSMutableDictionary dictionary];
	for (NSString *key in keys)
	{
		id value = [[contact _values] objectForKey:key];
		if ([key isEqual:CNContactImageDataAvailableKey])
			value = @([contact imageData] != nil);
		else if ([key isEqual:CNContactThumbnailImageDataKey])
			value = [contact imageData]; // GUESS: the picture in its full size. macOS makes a small one.
		if (value != nil)
			[values setObject:value forKey:key];
	}
	return [[[cls alloc] initWithIdentifier:[contact identifier] values:values availableKeys:keys] autorelease];
}

// The database keeps no history, so every request is answered as macOS answers one without a token or
// with a token it no longer knows: drop everything, then add what there is.
@implementation CNChangeHistoryEvent
- (id)copyWithZone:(NSZone *)zone { return [self retain]; }
- (void)acceptEventVisitor:(id<CNChangeHistoryEventVisitor>)visitor {}
@end

@implementation CNChangeHistoryDropEverythingEvent
- (void)acceptEventVisitor:(id<CNChangeHistoryEventVisitor>)visitor { [visitor visitDropEverythingEvent:self]; }
@end

@implementation CNChangeHistoryAddContactEvent

@synthesize contact = _contact;

- (instancetype)initWithContact:(CNContact *)contact
{
	if ((self = [super init]))
		_contact = [contact retain];
	return self;
}

- (void)dealloc
{
	[_contact release];
	[super dealloc];
}

- (NSString *)containerIdentifier { return [[CNContactDatabase container] identifier]; }
- (void)acceptEventVisitor:(id<CNChangeHistoryEventVisitor>)visitor { [visitor visitAddContactEvent:self]; }

@end

@implementation CNChangeHistoryAddGroupEvent

@synthesize group = _group;

- (instancetype)initWithGroup:(CNGroup *)group
{
	if ((self = [super init]))
		_group = [group retain];
	return self;
}

- (void)dealloc
{
	[_group release];
	[super dealloc];
}

- (NSString *)containerIdentifier { return [[CNContactDatabase container] identifier]; }

- (void)acceptEventVisitor:(id<CNChangeHistoryEventVisitor>)visitor
{
	if ([visitor respondsToSelector:@selector(visitAddGroupEvent:)])
		[visitor visitAddGroupEvent:self];
}

@end

@implementation CNFetchResult

@synthesize value = _value;
@synthesize currentHistoryToken = _currentHistoryToken;

- (instancetype)initWithValue:(id)value token:(NSData *)token
{
	if ((self = [super init]))
	{
		_value = [value retain];
		_currentHistoryToken = [token copy];
	}
	return self;
}

- (void)dealloc
{
	[_value release];
	[_currentHistoryToken release];
	[super dealloc];
}

@end

@implementation CNContactStore

- (NSData *)currentHistoryToken
{
	return [@"Darling" dataUsingEncoding:NSUTF8StringEncoding];
}

- (CNFetchResult *)enumeratorForChangeHistoryFetchRequest:(CNChangeHistoryFetchRequest *)request error:(NSError **)error
{
	if (request == nil)
	{
		failed(error, CNErrorCodeChangeHistoryInvalidFetchRequest, nil);
		return nil;
	}
	NSArray *contacts = [self _contactsMatchingPredicate:nil keys:[request additionalContactKeyDescriptors]
		order:CNContactSortOrderNone mutableObjects:[request mutableObjects] error:error];
	if (contacts == nil)
		return nil;
	NSMutableArray *events = [NSMutableArray array];
	[events addObject:[[[CNChangeHistoryDropEverythingEvent alloc] init] autorelease]];
	for (CNContact *contact in contacts)
		[events addObject:[[[CNChangeHistoryAddContactEvent alloc] initWithContact:contact] autorelease]];
	if ([request includeGroupChanges])
	{
		for (CNGroup *group in [self groupsMatchingPredicate:nil error:NULL])
			[events addObject:[[[CNChangeHistoryAddGroupEvent alloc] initWithGroup:group] autorelease]];
	}
	return [[[CNFetchResult alloc] initWithValue:[events objectEnumerator] token:[self currentHistoryToken]] autorelease];
}

+ (void)initialize
{
	if (self != [CNContactStore class])
		return;
	snprintf(changed, sizeof(changed), "org.darlinghq.Contacts.changed.%u", (unsigned)getuid());
	int token;
	receivesChanges = notify_register_dispatch(changed, &token, dispatch_get_main_queue(), ^(int t) { postChange(); }) == NOTIFY_STATUS_OK;
}

// Darling does not ask for permission: programs run with the rights of the user, whose file this is.
+ (CNAuthorizationStatus)authorizationStatusForEntityType:(CNEntityType)entityType
{
	return CNAuthorizationStatusAuthorized;
}

- (void)requestAccessForEntityType:(CNEntityType)entityType completionHandler:(void (^)(BOOL granted, NSError *error))completionHandler
{
	// Documented: the handler is called on an arbitrary queue.
	dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{ completionHandler(YES, nil); });
}

- (NSArray *)_contactsMatchingPredicate:(NSPredicate *)predicate keys:(NSArray *)descriptors order:(CNContactSortOrder)order mutableObjects:(BOOL)mutableObjects error:(NSError **)error
{
	if (!isKind(predicate, CNPredicateKindContactsWithName, CNPredicateKindContactsInContainer, error))
		return nil;
	CNContactDatabase *database = [CNContactDatabase databaseWithError:error];
	if (database == nil)
		return nil;
	NSArray *contacts = contactsMatching(database, (CNPredicate *)predicate);
	if (order != CNContactSortOrderNone)
		contacts = [contacts sortedArrayUsingComparator:[CNContact comparatorForNameSortOrder:order]];
	NSSet *keys = CNContactKeysOfDescriptors(descriptors);
	NSMutableArray *result = [NSMutableArray array];
	for (CNContact *contact in contacts)
		[result addObject:contactWithKeys(contact, keys, mutableObjects ? [CNMutableContact class] : [CNContact class])];
	return result;
}

// GUESS: no predicate is an invalid one here; only a fetch request documents nil.
- (NSArray *)unifiedContactsMatchingPredicate:(NSPredicate *)predicate keysToFetch:(NSArray *)keys error:(NSError **)error
{
	if (predicate == nil)
	{
		failed(error, CNErrorCodePredicateInvalid, nil);
		return nil;
	}
	return [self _contactsMatchingPredicate:predicate keys:keys order:CNContactSortOrderNone mutableObjects:NO error:error];
}

- (CNContact *)unifiedContactWithIdentifier:(NSString *)identifier keysToFetch:(NSArray *)keys error:(NSError **)error
{
	CNContactDatabase *database = [CNContactDatabase databaseWithError:error];
	if (database == nil)
		return nil;
	CNContact *contact = [database contactWithIdentifier:identifier];
	if (contact == nil)
	{
		failed(error, CNErrorCodeRecordDoesNotExist, identifier);
		return nil;
	}
	return contactWithKeys(contact, CNContactKeysOfDescriptors(keys), [CNContact class]);
}

// No public API chooses the card of the user, so there is none. GUESS: the error.
- (CNContact *)unifiedMeContactWithKeysToFetch:(NSArray *)keys error:(NSError **)error
{
	failed(error, CNErrorCodeRecordDoesNotExist, nil);
	return nil;
}

- (BOOL)enumerateContactsWithFetchRequest:(CNContactFetchRequest *)fetchRequest error:(NSError **)error usingBlock:(void (NS_NOESCAPE ^)(CNContact *contact, BOOL *stop))block
{
	NSArray *contacts = [self _contactsMatchingPredicate:[fetchRequest predicate] keys:[fetchRequest keysToFetch] order:[fetchRequest sortOrder] mutableObjects:[fetchRequest mutableObjects] error:error];
	BOOL stop = NO;
	for (CNContact *contact in contacts)
	{
		block(contact, &stop);
		if (stop)
			break;
	}
	return contacts != nil;
}

- (NSArray *)groupsMatchingPredicate:(NSPredicate *)predicate error:(NSError **)error
{
	if (!isKind(predicate, CNPredicateKindGroupsWithIdentifiers, CNPredicateKindGroupsInContainer, error))
		return nil;
	CNContactDatabase *database = [CNContactDatabase databaseWithError:error];
	if (database == nil || predicate == nil)
		return [database groups];
	CNPredicateKind kind = [(CNPredicate *)predicate kind];
	id argument = [(CNPredicate *)predicate argument];
	if (kind == CNPredicateKindGroupsInContainer)
		return [argument isEqual:[[CNContactDatabase container] identifier]] ? [database groups] : @[];
	NSArray *identifiers = kind == CNPredicateKindGroupsWithIdentifiers ? argument : [[database subgroupIdentifiersOfGroup:argument] allObjects];
	NSMutableArray *groups = [NSMutableArray array];
	for (NSString *identifier in [NSOrderedSet orderedSetWithArray:identifiers ?: @[]])
	{
		CNGroup *group = [database groupWithIdentifier:identifier];
		if (group != nil)
			[groups addObject:group];
	}
	return groups;
}

- (NSArray *)containersMatchingPredicate:(NSPredicate *)predicate error:(NSError **)error
{
	if (!isKind(predicate, CNPredicateKindContainersWithIdentifiers, CNPredicateKindContainerOfGroup, error))
		return nil;
	CNContactDatabase *database = [CNContactDatabase databaseWithError:error];
	if (database == nil)
		return nil;
	CNContainer *container = [CNContactDatabase container];
	id argument = [(CNPredicate *)predicate argument];
	BOOL matches = YES;
	if (predicate != nil && [(CNPredicate *)predicate kind] == CNPredicateKindContainersWithIdentifiers)
		matches = [argument containsObject:[container identifier]];
	else if (predicate != nil && [(CNPredicate *)predicate kind] == CNPredicateKindContainerOfContact)
		matches = [database contactWithIdentifier:argument] != nil;
	else if (predicate != nil)
		matches = [database groupWithIdentifier:argument] != nil;
	return matches ? @[container] : @[];
}

- (BOOL)executeSaveRequest:(CNSaveRequest *)saveRequest error:(NSError **)error
{
	if (![CNContactDatabase executeSaveRequest:saveRequest error:error])
		return NO;
	// Without the notification server only this process learns of the change.
	if (!receivesChanges || notify_post(changed) != NOTIFY_STATUS_OK)
		dispatch_async(dispatch_get_main_queue(), ^{ postChange(); });
	return YES;
}

- (NSString *)defaultContainerIdentifier
{
	return [[CNContactDatabase container] identifier];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#else

// The methods of the public header have no implementation in the 32-bit stub.
#pragma clang diagnostic ignored "-Wincomplete-implementation"

@implementation CNContactStore

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#endif
