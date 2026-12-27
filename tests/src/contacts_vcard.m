// CNContactVCardSerialization. No contact store is used.
//
// Documented: https://developer.apple.com/documentation/contacts/cncontactvcardserialization
// The format is vCard 3.0, RFC 2426. What the documentation leaves open is black-box observation; the test passes unchanged on
// macOS 26.7.3.
//
// Build: clang -fobjc-arc -framework Foundation -framework Contacts contacts_vcard.m
#import <Contacts/Contacts.h>
#include <stdio.h>
#include <unistd.h>

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); } } while (0)

static BOOL onDarling(void) { return access("/Volumes/SystemRoot", F_OK) == 0; }

static CNMutableContact *ann(void)
{
	CNMutableContact *contact = [CNMutableContact new];
	contact.givenName = @"Ann";
	contact.familyName = @"Lee";
	return contact;
}

static CNLabeledValue *labeled(NSString *label, id value) { return [CNLabeledValue labeledValueWithLabel:label value:value]; }
static CNLabeledValue *phone(NSString *label, NSString *number) { return labeled(label, [CNPhoneNumber phoneNumberWithStringValue:number]); }

static NSDateComponents *date(NSInteger year, NSInteger month, NSInteger day)
{
	NSDateComponents *components = [NSDateComponents new];
	if (year != 0)
		components.year = year;
	components.month = month;
	components.day = day;
	return components;
}

// The lines of the card between VERSION and END, without PRODID, with | for the line ends.
static NSString *written(CNContact *contact)
{
	NSData *data = [CNContactVCardSerialization dataWithContacts:@[contact] error:NULL];
	NSString *text = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
	NSMutableArray *lines = [[text componentsSeparatedByString:@"\r\n"] mutableCopy];
	if (lines.count < 5 || ![lines[0] isEqual:@"BEGIN:VCARD"] || ![lines[1] isEqual:@"VERSION:3.0"] || ![lines[2] hasPrefix:@"PRODID:"] || ![lines[lines.count - 2] isEqual:@"END:VCARD"])
		return text;
	return [[lines subarrayWithRange:NSMakeRange(3, lines.count - 5)] componentsJoinedByString:@"|"];
}

#define WRITES(contact, expected) do { NSString *text = written(contact); if (![text isEqual:expected]) { failures++; printf("FAIL line %d: %s\n", __LINE__, text.UTF8String); } } while (0)

static NSArray<CNContact *> *contacts(NSString *text)
{
	return [CNContactVCardSerialization contactsWithData:[text dataUsingEncoding:NSUTF8StringEncoding] error:NULL];
}

// | stands for the line ends.
static CNContact *contact(NSString *lines)
{
	NSString *body = [lines stringByReplacingOccurrencesOfString:@"|" withString:@"\r\n"];
	NSArray *found = contacts([NSString stringWithFormat:@"BEGIN:VCARD\r\nVERSION:3.0\r\nN:Lee;Ann;;;\r\n%@\r\nEND:VCARD\r\n", body]);
	return found.count == 1 ? found[0] : nil;
}

static NSString *list(NSArray<CNLabeledValue *> *values)
{
	NSMutableArray *parts = [NSMutableArray array];
	for (CNLabeledValue *value in values)
	{
		id object = value.value;
		if ([object isKindOfClass:CNPhoneNumber.class])
			object = [object stringValue];
		else if ([object isKindOfClass:CNInstantMessageAddress.class])
			object = [NSString stringWithFormat:@"%@/%@", [object service], [object username]];
		[parts addObject:[NSString stringWithFormat:@"%@=%@", value.label ?: @"", object]];
	}
	return [parts componentsJoinedByString:@" "];
}

