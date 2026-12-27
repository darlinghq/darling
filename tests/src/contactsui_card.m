// CNContactViewController: the view that shows a contact. No contact store is used.
//
// Documented: https://developer.apple.com/documentation/contactsui/cncontactviewcontroller
// The size of the view and what the properties accept is black-box observation. The part outside testCard passes unchanged on
// macOS 26.7.3.
//
// Build: clang -fobjc-arc -framework AppKit -framework Contacts -framework ContactsUI contactsui_card.m
#import <AppKit/AppKit.h>
#import <Contacts/Contacts.h>
#import <ContactsUI/ContactsUI.h>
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
	contact.jobTitle = @"Baker";
	contact.phoneNumbers = @[[CNLabeledValue labeledValueWithLabel:CNLabelWork value:[CNPhoneNumber phoneNumberWithStringValue:@"555 0100"]]];
	NSDateComponents *day = [NSDateComponents new];
	day.day = 29; day.month = 2;
	contact.birthday = day;
	return contact;
}

static NSString *textOf(NSView *view)
{
	NSMutableString *text = [NSMutableString string];
	if ([view isKindOfClass:[NSTextField class]])
		[text appendFormat:@"%@\n", ((NSTextField *)view).stringValue];
	for (NSView *child in view.subviews)
		[text appendString:textOf(child)];
	return text;
}

static void testController(void)
{
	CHECK([[CNContactViewController descriptorForRequiredKeys] conformsToProtocol:@protocol(CNKeyDescriptor)]);
	CNContactViewController *controller = [CNContactViewController new];
	CHECK([controller isKindOfClass:[NSViewController class]] && controller.contact == nil);
	CNContact *contact = [ann() copy];
	controller.contact = contact;
	CHECK(controller.contact == contact);
	CHECK(NSEqualSizes(controller.view.frame.size, NSMakeSize(320, 480)));
	controller.contact = nil;
	CHECK(controller.contact == nil);
}

// What only Darling promises: the texts of the card.
static void testCard(void)
{
	CNContactViewController *controller = [CNContactViewController new];
	CNMutableContact *contact = ann();
	controller.contact = contact;
	contact.givenName = @"Bea";
	NSString *text = textOf(controller.view);
	CHECK([text hasPrefix:@"Ann Lee\n"] && [text containsString:@"\nBaker\n"] && [text containsString:@"\n555 0100\n"] && [text containsString:@"29"]);
	for (int year = 2000; year < 2100; year++)
		CHECK(![text containsString:[NSString stringWithFormat:@"%d", year]]);
	controller.contact = contact;
	CHECK([textOf(controller.view) hasPrefix:@"Bea Lee\n"]);
	NSMutableArray *fields = [NSMutableArray array];
	for (NSView *view in [((NSScrollView *)controller.view.subviews.firstObject).documentView subviews])
	{
		for (NSView *other in fields)
			CHECK(!NSIntersectsRect(view.frame, other.frame));
		[fields addObject:view];
	}
	CHECK(fields.count == 6);

	// The day does not depend on the time zone, and a day that only some years have is kept.
	NSDateComponents *day = [NSDateComponents new];
	day.day = 17; day.month = 5; day.year = 1980;
	for (NSString *zone in @[@"Pacific/Kiritimati", @"Pacific/Pago_Pago"])
	{
		day.timeZone = [NSTimeZone timeZoneWithName:zone];
		contact.birthday = day;
		controller.contact = contact;
		CHECK([textOf(controller.view) containsString:@"17"] && [textOf(controller.view) containsString:@"1980"]);
	}
	day = [NSDateComponents new];
	day.calendar = [NSCalendar calendarWithIdentifier:NSCalendarIdentifierHebrew];
	day.month = 2; day.day = 30;
	contact.birthday = nil;
	contact.nonGregorianBirthday = day;
	controller.contact = contact;
	CHECK([textOf(controller.view) containsString:@"30"]);
	controller.contact = [CNContact new];
	CHECK(textOf(controller.view).length != 0);
	controller.contact = nil;
	CHECK(textOf(controller.view).length == 0);

	// An address has the layout of its country; what that leaves out is not lost.
	CNMutablePostalAddress *address = [CNMutablePostalAddress new];
	address.state = @"Hessen";
	address.ISOCountryCode = @"de";
	contact.postalAddresses = @[[CNLabeledValue labeledValueWithLabel:CNLabelHome value:address]];
	controller.contact = contact;
	CHECK([textOf(controller.view) containsString:@"\nHessen\n"]);
	address.street = @"Weg 1"; address.subLocality = @"Mitte"; address.city = @"Kassel"; address.postalCode = @"34117";
	contact.postalAddresses = @[[CNLabeledValue labeledValueWithLabel:CNLabelHome value:address]];
	controller.contact = contact;
	CHECK([textOf(controller.view) containsString:@"\nWeg 1\n34117 Kassel\nMitte\nHessen\n"]);

	NSMutableArray *numbers = [NSMutableArray array];
	for (int i = 0; i < 40; i++)
		[numbers addObject:[CNLabeledValue labeledValueWithLabel:nil value:[CNPhoneNumber phoneNumberWithStringValue:@"1"]]];
	contact.phoneNumbers = numbers;
	controller.contact = contact;
	NSScrollView *scroll = controller.view.subviews.firstObject;
	CHECK(NSHeight([scroll.documentView frame]) > 480 && scroll.contentView.bounds.origin.y == 0);
}

int main(void)
{
	@autoreleasepool
	{
		[NSApplication sharedApplication];
		testController();
		if (onDarling())
			testCard();
		puts(failures ? "FAIL" : "PASS");
	}
	return failures != 0;
}
