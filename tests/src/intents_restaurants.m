// CFLAGS: -fobjc-arc -framework Foundation -framework CoreLocation -framework Intents
// Copyright (C) 2026 Darling Developers
// The restaurant, reservation and card classes of Intents, as on macOS 26.7.3 (the test passes there in a Mac Catalyst process).
#import <Foundation/Foundation.h>
#import <CoreLocation/CoreLocation.h>
#import <Intents/Intents.h>
#include <stdio.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static id coded(id object)
{
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:NULL];
	return data ? [NSKeyedUnarchiver unarchivedObjectOfClass:[object class] fromData:data error:NULL] : nil;
}

// A copy and an archive keep the state in another object.
static BOOL kept(id object)
{
	id copy = [object copy], decoded = coded(object);
	return copy != object && [object isEqual:copy] && [copy isEqual:object] && [object isEqual:decoded] && [decoded isEqual:object];
}

static INRestaurant *restaurantAt(double latitude, NSString *name)
{
	return [[INRestaurant alloc] initWithLocation:[[CLLocation alloc] initWithLatitude:latitude longitude:2] name:name vendorIdentifier:@"vendor" restaurantIdentifier:@"id"];
}

static INRestaurantGuest *guestWith(NSString *phone, NSString *email)
{
	NSPersonNameComponents *name = [NSPersonNameComponents new];
	name.givenName = @"Ann";
	name.familyName = @"Lee";
	return [[INRestaurantGuest alloc] initWithNameComponents:name phoneNumber:phone emailAddress:email];
}

static INRestaurantOffer *offerWith(NSString *title)
{
	INRestaurantOffer *offer = [INRestaurantOffer new];
	offer.offerTitleText = title;
	offer.offerDetailText = @"detail";
	offer.offerIdentifier = @"offer";
	return offer;
}

static void models(void)
{
	INRestaurant *restaurant = restaurantAt(1, @"name");
	CHECK(restaurant.location.coordinate.latitude == 1 && [restaurant.name isEqual:@"name"] && [restaurant.vendorIdentifier isEqual:@"vendor"] && [restaurant.restaurantIdentifier isEqual:@"id"]);
	CHECK(kept(restaurant) && [restaurant isEqual:restaurantAt(1, @"name")]);
	CHECK(![restaurant isEqual:restaurantAt(3, @"name")] && ![restaurant isEqual:restaurantAt(1, @"other")] && ![restaurant isEqual:@"name"]);
	INRestaurant *east = [restaurant copy];
	east.location = [[CLLocation alloc] initWithLatitude:1 longitude:3];
	CHECK(![restaurant isEqual:east] && [coded(east) location].coordinate.longitude == 3);

	INRestaurantGuest *guest = guestWith(@"1", @"a@example.com");
	CHECK([guest.phoneNumber isEqual:@"1"] && [guest.emailAddress isEqual:@"a@example.com"] && [guest.nameComponents.givenName isEqual:@"Ann"]);
	CHECK([guest.displayName isEqual:@"Ann Lee"] && [guest.personHandle.value isEqual:@""] && guest.personHandle.type == INPersonHandleTypeUnknown);
	// Its copy is the same object on macOS, another one in Darling.
	CHECK([guest isEqual:[guest copy]] && [guest isEqual:coded(guest)] && [guest isEqual:guestWith(@"1", @"a@example.com")]);
	CHECK(![guest isEqual:guestWith(@"2", @"a@example.com")] && ![guest isEqual:guestWith(@"1", nil)]);
	INRestaurantGuest *unnamed = [[INRestaurantGuest alloc] initWithNameComponents:nil phoneNumber:@"1" emailAddress:nil];
	CHECK([unnamed.displayName isEqual:@""]);

	INRestaurantGuestDisplayPreferences *preferences = [INRestaurantGuestDisplayPreferences new];
	CHECK(!preferences.nameFieldFirstNameOptional && !preferences.nameFieldLastNameOptional && preferences.nameFieldShouldBeDisplayed && preferences.emailAddressFieldShouldBeDisplayed);
	CHECK(preferences.phoneNumberFieldShouldBeDisplayed && preferences.nameEditable && preferences.emailAddressEditable && preferences.phoneNumberEditable);
	INRestaurantGuestDisplayPreferences *changed = [preferences copy];
	changed.nameEditable = NO;
	changed.nameFieldLastNameOptional = YES;
	CHECK(kept(preferences) && kept(changed) && ![preferences isEqual:changed] && ![coded(changed) nameEditable] && [coded(changed) nameFieldLastNameOptional]);

	CHECK([INRestaurantOffer new].offerTitleText == nil && kept(offerWith(@"title")) && ![offerWith(@"title") isEqual:offerWith(@"other")]);

	INDefaultCardTemplate *card = [[INDefaultCardTemplate alloc] initWithTitle:@"title"];
	CHECK([card.title isEqual:@"title"] && card.subtitle == nil && card.image == nil && [card isEqual:[[INDefaultCardTemplate alloc] initWithTitle:@"title"]]);
	INDefaultCardTemplate *full = [card copy];
	full.subtitle = @"subtitle";
	full.image = [INImage imageNamed:@"image"];
	CHECK(kept(card) && kept(full) && ![card isEqual:full] && [[coded(full) subtitle] isEqual:@"subtitle"] && [[coded(full) image] isEqual:full.image]);

	INPlayMediaIntent *play = [[INPlayMediaIntent alloc] initWithMediaItems:nil mediaContainer:[[INMediaItem alloc] initWithIdentifier:@"id" title:@"title" type:INMediaItemTypeSong artwork:nil]
		playShuffled:nil playbackRepeatMode:INPlaybackRepeatModeNone resumePlayback:nil];
	INShortcut *shortcut = [[INShortcut alloc] initWithIntent:play];
	CHECK(shortcut != nil);
	INRelevantShortcut *relevant = [[INRelevantShortcut alloc] initWithShortcut:shortcut];
	CHECK(relevant.watchTemplate == nil);
	relevant.watchTemplate = full;
	CHECK([relevant.watchTemplate isEqual:full] && [[[relevant copy] watchTemplate] isEqual:full] && [[coded(relevant) watchTemplate] isEqual:full]);
}

