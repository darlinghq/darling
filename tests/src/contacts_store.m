// CNContactStore with its requests, groups, containers and predicates.
//
// Documented: https://developer.apple.com/documentation/contacts/cncontactstore
// The first part needs no access to contacts and passes unchanged on macOS 26.7.3. The second part adds, changes and deletes
// contacts of its own. On Darling it uses a home folder of its own. On a Mac it runs only with the argument "store" and with
// access to contacts, and it then writes to the real contacts of the user.
// Checks under onDarling() are choices of Darling's store that were not measured on macOS.
//
// Build: clang -fobjc-arc -framework Foundation -framework Contacts contacts_store.m
#import <Contacts/Contacts.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); } } while (0)
#define FAILS(expected, ...) do { NSError *error = nil; if (__VA_ARGS__) { failures++; printf("FAIL line %d: no error\n", __LINE__); } \
	else if (![error.domain isEqual:CNErrorDomain] || error.code != (expected)) { failures++; printf("FAIL line %d: %s\n", __LINE__, error.description.UTF8String); } } while (0)

static BOOL onDarling(void) { return access("/Volumes/SystemRoot", F_OK) == 0; }

static id roundTrip(id object, Class cls)
{
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:NULL];
	return data ? [NSKeyedUnarchiver unarchivedObjectOfClass:cls fromData:data error:NULL] : nil;
}

static void testValues(void)
{
	CNContactFetchRequest *request = [[CNContactFetchRequest alloc] initWithKeysToFetch:@[CNContactGivenNameKey]];
	CHECK(request.unifyResults && !request.mutableObjects && request.sortOrder == CNContactSortOrderNone && request.predicate == nil);
	CHECK([request.keysToFetch isEqual:@[CNContactGivenNameKey]]);
	CNMutableGroup *group = [CNMutableGroup new];
	CHECK([group.name isEqual:@""] && group.identifier.length >= 36 && ![group.identifier isEqual:[CNMutableGroup new].identifier]);
	group.name = @"Climbers";
	CNGroup *copy = [group copy];
	CHECK(![copy isKindOfClass:CNMutableGroup.class] && [copy isEqual:group] && [[copy mutableCopy] isKindOfClass:CNMutableGroup.class]);
	CHECK([roundTrip(copy, CNGroup.class) isEqual:copy]);
	request.predicate = [CNContact predicateForContactsWithIdentifiers:@[@"a", @"b"]];
	request.mutableObjects = YES;
	CNContactFetchRequest *decoded = roundTrip(request, CNContactFetchRequest.class);
	// macOS 26.7.3 archives a request but does not decode it with this class alone.
	CHECK(!onDarling() || (decoded.mutableObjects && decoded.unifyResults && [decoded.keysToFetch isEqual:request.keysToFetch] && decoded.predicate != nil));
	CHECK([CNContactFetchRequest.superclass isEqual:CNFetchRequest.class]);
	CNMutableContact *contact = [CNMutableContact new];
	contact.givenName = @"Ann";
	// Only a store evaluates it.
	CHECK([@[contact] filteredArrayUsingPredicate:[CNContact predicateForContactsMatchingName:@"Ann"]].count == 0);
}

static CNContactStore *store;
static NSArray *keys;

static BOOL save(void (^fill)(CNSaveRequest *request), NSError **error)
{
	CNSaveRequest *request = [CNSaveRequest new];
	fill(request);
	return [store executeSaveRequest:request error:error];
}

static NSUInteger count(NSPredicate *predicate)
{
	NSError *error = nil;
	NSArray *found = [store unifiedContactsMatchingPredicate:predicate keysToFetch:keys error:&error];
	if (found == nil)
		printf("  %s\n", error.description.UTF8String);
	return found ? found.count : NSNotFound;
}