static void testWriting(void)
{
	CNMutableContact *c = ann();
	WRITES(c, @"N:Lee;Ann;;;|FN:Ann Lee");
	c.namePrefix = @"Dr."; c.middleName = @"Q"; c.nameSuffix = @"Jr."; c.previousFamilyName = @"Old"; c.nickname = @"Nick";
	c.organizationName = @"Acme, Inc; Co"; c.departmentName = @"R&D"; c.jobTitle = @"a\r\nb\nc\\d:e";
	WRITES(c, @"N:Lee;Ann;Q;Dr.;Jr.|FN:Dr. Ann Q Lee Jr.|NICKNAME:Nick|X-MAIDENNAME:Old|ORG:Acme\\, Inc\\; Co;R&D|TITLE:a\\nb\\nc\\\\d:e");
	// Neither the note nor the picture is written.
	c = ann(); c.note = @"note"; c.imageData = [@"picture" dataUsingEncoding:NSUTF8StringEncoding];
	WRITES(c, @"N:Lee;Ann;;;|FN:Ann Lee");
	c = [CNMutableContact new]; c.organizationName = @"Acme";
	WRITES(c, @"N:;;;;|ORG:Acme;");
	c.contactType = CNContactTypeOrganization;
	WRITES(c, @"N:;;;;|FN:Acme|ORG:Acme;|X-ABShowAs:COMPANY");
	c = ann(); c.contactType = CNContactTypeOrganization;
	WRITES(c, @"N:Lee;Ann;;;|X-ABShowAs:COMPANY");

	c = ann();
	c.phoneNumbers = @[phone(CNLabelHome, @"1"), phone(CNLabelPhoneNumberMobile, @"2;3"), phone(CNLabelPhoneNumberWorkFax, @"4"), phone(nil, @"5"), phone(@"A;b", @"6"), phone(CNLabelHome, @"")];
	c.emailAddresses = @[labeled(CNLabelWork, @"a@b"), labeled(CNLabelOther, @"c@d")];
	c.urlAddresses = @[labeled(CNLabelURLAddressHomePage, @"http://a/;b"), labeled(nil, @"http://c")];
	WRITES(c, @"N:Lee;Ann;;;|FN:Ann Lee|EMAIL;type=INTERNET;type=WORK;type=pref:a@b|item1.EMAIL;type=INTERNET:c@d|item1.X-ABLabel:_$!<Other>!$_"
		@"|TEL;type=HOME;type=VOICE;type=pref:1|TEL;type=CELL;type=VOICE:2\\;3|TEL;type=WORK;type=FAX:4|TEL:5|item2.TEL:6|item2.X-ABLabel:A\\;b"
		@"|item3.URL;type=pref:http://a/\\;b|item3.X-ABLabel:_$!<HomePage>!$_|URL:http://c");

	c = ann();
	CNMutablePostalAddress *address = [CNMutablePostalAddress new];
	address.street = @"1 Main St\nFloor 2"; address.city = @"Rome"; address.ISOCountryCode = @"it";
	c.postalAddresses = @[labeled(CNLabelHome, address)];
	c.birthday = date(0, 2, 3);
	c.dates = @[labeled(CNLabelDateAnniversary, date(2001, 2, 3)), labeled(nil, date(0, 4, 5))];
	c.contactRelations = @[labeled(CNLabelContactRelationSpouse, [CNContactRelation contactRelationWithName:@"Bob"])];
	c.instantMessageAddresses = @[labeled(CNLabelHome, [[CNInstantMessageAddress alloc] initWithUsername:@"a b" service:CNInstantMessageServiceJabber]),
		labeled(CNLabelWork, [[CNInstantMessageAddress alloc] initWithUsername:@"s" service:CNInstantMessageServiceSkype])];
	c.socialProfiles = @[labeled(CNLabelHome, [[CNSocialProfile alloc] initWithUrlString:nil username:@"ann" userIdentifier:nil service:CNSocialProfileServiceTwitter])];
	WRITES(c, @"N:Lee;Ann;;;|FN:Ann Lee|item1.ADR;type=HOME;type=pref:;;1 Main St\\nFloor 2;Rome;;;|item1.X-ABADR:it|X-SOCIALPROFILE;type=twitter:x-apple:ann"
		@"|BDAY;X-APPLE-OMIT-YEAR=1604:1604-02-03|X-JABBER;type=HOME;type=pref:a b|IMPP;X-SERVICE-TYPE=Jabber;type=HOME;type=pref:xmpp:a%20b"
		@"|IMPP;X-SERVICE-TYPE=Skype;type=WORK:skype:s|item2.X-ABDATE;type=pref:2001-02-03|item2.X-ABLabel:_$!<Anniversary>!$_|X-ABDATE;X-APPLE-OMIT-YEAR=1604:1604-04-05"
		@"|item3.X-ABRELATEDNAMES;type=pref:Bob|item3.X-ABLabel:_$!<Spouse>!$_");
	CHECK([CNContactVCardSerialization dataWithContacts:@[] error:NULL].length == 0);
	c = ann(); c.jobTitle = [@"" stringByPaddingToLength:200 withString:@"abcdefghi " startingAtIndex:0]; // not folded
	WRITES(c, [@"N:Lee;Ann;;;|FN:Ann Lee|TITLE:" stringByAppendingString:c.jobTitle]);
	CHECK([[CNContactVCardSerialization descriptorForRequiredKeys] conformsToProtocol:@protocol(CNKeyDescriptor)]);
}