static INRestaurantReservationUserBooking *userBooking(NSDate *day)
{
	return [[INRestaurantReservationUserBooking alloc] initWithRestaurant:restaurantAt(1, @"name") bookingDate:day partySize:2 bookingIdentifier:@"booking"
		guest:guestWith(@"1", nil) status:INRestaurantReservationUserBookingStatusConfirmed dateStatusModified:day];
}

static void bookings(NSDate *day)
{
	INRestaurantReservationBooking *booking = [[INRestaurantReservationBooking alloc] initWithRestaurant:restaurantAt(1, @"name") bookingDate:day partySize:2 bookingIdentifier:@"booking"];
	CHECK([booking.restaurant isEqual:restaurantAt(1, @"name")] && [booking.bookingDate isEqual:day] && booking.partySize == 2 && [booking.bookingIdentifier isEqual:@"booking"]);
	CHECK(booking.bookingAvailable && !booking.requiresManualRequest && !booking.requiresEmailAddress && !booking.requiresName && !booking.requiresPhoneNumber && booking.offers == nil && booking.bookingDescription == nil);
	INRestaurantReservationBooking *other = [booking copy];
	other.bookingAvailable = NO;
	other.requiresName = YES;
	other.offers = @[offerWith(@"title")];
	CHECK(kept(booking) && kept(other) && ![booking isEqual:other] && ![coded(other) isBookingAvailable] && [[coded(other) offers] isEqual:other.offers]);

	INRestaurantReservationUserBooking *user = userBooking(day);
	CHECK([user.guest isEqual:guestWith(@"1", nil)] && user.status == 1 && [user.dateStatusModified isEqual:day] && user.partySize == 2 && user.bookingAvailable);
	INRestaurantReservationUserBooking *full = [user copy];
	full.advisementText = @"advice";
	full.selectedOffer = offerWith(@"title");
	full.guestProvidedSpecialRequestText = @"request";
	full.bookingDescription = @"description";
	CHECK(kept(user) && kept(full) && ![user isEqual:full] && [user isEqual:userBooking(day)]);
	INRestaurantReservationUserBooking *decoded = coded(full);
	CHECK([decoded.advisementText isEqual:@"advice"] && [decoded.selectedOffer isEqual:offerWith(@"title")] && [decoded.guestProvidedSpecialRequestText isEqual:@"request"] && [decoded.bookingDescription isEqual:@"description"]);
}

static void intents(NSDate *day)
{
	NSDateComponents *evening = [NSDateComponents new];
	evening.hour = 19;
	INRestaurant *restaurant = restaurantAt(1, @"name");
#define BOOK(booking) [[INBookRestaurantReservationIntent alloc] initWithRestaurant:restaurant bookingDateComponents:evening partySize:3 \
	bookingIdentifier:booking guest:guestWith(@"1", nil) selectedOffer:offerWith(@"title") guestProvidedSpecialRequestText:@"request"]
	INBookRestaurantReservationIntent *book = BOOK(@"booking");
	CHECK([book.restaurant isEqual:restaurant] && book.bookingDateComponents.hour == 19 && book.partySize == 3 && [book.bookingIdentifier isEqual:@"booking"]);
	CHECK([book.guest isEqual:guestWith(@"1", nil)] && [book.selectedOffer isEqual:offerWith(@"title")] && [book.guestProvidedSpecialRequestText isEqual:@"request"]);
	CHECK(kept(book) && [book isEqual:BOOK(@"booking")] && ![book isEqual:BOOK(@"other")]);

	INGetAvailableRestaurantReservationBookingsIntent *available = [[INGetAvailableRestaurantReservationBookingsIntent alloc] initWithRestaurant:restaurant partySize:4
		preferredBookingDateComponents:evening maximumNumberOfResults:@5 earliestBookingDateForResults:day latestBookingDateForResults:[day dateByAddingTimeInterval:60]];
	CHECK(available.partySize == 4 && available.preferredBookingDateComponents.hour == 19 && [available.maximumNumberOfResults isEqual:@5] && kept(available));
	INGetAvailableRestaurantReservationBookingsIntent *larger = [available copy];
	larger.partySize = 5;
	CHECK(![available isEqual:larger] && ((INGetAvailableRestaurantReservationBookingsIntent *)coded(larger)).partySize == 5);
	CHECK([available.earliestBookingDateForResults isEqual:day] && [available.latestBookingDateForResults timeIntervalSinceDate:day] == 60);

	// A copy of this one has no restaurant on macOS.
	INGetAvailableRestaurantReservationBookingDefaultsIntent *defaults = [[INGetAvailableRestaurantReservationBookingDefaultsIntent alloc] initWithRestaurant:restaurant];
	CHECK([defaults.restaurant isEqual:restaurant] && [defaults isEqual:coded(defaults)]);

	INGetUserCurrentRestaurantReservationBookingsIntent *current = [[INGetUserCurrentRestaurantReservationBookingsIntent alloc] initWithRestaurant:restaurant
		reservationIdentifier:@"booking" maximumNumberOfResults:@6 earliestBookingDateForResults:day];
	CHECK([current.reservationIdentifier isEqual:@"booking"] && [current.maximumNumberOfResults isEqual:@6] && [current.earliestBookingDateForResults isEqual:day] && kept(current));

	CHECK(kept([INGetRestaurantGuestIntent new]) && ![[INGetRestaurantGuestIntent new] isEqual:[INGetRestaurantGuestIntent new]]);
}