static void testStore(void)
{
	store = [CNContactStore new];
	keys = @[CNContactGivenNameKey, CNContactFamilyNameKey, CNContactPhoneNumbersKey, CNContactEmailAddressesKey];
	NSString *family = [@"Zz" stringByAppendingString:[NSUUID.UUID.UUIDString substringToIndex:8]];
	__block int changes = 0;
	[NSNotificationCenter.defaultCenter addObserverForName:CNContactStoreDidChangeNotification object:nil queue:nil usingBlock:^(NSNotification *note) { changes++; }];

	CNMutableContact *ann = [CNMutableContact new], *bob = [CNMutableContact new];
	ann.givenName = @"Ann"; ann.familyName = family; ann.jobTitle = @"Guide";
	ann.phoneNumbers = @[[CNLabeledValue labeledValueWithLabel:CNLabelHome value:[CNPhoneNumber phoneNumberWithStringValue:@"+1 (555) 010-0999"]]];
	ann.emailAddresses = @[[CNLabeledValue labeledValueWithLabel:CNLabelWork value:[family stringByAppendingString:@"@example.com"]]];
	NSDateComponents *day = [NSDateComponents new];
	day.calendar = [NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian]; day.month = 2; day.day = 3;
	CNMutablePostalAddress *address = [CNMutablePostalAddress new];
	address.city = @"Rome";
	bob.givenName = @"Bob"; bob.familyName = family; bob.birthday = day; bob.postalAddresses = @[[CNLabeledValue labeledValueWithLabel:CNLabelHome value:address]];
	CNMutableGroup *group = [CNMutableGroup new], *inner = [CNMutableGroup new];
	group.name = @"Climbers"; inner.name = @"Beginners";
	NSError *error = nil;
	CHECK(save(^(CNSaveRequest *r) { [r addContact:bob toContainerWithIdentifier:nil]; [r addContact:ann toContainerWithIdentifier:store.defaultContainerIdentifier];
		[r addGroup:group toContainerWithIdentifier:nil]; [r addGroup:inner toContainerWithIdentifier:nil]; [r addMember:ann toGroup:group]; [r addSubgroup:inner toGroup:group]; }, &error));
	if (error) printf("  %s\n", error.description.UTF8String);

	CNContact *found = [[CNContactStore new] unifiedContactWithIdentifier:ann.identifier keysToFetch:keys error:&error];
	CHECK([found.givenName isEqual:@"Ann"] && ![found isKindOfClass:CNMutableContact.class] && [found.phoneNumbers isEqual:ann.phoneNumbers]);
	CHECK(![found isKeyAvailable:CNContactJobTitleKey]);
	NSString *raised = nil;
	@try { (void)found.jobTitle; } @catch (NSException *e) { raised = e.name; }
	CHECK([raised isEqual:CNContactPropertyNotFetchedExceptionName]);
	found = [store unifiedContactWithIdentifier:ann.identifier keysToFetch:@[[CNContactFormatter descriptorForRequiredKeysForStyle:CNContactFormatterStyleFullName]] error:NULL];
	CHECK([[CNContactFormatter stringFromContact:found style:CNContactFormatterStyleFullName] isEqual:[@"Ann " stringByAppendingString:family]]);

	CHECK(count([CNContact predicateForContactsMatchingName:family]) == 2 && count([CNContact predicateForContactsMatchingName:family.lowercaseString]) == 2);
	CHECK(count([CNContact predicateForContactsWithIdentifiers:@[ann.identifier, @"nobody"]]) == 1);
	CHECK(count([CNContact predicateForContactsMatchingEmailAddress:[family stringByAppendingString:@"@example.com"]]) == 1);
	CHECK(count([CNContact predicateForContactsMatchingPhoneNumber:[CNPhoneNumber phoneNumberWithStringValue:@"+1 (555) 010-0999"]]) >= 1);
	CHECK(count([CNContact predicateForContactsInGroupWithIdentifier:group.identifier]) == 1);
	CHECK([[store groupsMatchingPredicate:[CNGroup predicateForSubgroupsInGroupWithIdentifier:group.identifier] error:NULL] isEqual:@[inner]]);
	CHECK([[[store containersMatchingPredicate:[CNContainer predicateForContainerOfContactWithIdentifier:ann.identifier] error:NULL].firstObject identifier] isEqual:store.defaultContainerIdentifier]);

	found = [store unifiedContactWithIdentifier:bob.identifier keysToFetch:@[CNContactBirthdayKey, CNContactPostalAddressesKey, CNContactImageDataAvailableKey] error:NULL];
	CHECK(found.birthday.day == 3 && found.birthday.month == 2 && [found.postalAddresses isEqual:bob.postalAddresses] && !found.imageDataAvailable);

	CNContactFetchRequest *request = [[CNContactFetchRequest alloc] initWithKeysToFetch:keys];
	request.predicate = [CNContact predicateForContactsMatchingName:family];
	request.sortOrder = CNContactSortOrderGivenName;
	request.mutableObjects = YES;
	NSMutableArray *names = [NSMutableArray array];
	CHECK([store enumerateContactsWithFetchRequest:request error:NULL usingBlock:^(CNContact *c, BOOL *stop) { [names addObject:c.givenName]; CHECK([c isKindOfClass:CNMutableContact.class]); }]);
	CHECK([names isEqual:@[@"Ann", @"Bob"]]);
	__block int calls = 0;
	CHECK([store enumerateContactsWithFetchRequest:request error:NULL usingBlock:^(CNContact *c, BOOL *stop) { calls++; *stop = YES; }] && calls == 1);

	// Updating a contact with some of its keys leaves the others alone.
	CNMutableContact *part = [[store unifiedContactWithIdentifier:ann.identifier keysToFetch:@[CNContactGivenNameKey] error:NULL] mutableCopy];
	part.givenName = @"Anna";
	CHECK(save(^(CNSaveRequest *r) { [r updateContact:part]; }, NULL));
	found = [store unifiedContactWithIdentifier:ann.identifier keysToFetch:@[CNContactGivenNameKey, CNContactFamilyNameKey, CNContactJobTitleKey] error:NULL];
	CHECK([found.givenName isEqual:@"Anna"] && [found.familyName isEqual:family] && [found.jobTitle isEqual:@"Guide"]);

	FAILS(CNErrorCodeRecordDoesNotExist, [store unifiedContactWithIdentifier:@"nobody" keysToFetch:keys error:&error]);
	FAILS(CNErrorCodeInsertedRecordAlreadyExists, save(^(CNSaveRequest *r) { [r addContact:ann toContainerWithIdentifier:nil]; }, &error));
	FAILS(CNErrorCodeRecordDoesNotExist, save(^(CNSaveRequest *r) { [r updateContact:[CNMutableContact new]]; }, &error));
	error = nil;
	save(^(CNSaveRequest *r) { [r addContact:ann toContainerWithIdentifier:nil]; }, &error);
	CHECK([[error.userInfo[CNErrorUserInfoAffectedRecordsKey] firstObject] isEqual:ann]);
	if (onDarling())
	{
		FAILS(CNErrorCodeParentRecordDoesNotExist, save(^(CNSaveRequest *r) { [r addContact:[CNMutableContact new] toContainerWithIdentifier:@"nowhere"]; }, &error));
		FAILS(CNErrorCodeContainmentCycle, save(^(CNSaveRequest *r) { [r addSubgroup:group toGroup:inner]; }, &error));
		FAILS(CNErrorCodePredicateInvalid, [store unifiedContactsMatchingPredicate:[NSPredicate predicateWithValue:YES] keysToFetch:keys error:&error]);
		// A request that fails changes nothing.
		CNMutableContact *carl = [CNMutableContact new];
		carl.familyName = family;
		CHECK(!save(^(CNSaveRequest *r) { [r addContact:carl toContainerWithIdentifier:nil]; [r addContact:ann toContainerWithIdentifier:nil]; }, NULL));
		CHECK(count([CNContact predicateForContactsMatchingName:family]) == 2);
		CHECK(count([CNContact predicateForContactsMatchingName:[@"ann " stringByAppendingString:[family substringToIndex:6]]]) == 1);
		CHECK(count([CNContact predicateForContactsMatchingName:[family substringFromIndex:1]]) == 0);
	}

	CHECK(save(^(CNSaveRequest *r) { [r deleteContact:part]; [r deleteContact:bob]; [r deleteGroup:inner]; [r deleteGroup:group]; }, NULL));
	CHECK(count([CNContact predicateForContactsMatchingName:family]) == 0);
	CHECK([store groupsMatchingPredicate:[CNGroup predicateForGroupsWithIdentifiers:@[group.identifier, inner.identifier]] error:NULL].count == 0);
	for (int i = 0; i < 300 && changes == 0; i++)
		[NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
	CHECK(changes > 0);
}

// Darling's file. The home folder is a new one, see main().
static void testFile(NSString *home)
{
	// Saves at the same time all count.
	dispatch_apply(20, dispatch_get_global_queue(0, 0), ^(size_t i) {
		@autoreleasepool
		{
			CNMutableContact *contact = [CNMutableContact new];
			contact.familyName = @"Crowd";
			CNSaveRequest *request = [CNSaveRequest new];
			[request addContact:contact toContainerWithIdentifier:nil];
			[[CNContactStore new] executeSaveRequest:request error:NULL];
		}
	});
	CHECK(count([CNContact predicateForContactsMatchingName:@"Crowd"]) == 20);

	NSString *path = [home stringByAppendingPathComponent:@"Library/Application Support/AddressBook/Darling.contacts"];
	CHECK([NSData dataWithContentsOfFile:path].length > 0);
	NSData *damaged = [@"not an archive" dataUsingEncoding:NSUTF8StringEncoding];
	CHECK([damaged writeToFile:path atomically:YES]);
	FAILS(CNErrorCodeCommunicationError, [store unifiedContactsMatchingPredicate:[CNContact predicateForContactsMatchingName:@"Crowd"] keysToFetch:keys error:&error]);
	FAILS(CNErrorCodeCommunicationError, save(^(CNSaveRequest *r) { [r addContact:[CNMutableContact new] toContainerWithIdentifier:nil]; }, &error));
	CHECK([[NSData dataWithContentsOfFile:path] isEqual:damaged]);
}

int main(int argc, char **argv)
{
	char home[] = "/tmp/contacts-store.XXXXXX";
	// Before the first Foundation call, which looks up the home folder once.
	if (onDarling() && (mkdtemp(home) == NULL || setenv("HOME", home, 1) != 0 || setenv("CFFIXED_USER_HOME", home, 1) != 0))
		return 2;
	@autoreleasepool
	{
		if (onDarling() && ![NSHomeDirectory().stringByResolvingSymlinksInPath isEqual:@(home).stringByResolvingSymlinksInPath])
		{
			puts("FAIL: the home folder is not the one of this test");
			return 2; // nothing may be written to the real contacts
		}
		testValues();
		if (onDarling())
		{
			testStore();
			testFile(@(home));
			[NSFileManager.defaultManager removeItemAtPath:@(home) error:NULL];
		}
		else if (argc > 1 && strcmp(argv[1], "store") == 0 && [CNContactStore authorizationStatusForEntityType:CNEntityTypeContacts] == CNAuthorizationStatusAuthorized)
			testStore();
		else
			puts("the store is not tested");
		puts(failures ? "FAIL" : "PASS");
	}
	return failures != 0;
}