static void testReading(void)
{
	CNContact *c = contact(@"FN:Other|NICKNAME:Nick|ORG:Acme\\, Inc\\; Co;R&D;Third|TITLE:one| two|NOTE:a\\nb|X-MAIDENNAME:Old|X-ABShowAs:COMPANY|broken line|X-FOO:bar");
	CHECK([c.givenName isEqual:@"Ann"] && [c.familyName isEqual:@"Lee"] && [c.nickname isEqual:@"Nick"] && [c.previousFamilyName isEqual:@"Old"]);
	CHECK([c.organizationName isEqual:@"Acme, Inc; Co"] && [c.departmentName isEqual:@"R&D"] && c.contactType == CNContactTypeOrganization);
	CHECK([c.jobTitle isEqual:@"onetwo"] && [c.note isEqual:@"a\nb"] && ![c isKindOfClass:CNMutableContact.class]);

	c = contact(@"TEL;TYPE=CELL:1|TEL;type=IPHONE;type=CELL;type=VOICE:2|TEL;TYPE=HOME,FAX:3|TEL;type=FAX:4|TEL:5|item1.TEL:6|item1.X-ABLabel:my own|TEL;type=OTHER;type=pref:7|TEL;type=foo:8|TEL;type=HOME;type=WORK:9|TEL:");
	CHECK([list(c.phoneNumbers) isEqual:@"_$!<Other>!$_=7 _$!<Mobile>!$_=1 iPhone=2 _$!<HomeFAX>!$_=3 _$!<WorkFAX>!$_=4 =5 my own=6 foo=8 _$!<Home>!$_=9"]);
	c = contact(@"EMAIL;type=INTERNET;type=HOME:a@b|EMAIL:c@d|URL;type=WORK:http\\://x|URL:http://h");
	CHECK([list(c.emailAddresses) isEqual:@"_$!<Home>!$_=a@b =c@d"] && [list(c.urlAddresses) isEqual:@"_$!<Work>!$_=http://x _$!<HomePage>!$_=http://h"]);
	c = contact(@"X-JABBER;type=HOME:j|IMPP;X-SERVICE-TYPE=Jabber;type=HOME:xmpp:j|IMPP:aim:k|IMPP;X-SERVICE-TYPE=jabber:xmpp:a%20b|IMPP:x-apple:l");
	CHECK([list(c.instantMessageAddresses) isEqual:@"_$!<Home>!$_=Jabber/j =AIM/k =Jabber/a b =/l"]);

	c = contact(@"item1.ADR;type=HOME;type=pref:box;ext;1 Main St\\nFloor 2;Town;CA;123;USA|item1.X-ABADR:us|ADR:;;x");
	CNPostalAddress *address = c.postalAddresses.firstObject.value;
	CHECK(c.postalAddresses.count == 2 && [address.street isEqual:@"box\n1 Main St\nFloor 2\next"] && [address.city isEqual:@"Town"] && [address.ISOCountryCode isEqual:@"us"]);
	for (NSString *line in @[@"BDAY:1980-02-03", @"BDAY:19800203", @"BDAY:1980-02-03T10:11:12Z", @"BDAY;value=date:1980-02-03"])
	{
		NSDateComponents *day = contact(line).birthday;
		CHECK(day.year == 1980 && day.month == 2 && day.day == 3 && [day.calendar.calendarIdentifier isEqual:NSCalendarIdentifierGregorian]);
	}
	for (NSString *line in @[@"BDAY;X-APPLE-OMIT-YEAR=1604:1604-02-03", @"BDAY:--0203"])
		CHECK(contact(line).birthday.year == NSDateComponentUndefined && contact(line).birthday.day == 3);
	CHECK(contact(@"BDAY:hello") != nil && contact(@"BDAY:hello").birthday == nil);
	c = contact(@"item1.X-ABDATE;type=pref:2001-02-03|item1.X-ABLabel:_$!<Anniversary>!$_|item2.X-ABRELATEDNAMES:Bob|item2.X-ABLabel:rival");
	CHECK([c.dates.firstObject.label isEqual:CNLabelDateAnniversary] && c.dates.firstObject.value.year == 2001);
	CHECK([c.contactRelations.firstObject.label isEqual:@"rival"] && [c.contactRelations.firstObject.value.name isEqual:@"Bob"]);
	c = contact(@"X-SOCIALPROFILE;type=twitter;x-user=ann:http://twitter.com/ann|X-SOCIALPROFILE;type=Own:x-apple:bea");
	CHECK(c.socialProfiles.count == 2 && [c.socialProfiles[0].value.service isEqual:@"Twitter"] && [c.socialProfiles[0].value.username isEqual:@"ann"]);
	CHECK([c.socialProfiles[1].value.username isEqual:@"bea"] && c.socialProfiles[1].value.urlString == nil);
	CHECK(contact(@"PHOTO;ENCODING=b;TYPE=PNG:iVBORw0KGgoBAgMEBQYHCA==").imageData.length == 16 && contact(@"PHOTO;BASE64:|  iVBORw0KGgoB|  AgMEBQYHCA==|").imageData.length == 16);
	CHECK(contact(@"PHOTO;ENCODING=b:%%%").imageData == nil);
}