static void responses(NSDate *day)
{
	INBookRestaurantReservationIntentResponse *book = [[INBookRestaurantReservationIntentResponse alloc] initWithCode:INBookRestaurantReservationIntentCodeFailureRequiringAppLaunchServiceTemporarilyUnavailable userActivity:nil];
	CHECK(book.code == 5 && book.userBooking == nil);
	book.userBooking = userBooking(day);
	CHECK(kept(book) && [[coded(book) userBooking] isEqual:userBooking(day)]);

	INGetAvailableRestaurantReservationBookingsIntentResponse *available = [[INGetAvailableRestaurantReservationBookingsIntentResponse alloc] initWithAvailableBookings:@[userBooking(day)]
		code:INGetAvailableRestaurantReservationBookingsIntentCodeFailureRequestUnspecified userActivity:nil];
	available.localizedRestaurantDescriptionText = @"restaurant";
	available.localizedBookingAdvisementText = @"advice";
	CHECK(available.code == 3 && [available.availableBookings isEqual:@[userBooking(day)]] && available.termsAndConditions == nil && kept(available));
	CHECK([[coded(available) localizedRestaurantDescriptionText] isEqual:@"restaurant"] && [[coded(available) localizedBookingAdvisementText] isEqual:@"advice"]);

	INGetAvailableRestaurantReservationBookingDefaultsIntentResponse *defaults = [[INGetAvailableRestaurantReservationBookingDefaultsIntentResponse alloc] initWithDefaultPartySize:2
		defaultBookingDate:day code:INGetAvailableRestaurantReservationBookingDefaultsIntentResponseCodeUnspecified userActivity:nil];
	CHECK(defaults.code == 2 && defaults.defaultPartySize == 2 && [defaults.defaultBookingDate isEqual:day] && defaults.maximumPartySize == nil && defaults.minimumPartySize == nil);
	defaults.maximumPartySize = @8;
	defaults.minimumPartySize = @1;
	defaults.providerImage = [INImage imageNamed:@"image"];
	CHECK(kept(defaults) && [[coded(defaults) maximumPartySize] isEqual:@8] && [[coded(defaults) minimumPartySize] isEqual:@1] && [[coded(defaults) providerImage] isEqual:defaults.providerImage]);

	INGetUserCurrentRestaurantReservationBookingsIntentResponse *current = [[INGetUserCurrentRestaurantReservationBookingsIntentResponse alloc] initWithUserCurrentBookings:@[userBooking(day)]
		code:INGetUserCurrentRestaurantReservationBookingsIntentResponseCodeUnspecified userActivity:nil];
	CHECK(current.code == 3 && [current.userCurrentBookings isEqual:@[userBooking(day)]] && kept(current));

	INGetRestaurantGuestIntentResponse *guest = [[INGetRestaurantGuestIntentResponse alloc] initWithCode:INGetRestaurantGuestIntentResponseCodeFailure userActivity:nil];
	guest.guest = guestWith(@"1", nil);
	guest.guestDisplayPreferences = [INRestaurantGuestDisplayPreferences new];
	CHECK(guest.code == 1 && kept(guest) && [[coded(guest) guest] isEqual:guestWith(@"1", nil)] && [coded(guest) guestDisplayPreferences].nameEditable);
}

int main(void)
{
	@autoreleasepool {
		NSDate *day = [NSDate dateWithTimeIntervalSince1970:86400];
		models();
		bookings(day);
		intents(day);
		responses(day);
	}
	printf(failures ? "FAIL (%d)\n" : "PASS\n", failures);
	return failures != 0;
}
