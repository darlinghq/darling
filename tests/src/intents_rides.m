// CFLAGS: -fobjc-arc -framework Foundation -framework CoreLocation -framework MapKit -framework Intents
// Copyright (C) 2026 Darling Developers
// The ride classes of Intents, as on macOS 26.7.3 (the test passes there in a Mac Catalyst process).
#import <Foundation/Foundation.h>
#import <CoreLocation/CoreLocation.h>
#import <Intents/Intents.h>
#import <MapKit/MapKit.h>
#include <stdio.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static id coded(id object)
{
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:NULL];
	return data ? [NSKeyedUnarchiver unarchivedObjectOfClass:[object class] fromData:data error:NULL] : nil;
}

static BOOL isPlace(CLPlacemark *place, NSString *city, double latitude)
{
	return [place isMemberOfClass:[CLPlacemark class]] && [place.locality isEqual:city] && place.location.coordinate.latitude == latitude;
}

// The intents that equal their copies and archives, but no other intent.
static BOOL kept(INIntent *intent, INIntent *twin)
{
	INIntent *copy = [intent copy], *decoded = coded(intent);
	return copy != intent && [intent isEqual:copy] && [intent isEqual:decoded] && ![intent isEqual:twin] && intent.hash == copy.hash
		&& intent.hash == decoded.hash && intent.identifier != nil && [intent.identifier isEqual:decoded.identifier];
}

int main(void)
{
	@autoreleasepool {
		CLPlacemark *from = [[MKPlacemark alloc] initWithCoordinate:CLLocationCoordinate2DMake(1, 2) addressDictionary:@{ @"City": @"From" }];
		CLPlacemark *to = [[MKPlacemark alloc] initWithCoordinate:CLLocationCoordinate2DMake(3, 4) addressDictionary:@{ @"City": @"To" }];
		INSpeakableString *option = [[INSpeakableString alloc] initWithSpokenPhrase:@"option"];

		INRequestRideIntent *(^request)(void) = ^{
			return [[INRequestRideIntent alloc] initWithPickupLocation:from dropOffLocation:to rideOptionName:option partySize:@2 paymentMethod:nil scheduledPickupTime:nil];
		};
		INRequestRideIntent *ride = request();
		CHECK(kept(ride, request()));
		for (INRequestRideIntent *each in @[ride, [ride copy], coded(ride)]) {
			CHECK(isPlace(each.pickupLocation, @"From", 1) && isPlace(each.dropOffLocation, @"To", 3));
			CHECK([each.rideOptionName isEqual:option] && [each.partySize isEqual:@2] && each.paymentMethod == nil && each.scheduledPickupTime == nil);
		}

		INListRideOptionsIntent *list = [[INListRideOptionsIntent alloc] initWithPickupLocation:from dropOffLocation:to];
		CHECK(kept(list, [[INListRideOptionsIntent alloc] initWithPickupLocation:from dropOffLocation:to]));
		for (INListRideOptionsIntent *each in @[list, [list copy], coded(list)])
			CHECK(isPlace(each.pickupLocation, @"From", 1) && isPlace(each.dropOffLocation, @"To", 3));
		CLPlacemark *none = nil;
		INListRideOptionsIntent *empty = [[INListRideOptionsIntent alloc] initWithPickupLocation:none dropOffLocation:none];
		CHECK(empty.pickupLocation == nil && empty.dropOffLocation == nil && kept(empty, list));

		CHECK(kept([INGetRideStatusIntent new], [INGetRideStatusIntent new]));

		INCancelRideIntent *cancel = [[INCancelRideIntent alloc] initWithRideIdentifier:@"r"];
		CHECK([cancel.rideIdentifier isEqual:@"r"] && [[[cancel copy] rideIdentifier] isEqual:@"r"] && [[coded(cancel) rideIdentifier] isEqual:@"r"]);
		CHECK(![cancel isEqual:[cancel copy]]);

		INSendRideFeedbackIntent *feedback = [[INSendRideFeedbackIntent alloc] initWithRideIdentifier:@"r"];
		CHECK(feedback.rating == nil && feedback.tip == nil && ![feedback isEqual:[feedback copy]]);
		feedback.rating = @4;
		feedback.tip = [[INCurrencyAmount alloc] initWithAmount:[NSDecimalNumber one] currencyCode:@"EUR"];
		for (INSendRideFeedbackIntent *each in @[feedback, [feedback copy], coded(feedback)])
			CHECK([each.rideIdentifier isEqual:@"r"] && [each.rating isEqual:@4] && [each.tip.amount isEqual:[NSDecimalNumber one]] && [each.tip.currencyCode isEqual:@"EUR"]);

		INGetRideStatusIntentResponse *response = [[INGetRideStatusIntentResponse alloc] initWithCode:INGetRideStatusIntentResponseCodeSuccess userActivity:nil];
		CHECK(response.code == 3 && response.rideStatus == nil && response.userActivity == nil && ![response isEqual:[response copy]]);
		CHECK([[response copy] code] == INGetRideStatusIntentResponseCodeSuccess && [coded(response) code] == INGetRideStatusIntentResponseCodeSuccess);
		CHECK(INGetRideStatusIntentResponseCodeFailureRequiringAppLaunchServiceTemporarilyUnavailable == 7);
	}
	printf(failures ? "FAIL (%d)\n" : "PASS\n", failures);
	return failures != 0;
}