static void testCards(void)
{
	NSString *card = @"BEGIN:VCARD\r\nVERSION:3.0\r\nN:A;B\r\nEND:VCARD\r\n";
	CHECK(contacts([card stringByAppendingString:card]).count == 2);
	CHECK(contacts([NSString stringWithFormat:@"\r\n%@\r\n\r\n%@", card, card]).count == 2);
	CHECK(contacts([NSString stringWithFormat:@"%@junk\r\n%@", card, card]).count == 1);
	CHECK(contacts([@"junk\r\n" stringByAppendingString:card]).count == 0);
	CHECK(contacts([card stringByAppendingString:@"BEGIN:VCARD\r\nN:C;D\r\n"]).count == 1);
	NSError *error = nil;
	NSArray *none = [CNContactVCardSerialization contactsWithData:[@"rubbish" dataUsingEncoding:NSUTF8StringEncoding] error:&error];
	CHECK(none != nil && none.count == 0 && error == nil);
	CHECK(contacts(@"").count == 0 && contacts(@"BEGIN:VCARD\r\nVERSION:3.0\r\nEND:VCARD\r\n").count == 0);
	CHECK([contacts(@"begin:vcard\nversion:3.0\nn:Lee;Ann\ntel;type=cell:5\nend:vcard").firstObject.givenName isEqual:@"Ann"]);
	CHECK([contacts(@"BEGIN:VCARD\r\nFN:Ann Middle Lee\r\nEND:VCARD\r\n").firstObject.middleName isEqual:@"Middle"]);
	CNContact *c = contacts(@"BEGIN:VCARD\r\nFN:Acme\r\nORG:Acme\r\nEND:VCARD\r\n").firstObject;
	CHECK(c.contactType == CNContactTypeOrganization && c.givenName.length == 0);
	c = contacts(@"BEGIN:VCARD\r\nVERSION:2.1\r\nN;CHARSET=UTF-8;ENCODING=QUOTED-PRINTABLE:L=C3=A9e;Ann\r\nTEL;HOME;VOICE:1\r\nNOTE;ENCODING=QUOTED-PRINTABLE:one=0D=0Atwo=\r\nthree\r\nEND:VCARD\r\n").firstObject;
	CHECK([c.familyName isEqual:@"L\u00e9e"] && [c.note isEqual:@"one\ntwothree"] && [list(c.phoneNumbers) isEqual:@"_$!<Home>!$_=1"]);
	NSData *wide = [[NSString stringWithFormat:@"BEGIN:VCARD\r\nN:\u4e2d;Ann\r\nEND:VCARD\r\n"] dataUsingEncoding:NSUTF16StringEncoding];
	CHECK([[[CNContactVCardSerialization contactsWithData:wide error:NULL].firstObject familyName] isEqual:@"\u4e2d"]);

	CNMutableContact *source = ann();
	source.phoneNumbers = @[phone(CNLabelWork, @"+1 555 0100"), phone(@"own", @"2")];
	source.birthday = date(1980, 2, 3);
	CNContact *copy = [CNContactVCardSerialization contactsWithData:[CNContactVCardSerialization dataWithContacts:@[source] error:NULL] error:NULL].firstObject;
	CHECK([copy.givenName isEqual:@"Ann"] && [list(copy.phoneNumbers) isEqual:list(source.phoneNumbers)] && copy.birthday.year == 1980 && ![copy.identifier isEqual:source.identifier]);
}

