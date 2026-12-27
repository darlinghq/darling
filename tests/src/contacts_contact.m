// CNContact, CNMutableContact, CNContactFormatter and the value classes CNContactRelation, CNSocialProfile and
// CNInstantMessageAddress. No contact store is used.
//
// Documented: https://developer.apple.com/documentation/contacts
// What the documentation leaves open is black-box observation; the test passes unchanged on macOS 26.7.3 with the en_US
// locale.
//
// Build: clang -fobjc-arc -framework Foundation -framework Contacts contacts_contact.m
#import <Contacts/Contacts.h>
#include <stdio.h>
#include <unistd.h>

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); } } while (0)
#define RAISES(...) do { BOOL raised = NO; @try { __VA_ARGS__; } @catch (NSException *e) { raised = YES; } \
	if (!raised) { failures++; printf("FAIL line %d: %s raised nothing\n", __LINE__, #__VA_ARGS__); } } while (0)

static CNMutableContact *make(NSDictionary *values)
{
	CNMutableContact *contact = [CNMutableContact new];
	[contact setValuesForKeysWithDictionary:values];
	return contact;
}

static NSString *name(NSDictionary *values)
{
	return [CNContactFormatter stringFromContact:make(values) style:CNContactFormatterStyleFullName];
}

static NSString *phonetic(NSDictionary *values)
{
	return [CNContactFormatter stringFromContact:make(values) style:CNContactFormatterStylePhoneticFullName];
}

static id roundTrip(id object, Class cls)
{
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:NULL];
	return data ? [NSKeyedUnarchiver unarchivedObjectOfClass:cls fromData:data error:NULL] : nil;
}

static void testValues(void)
{
	CNContactRelation *relation = [CNContactRelation contactRelationWithName:@"Ann"];
	CHECK([relation.name isEqual:@"Ann"] && [relation isEqual:[[CNContactRelation alloc] initWithName:@"Ann"]] && [relation copy] == relation);
	CHECK([roundTrip(relation, CNContactRelation.class) isEqual:relation]);

	CNSocialProfile *profile = [[CNSocialProfile alloc] initWithUrlString:@"u" username:@"n" userIdentifier:@"i" service:@"s"];
	CHECK([profile isEqual:[[CNSocialProfile alloc] initWithUrlString:@"u" username:@"n" userIdentifier:@"i" service:@"s"]]);
	CHECK(![profile isEqual:[[CNSocialProfile alloc] initWithUrlString:@"u" username:@"n" userIdentifier:@"j" service:@"s"]]);
	CHECK([roundTrip(profile, CNSocialProfile.class) isEqual:profile]);
	CHECK([[CNSocialProfile alloc] initWithUrlString:nil username:nil userIdentifier:nil service:nil].username == nil);
	CHECK([CNSocialProfile localizedStringForKey:CNSocialProfileUsernameKey].length != 0);
	CHECK([[CNSocialProfile localizedStringForKey:@"x"] isEqual:@"x"]);
	CHECK([CNSocialProfile localizedStringForService:CNSocialProfileServiceSinaWeibo].length != 0);

	CNInstantMessageAddress *address = [[CNInstantMessageAddress alloc] initWithUsername:@"a" service:@"s"];
	CHECK([address isEqual:[[CNInstantMessageAddress alloc] initWithUsername:@"a" service:@"s"]]);
	CHECK([roundTrip(address, CNInstantMessageAddress.class) isEqual:address] && [[CNInstantMessageAddress new].username isEqual:@""]);
	NSString *none = nil;
	CHECK([[[CNInstantMessageAddress alloc] initWithUsername:none service:none].service isEqual:@""]);
	CHECK([CNInstantMessageAddress localizedStringForKey:CNInstantMessageAddressUsernameKey].length != 0);
	CHECK([CNInstantMessageAddress localizedStringForService:CNInstantMessageServiceGoogleTalk].length != 0);
}

static void testContact(void)
{
	CNContact *empty = [CNContact new];
	CHECK(empty.identifier.length == 45 && [empty.identifier hasSuffix:@":ABPerson"] && ![empty.identifier isEqual:[CNContact new].identifier]);
	CHECK([empty.givenName isEqual:@""] && [empty.note isEqual:@""] && [empty.phoneNumbers isEqual:@[]] && empty.birthday == nil);
	CHECK(empty.contactType == CNContactTypePerson && empty.imageData == nil && !empty.imageDataAvailable);
	CHECK([empty isKeyAvailable:CNContactIdentifierKey] && [empty isKeyAvailable:CNContactNoteKey] && ![empty isKeyAvailable:@"nothing"]);
	CHECK([empty areKeysAvailable:@[CNContactGivenNameKey, [CNContactFormatter descriptorForRequiredKeysForStyle:CNContactFormatterStyleFullName], [CNContact descriptorForAllComparatorKeys]]]);
	NSString *title = [CNContact localizedStringForKey:CNContactGivenNameKey];
	CHECK(title.length != 0 && ![title isEqual:CNContactGivenNameKey]);
	CHECK([CNContact localizedStringForKey:@"nothing"] == nil);
	CHECK([CNContactGivenNameKey conformsToProtocol:@protocol(CNKeyDescriptor)]);
	CHECK(![empty isUnifiedWithContactWithIdentifier:empty.identifier]);

	CNMutableContact *contact = make(@{@"givenName": @"Ann", @"familyName": @"Lee"});
	contact.phoneNumbers = @[[CNLabeledValue labeledValueWithLabel:CNLabelHome value:[CNPhoneNumber phoneNumberWithStringValue:@"+1 555 0100"]]];
	CNContact *copy = [contact copy];
	CHECK(![copy isKindOfClass:CNMutableContact.class] && [copy isEqual:contact] && [contact isEqual:copy] && copy.hash == contact.hash && [copy copy] == copy);
	CNMutableContact *changed = [copy mutableCopy];
	CHECK([changed isEqual:copy] && [changed.identifier isEqual:contact.identifier]);
	changed.givenName = @"Bob";
	CHECK(![changed isEqual:copy] && [copy.givenName isEqual:@"Ann"] && [contact.givenName isEqual:@"Ann"]);
	CHECK(![make(@{@"givenName": @"Ann"}) isEqual:make(@{@"givenName": @"Ann"})]);

	changed.givenName = @"";
	CNContact *cleared = [changed copy];
	[changed setValue:nil forKey:@"givenName"];
	CHECK([changed isEqual:cleared] && [changed.givenName isEqual:@""]);
	NSMutableString *text = [@"Ann" mutableCopy];
	changed.givenName = text;
	[text appendString:@"X"];
	CHECK([changed.givenName isEqual:@"Ann"]);

	RAISES([changed setValue:@5 forKey:@"givenName"]);
	RAISES(changed.phoneNumbers = (id)@"x");
	RAISES(changed.phoneNumbers = (id)@[@"x"]);
	RAISES(changed.phoneNumbers = (id)@[[CNLabeledValue labeledValueWithLabel:nil value:@"text"]]);
	CHECK([changed.givenName isEqual:@"Ann"] && [changed.phoneNumbers isEqual:contact.phoneNumbers]);

	contact.contactType = CNContactTypeOrganization;
	NSDateComponents *day = [NSDateComponents new];
	day.day = 3;
	contact.birthday = day;
	day.day = 4;
	contact.birthday.day = 5;
	CHECK(contact.birthday.day == 3);
	contact.imageData = [NSData dataWithBytes:"abc" length:3];
	CHECK(contact.imageDataAvailable && contact.thumbnailImageData == nil);
	contact.socialProfiles = @[[CNLabeledValue labeledValueWithLabel:nil value:[[CNSocialProfile alloc] initWithUrlString:nil username:@"n" userIdentifier:nil service:@"s"]]];
	contact.contactRelations = @[[CNLabeledValue labeledValueWithLabel:nil value:[CNContactRelation contactRelationWithName:@"Bea"]]];
	contact.instantMessageAddresses = @[[CNLabeledValue labeledValueWithLabel:nil value:[[CNInstantMessageAddress alloc] initWithUsername:@"a" service:@"s"]]];
	CNContact *decoded = roundTrip(contact, CNContact.class);
	CHECK([decoded isEqual:contact] && [decoded isKindOfClass:CNMutableContact.class] && decoded.contactType == CNContactTypeOrganization && decoded.birthday.day == 3);
	contact.imageData = nil;
	CHECK(!contact.imageDataAvailable);
}

static void testFormatter(void)
{
	CHECK(name(@{}) == nil && name(@{@"departmentName": @"Sales"}) == nil && phonetic(@{@"givenName": @"Ann"}) == nil);
	NSDictionary *full = @{@"namePrefix": @"Dr.", @"givenName": @"Ann", @"middleName": @"Bea", @"familyName": @"Lee", @"nameSuffix": @"Jr."};
	CHECK([name(full) isEqual:@"Dr. Ann Bea Lee Jr."]);
	CHECK([name(@{@"nickname": @"Annie", @"organizationName": @"Acme"}) isEqual:@"Annie"]);
	CHECK([name(@{@"givenName": @"Ann", @"nickname": @"Annie"}) isEqual:@"Ann"] && [name(@{@"organizationName": @"Acme"}) isEqual:@"Acme"]);
	CHECK([name(@{@"givenName": @"Ann", @"organizationName": @"Acme", @"contactType": @1}) isEqual:@"Acme"]);
	CHECK([name(@{@"givenName": @"Ann", @"contactType": @1}) isEqual:@"Ann"]);
	CHECK([name(@{@"givenName": @" Ann "}) isEqual:@" Ann "] && name(@{@"givenName": @"   ", @"organizationName": @"Acme"}) == nil);

	CHECK([name(@{@"givenName": @"小明", @"familyName": @"王"}) isEqual:@"王小明"] && [name(@{@"givenName": @"민준", @"familyName": @"김"}) isEqual:@"김민준"]);
	CHECK([name(@{@"namePrefix": @"Dr.", @"givenName": @"小明", @"familyName": @"王", @"nameSuffix": @"Jr."}) isEqual:@"Dr.王小明Jr."]);
	CHECK([name(@{@"givenName": @"タロウ", @"familyName": @"ヤマダ"}) isEqual:@"ヤマダ・タロウ"]);
	CHECK([name(@{@"givenName": @"Ann", @"familyName": @"王"}) isEqual:@"Ann 王"]);
	CHECK([phonetic(@{@"givenName": @"太郎", @"familyName": @"山田", @"phoneticGivenName": @"たろう", @"phoneticFamilyName": @"やまだ"}) isEqual:@"やまだ たろう"]);
	CHECK([phonetic(@{@"phoneticGivenName": @"an", @"phoneticMiddleName": @"be", @"phoneticFamilyName": @"li"}) isEqual:@"an be li"]);
	CHECK([phonetic(@{@"organizationName": @"Acme", @"phoneticOrganizationName": @"ak"}) isEqual:@"ak"]);
	CNContact *chinese = make(@{@"givenName": @"小明", @"familyName": @"王"}), *english = make(full);
	CHECK([CNContactFormatter nameOrderForContact:chinese] == CNContactDisplayNameOrderFamilyNameFirst && [[CNContactFormatter delimiterForContact:chinese] isEqual:@""]);
	CHECK([CNContactFormatter nameOrderForContact:english] == CNContactDisplayNameOrderGivenNameFirst && [[CNContactFormatter delimiterForContact:english] isEqual:@" "]);
	// Apple documents an empty string for nil and without a name; macOS 26.7.3 gives a space.
	CNContact *none = nil;
	CHECK([[CNContactFormatter delimiterForContact:none] isEqual:@" "]);
	CHECK([[CNContactFormatter delimiterForContact:make(@{})] isEqual:@" "]);
	CHECK([[CNContactFormatter delimiterForContact:make(@{@"organizationName": @"Shop"})] isEqual:@" "]);
	CHECK([[CNContactFormatter delimiterForContact:make(@{@"middleName": @"Bea"})] isEqual:@" "]);

	NSAttributedString *text = [CNContactFormatter attributedStringFromContact:english style:CNContactFormatterStyleFullName defaultAttributes:@{@"x": @1}];
	CHECK([[text attributesAtIndex:0 effectiveRange:NULL] isEqual:@{@"x": @1, CNContactPropertyAttribute: CNContactNamePrefixKey}]);
	CHECK([[text attributesAtIndex:3 effectiveRange:NULL] isEqual:@{@"x": @1}] && [[text attributesAtIndex:4 effectiveRange:NULL][CNContactPropertyAttribute] isEqual:CNContactGivenNameKey]);
	CNContactFormatter *formatter = [CNContactFormatter new];
	CHECK([[formatter stringForObjectValue:english] isEqual:@"Dr. Ann Bea Lee Jr."] && [formatter stringForObjectValue:@"x"] == nil);
	formatter.style = CNContactFormatterStylePhoneticFullName;
	CHECK([formatter stringFromContact:english] == nil && [(CNContactFormatter *)roundTrip(formatter, CNContactFormatter.class) style] == CNContactFormatterStylePhoneticFullName);
}

static NSString *sorted(NSArray *contacts, CNContactSortOrder order)
{
	NSMutableArray *names = [NSMutableArray new];
	for (CNContact *contact in [contacts sortedArrayUsingComparator:[CNContact comparatorForNameSortOrder:order]])
		[names addObject:[CNContactFormatter stringFromContact:contact style:CNContactFormatterStyleFullName] ?: @"-"];
	return [names componentsJoinedByString:@", "];
}

static void testOrder(void)
{
	NSArray *contacts = @[make(@{@"givenName": @"ann", @"familyName": @"Zed"}), make(@{@"givenName": @"Bob", @"familyName": @"abel"}), make(@{}),
		make(@{@"organizationName": @"Mid"}), make(@{@"nickname": @"Nick"}), make(@{@"givenName": @"Cy"}), make(@{@"familyName": @"Dow"}),
		make(@{@"givenName": @"Al", @"familyName": @"Abel"}), make(@{@"givenName": @"Zoe", @"familyName": @"Aaa", @"organizationName": @"Bbb", @"contactType": @1}),
		make(@{@"givenName": @"Eve", @"familyName": @"10"}), make(@{@"givenName": @"Eva", @"familyName": @"9"}),
		make(@{@"givenName": @"Q", @"familyName": @"Zzz", @"phoneticFamilyName": @"aab"})];
	NSString *family = @"Eva 9, Eve 10, Q Zzz, Al Abel, Bob abel, Bbb, Cy, Dow, Mid, Nick, ann Zed, -";
	CHECK([sorted(contacts, CNContactSortOrderFamilyName) isEqual:family] && [sorted(contacts, CNContactSortOrderNone) isEqual:family]);
	CHECK([sorted(contacts, CNContactSortOrderGivenName) isEqual:@"Al Abel, ann Zed, Bbb, Bob abel, Cy, Dow, Eva 9, Eve 10, Mid, Nick, Q Zzz, -"]);
	contacts = @[make(@{@"nickname": @"Bn", @"organizationName": @"Ax"}), make(@{@"givenName": @"Cg", @"contactType": @1}), make(@{@"givenName": @"Zo", @"familyName": @"de la Cruz"}),
		make(@{@"givenName": @"Ad", @"familyName": @"De La Cruz"}), make(@{@"familyName": @"De La Cruz"}), make(@{@"organizationName": @"Zz", @"phoneticOrganizationName": @"Ba"}), make(@{@"organizationName": @"Bb"})];
	CHECK([sorted(contacts, CNContactSortOrderFamilyName) isEqual:@"Zz, Bb, Bn, Cg, De La Cruz, Ad De La Cruz, Zo de la Cruz"]);
}

static BOOL onDarling(void)
{
	return access("/Volumes/SystemRoot", F_OK) == 0;
}

// Writes what an archive of a contact has, with the values it is given.
@interface Impostor : NSObject <NSSecureCoding>
@property NSDictionary *values;
@end

@implementation Impostor
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithCoder:(NSCoder *)coder { return nil; }
- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:@"id" forKey:@"_identifier"];
	[coder encodeObject:self.values forKey:@"_values"];
}
@end

static CNContact *unarchived(NSDictionary *values)
{
	Impostor *impostor = [Impostor new];
	impostor.values = values;
	NSKeyedArchiver *archiver = [[NSKeyedArchiver alloc] initRequiringSecureCoding:YES];
	[archiver setClassName:@"CNContact" forClass:[Impostor class]];
	[archiver encodeObject:impostor forKey:NSKeyedArchiveRootObjectKey];
	[archiver finishEncoding];
	return [NSKeyedUnarchiver unarchivedObjectOfClass:[CNContact class] fromData:archiver.encodedData error:NULL];
}

// Darling's own archive: a wrong value makes the whole contact unreadable.
static void testArchive(void)
{
	CHECK([unarchived(@{@"givenName": @"Ann"}).givenName isEqual:@"Ann"]);
	CHECK(unarchived((id)@"text") == nil);
	CHECK(unarchived(@{@"givenName": @5}) == nil && unarchived(@{@"phoneNumbers": @[@"1"]}) == nil && unarchived(@{@"unknown": @"x"}) == nil);
}

int main(void)
{
	@autoreleasepool {
		testValues();
		testContact();
		testFormatter();
		testOrder();
		if (onDarling())
			testArchive();
	}
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