// Every value comes back, also with characters that separate things in a vCard.
static void testRoundTrip(void)
{
	NSString *odd = @"a;b:c,d\\e\nf";
	CNMutableContact *source = [CNMutableContact new];
	source.middleName = odd; source.organizationName = odd; source.departmentName = @"x;y"; source.jobTitle = odd;
	source.phoneNumbers = @[phone(@"l;m:n", odd)];
	source.emailAddresses = @[labeled(nil, odd)];
	source.contactRelations = @[labeled(@"r", [CNContactRelation contactRelationWithName:odd])];
	source.instantMessageAddresses = @[labeled(CNLabelHome, [[CNInstantMessageAddress alloc] initWithUsername:odd service:@"Own"])];
	CNMutablePostalAddress *address = [CNMutablePostalAddress new];
	address.street = odd; address.city = odd; address.subLocality = odd; address.ISOCountryCode = @"it";
	source.postalAddresses = @[labeled(CNLabelWork, address)];
	CNContact *copy = contacts([[NSString alloc] initWithData:[CNContactVCardSerialization dataWithContacts:@[source] error:NULL] encoding:NSUTF8StringEncoding]).firstObject;
	CHECK([copy.middleName isEqual:odd] && copy.givenName.length == 0 && copy.familyName.length == 0);
	CHECK([copy.organizationName isEqual:odd] && [copy.departmentName isEqual:@"x;y"] && [copy.jobTitle isEqual:odd]);
	CHECK([list(copy.phoneNumbers) isEqual:list(source.phoneNumbers)] && [list(copy.emailAddresses) isEqual:list(source.emailAddresses)]);
	CHECK([copy.contactRelations.firstObject.value.name isEqual:odd]);
	if (onDarling()) // macOS 26.7.3 changes this address
		CHECK([list(copy.instantMessageAddresses) isEqual:list(source.instantMessageAddresses)]);
	else
		printf("message address: %s\n", list(copy.instantMessageAddresses).UTF8String);
	CHECK([copy.postalAddresses.firstObject.value isEqual:address]);
}

// What only Darling promises.
static void testDarling(void)
{
	// Text in a parameter cannot start a line or a card.
	CNMutableContact *source = ann();
	source.socialProfiles = @[labeled(nil, [[CNSocialProfile alloc] initWithUrlString:nil username:@"u" userIdentifier:nil service:@"x:y,z\r\nEND:VCARD\r\nBEGIN:VCARD\r\nNOTE:n"])];
	source.instantMessageAddresses = @[labeled(nil, [[CNInstantMessageAddress alloc] initWithUsername:@"u" service:@"a;b:c"])];
	NSArray *found = contacts([[NSString alloc] initWithData:[CNContactVCardSerialization dataWithContacts:@[source] error:NULL] encoding:NSUTF8StringEncoding]);
	CNSocialProfile *profile = [[found.firstObject socialProfiles].firstObject value];
	CHECK(found.count == 1 && [found[0] note].length == 0 && [profile.service isEqual:@"x:y,zEND:VCARDBEGIN:VCARDNOTE:n"]);
	CHECK([list([found.firstObject instantMessageAddresses]) isEqual:@"=a;b:c/u"]);
	// macOS 26.7.3 loses the user name of a profile with a URL.
	CNMutableContact *both = ann();
	both.socialProfiles = @[labeled(nil, [[CNSocialProfile alloc] initWithUrlString:@"https://example.com/7" username:@"ann" userIdentifier:nil service:CNSocialProfileServiceFlickr])];
	CNContact *read = contacts([[NSString alloc] initWithData:[CNContactVCardSerialization dataWithContacts:@[both] error:NULL] encoding:NSUTF8StringEncoding]).firstObject;
	CHECK([read.socialProfiles.firstObject.value.urlString isEqual:@"https://example.com/7"] && [read.socialProfiles.firstObject.value.username isEqual:@"ann"]);
	CHECK(contact(@"BDAY:1980-13-01").birthday == nil);
	CHECK([contact(@"TITLE:about quoted-printable =|NOTE:n").note isEqual:@"n"]);

	// Big input takes time in proportion to its size.
	NSDate *start = [NSDate date];
	NSString *zeros = [@"" stringByPaddingToLength:4 << 20 withString:@"AAAA" startingAtIndex:0];
	CHECK(contact([@"PHOTO;ENCODING=b:" stringByAppendingString:zeros]).imageData.length == 3 << 20);
	CHECK(contact([@"NOTE;ENCODING=QUOTED-PRINTABLE:" stringByPaddingToLength:400000 withString:@"x=|" startingAtIndex:0]) != nil);
	CHECK(contact([@"TITLE:" stringByPaddingToLength:400000 withString:@"| x=" startingAtIndex:0]) != nil);
	CHECK(-start.timeIntervalSinceNow < 20);
}

int main(void)
{
	@autoreleasepool
	{
		testWriting();
		testReading();
		testCards();
		testRoundTrip();
		if (onDarling())
			testDarling();
		puts(failures ? "FAIL" : "PASS");
	}
	return failures != 0;
}
