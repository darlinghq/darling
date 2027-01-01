// CFLAGS: -fobjc-arc -framework Foundation -framework HealthKit
// The Objective-C part of HealthKit, on a machine without health data. The values were measured on macOS 26.7.3.
#import <HealthKit/HealthKit.h>
#include <stdio.h>
#include <unistd.h>

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static NSString *raised(dispatch_block_t block) {
	@try {
		block();
	} @catch (NSException *exception) {
		return exception.name;
	}
	return nil;
}
#define INVALID(x) CHECK([raised(^{ (void)(x); }) isEqual:@"_HKObjectValidationFailureException"])

static const struct {
	NSString *__unsafe_unretained identifier;
	int first, last, days; // no limit is 0 days
} categories[] = {
	{@"HKCategoryTypeIdentifierAppleStandHour", 0, 1, 4},
	{@"HKCategoryTypeIdentifierAppleWalkingSteadinessEvent", 1, 4, 10},
	{@"HKCategoryTypeIdentifierAudioExposureEvent", 1, 1, 4},
	{@"HKCategoryTypeIdentifierCervicalMucusQuality", 1, 5, 14},
	{@"HKCategoryTypeIdentifierContraceptive", 1, 7, 0},
	{@"HKCategoryTypeIdentifierHandwashingEvent", 0, 0, 4},
	{@"HKCategoryTypeIdentifierHeadphoneAudioExposureEvent", 1, 1, 8},
	{@"HKCategoryTypeIdentifierHighHeartRateEvent", 0, 0, 4},
	{@"HKCategoryTypeIdentifierHypertensionEvent", 0, 0, 31},
	{@"HKCategoryTypeIdentifierInfrequentMenstrualCycles", 0, 0, 365},
	{@"HKCategoryTypeIdentifierIntermenstrualBleeding", 0, 0, 14},
	{@"HKCategoryTypeIdentifierIrregularHeartRhythmEvent", 0, 0, 4},
	{@"HKCategoryTypeIdentifierIrregularMenstrualCycles", 0, 0, 365},
	{@"HKCategoryTypeIdentifierLactation", 0, 0, 0},
	{@"HKCategoryTypeIdentifierLowCardioFitnessEvent", 1, 1, 85},
	{@"HKCategoryTypeIdentifierLowHeartRateEvent", 0, 0, 4},
	{@"HKCategoryTypeIdentifierMenstrualFlow", 1, 5, 0},
	{@"HKCategoryTypeIdentifierMindfulSession", 0, 0, 28},
	{@"HKCategoryTypeIdentifierOvulationTestResult", 1, 4, 14},
	{@"HKCategoryTypeIdentifierPersistentIntermenstrualBleeding", 0, 0, 365},
	{@"HKCategoryTypeIdentifierPregnancy", 0, 0, 0},
	{@"HKCategoryTypeIdentifierPregnancyTestResult", 1, 3, 14},
	{@"HKCategoryTypeIdentifierProgesteroneTestResult", 1, 3, 14},
	{@"HKCategoryTypeIdentifierProlongedMenstrualPeriods", 0, 0, 365},
	{@"HKCategoryTypeIdentifierSexualActivity", 0, 0, 14},
	{@"HKCategoryTypeIdentifierSleepAnalysis", 0, 5, 4},
	{@"HKCategoryTypeIdentifierToothbrushingEvent", 0, 0, 4},
};

static HKCategorySample *sample(HKCategoryType *type, NSInteger value, NSTimeInterval duration) {
	NSDate *start = [NSDate dateWithTimeIntervalSinceReferenceDate:1000];
	NSDictionary *metadata = [type.identifier isEqual:HKCategoryTypeIdentifierMenstrualFlow] ? @{HKMetadataKeyMenstrualCycleStart : @YES} : nil;
	return [HKCategorySample categorySampleWithType:type value:value startDate:start endDate:[start dateByAddingTimeInterval:duration] metadata:metadata];
}

static HKStateOfMind *mind(double valence, NSArray *labels, NSArray *associations, NSInteger kind) {
	return [HKStateOfMind stateOfMindWithDate:[NSDate dateWithTimeIntervalSinceReferenceDate:1000] kind:kind valence:valence labels:labels associations:associations];
}

static id archived(id object, Class class) {
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:NULL];
	return data ? [NSKeyedUnarchiver unarchivedObjectOfClass:class fromData:data error:NULL] : nil;
}

// Archives the object under the name of another class.
static id renamed(id object, Class class) {
	NSKeyedArchiver *archiver = [[NSKeyedArchiver alloc] initRequiringSecureCoding:YES];
	[archiver setClassName:NSStringFromClass(class) forClass:[object class]];
	[archiver encodeObject:object forKey:NSKeyedArchiveRootObjectKey];
	return [NSKeyedUnarchiver unarchivedObjectOfClass:class fromData:archiver.encodedData error:NULL];
}

static void testTypes(void) {
	for (size_t i = 0; i < sizeof(categories) / sizeof(categories[0]); i++) {
		HKCategoryType *type = [HKObjectType categoryTypeForIdentifier:categories[i].identifier];
		int before = failures;
		CHECK([type.identifier isEqual:categories[i].identifier]);
		CHECK(!type.isMinimumDurationRestricted && type.minimumAllowedDuration == 0);
		CHECK(type.isMaximumDurationRestricted == (categories[i].days > 0));
		CHECK(sample(type, categories[i].first, 60).value == categories[i].first && sample(type, categories[i].last, 60).value == categories[i].last);
		INVALID(sample(type, categories[i].first - 1, 60));
		INVALID(sample(type, categories[i].last + 1, 60));
		if (categories[i].days) {
			CHECK(type.maximumAllowedDuration == categories[i].days * 86400.0);
			CHECK(sample(type, categories[i].first, type.maximumAllowedDuration) != nil);
			INVALID(sample(type, categories[i].first, type.maximumAllowedDuration + 1));
		} else {
			CHECK([raised(^{ (void)type.maximumAllowedDuration; }) isEqual:NSInvalidArgumentException]);
		}
		if (failures > before)
			printf("  in %s\n", categories[i].identifier.UTF8String);
	}
	HKCategoryType *type = [HKObjectType categoryTypeForIdentifier:HKCategoryTypeIdentifierMindfulSession];
	CHECK(type == [HKObjectType categoryTypeForIdentifier:HKCategoryTypeIdentifierMindfulSession]);
	CHECK([type copy] == type && [archived(type, [HKObjectType class]) isEqual:type]);
	CHECK([HKObjectType categoryTypeForIdentifier:@"nosuch"] == nil);
	CHECK([HKCategoryTypeIdentifierEnvironmentalAudioExposureEvent isEqual:HKCategoryTypeIdentifierAudioExposureEvent]);
	CHECK([HKObjectType stateOfMindType].maximumAllowedDuration == 4 * 86400.0);
	CHECK([[HKObjectType stateOfMindType].identifier isEqual:@"HKDataTypeStateOfMind"]);
}

static void testSamples(void) {
	HKCategoryType *type = [HKObjectType categoryTypeForIdentifier:HKCategoryTypeIdentifierMindfulSession];
	HKCategorySample *one = sample(type, 0, 60);
	CHECK(one.categoryType == type && one.sampleType == type && !one.hasUndeterminedDuration && one.metadata == nil);
	CHECK([one.endDate timeIntervalSinceDate:one.startDate] == 60);
	CHECK(![one isEqual:sample(type, 0, 60)]);
	HKCategorySample *copy = archived(one, [HKCategorySample class]);
	CHECK([copy isEqual:one] && [copy.UUID isEqual:one.UUID] && copy.categoryType == type && [copy.endDate isEqual:one.endDate]);
	CHECK(sample(type, 0, 0) != nil);
	INVALID(sample(type, 0, -1));
	// An archive in which the object has the type of another class. Darling refuses it. macOS accepts the first one and
	// raises for the second one.
	if (access("/Volumes/SystemRoot", F_OK) == 0) {
		CHECK(renamed(one, [HKStateOfMind class]) == nil);
		CHECK(renamed(mind(0, @[], @[], 1), [HKCategorySample class]) == nil);
	}
	NSDate *date = one.startDate;
	CHECK([HKCategorySample categorySampleWithType:type value:0 startDate:date endDate:date metadata:@{@"a" : date}].metadata.count == 1);
	INVALID([HKCategorySample categorySampleWithType:type value:0 startDate:date endDate:date metadata:@{@"a" : @[ @1 ]}]);
	HKCategoryType *flow = [HKObjectType categoryTypeForIdentifier:HKCategoryTypeIdentifierMenstrualFlow];
	INVALID([HKCategorySample categorySampleWithType:flow value:1 startDate:date endDate:date]);
	INVALID([HKCategorySample categorySampleWithType:flow value:1 startDate:date endDate:date metadata:@{HKMetadataKeyMenstrualCycleStart : @"x"}]);
	HKCategoryType *endless = [HKObjectType categoryTypeForIdentifier:HKCategoryTypeIdentifierContraceptive];
	CHECK([HKCategorySample categorySampleWithType:endless value:1 startDate:date endDate:[NSDate distantFuture]].hasUndeterminedDuration);
}

static void testStateOfMind(void) {
	HKStateOfMind *state = mind(0.5, @[ @(HKStateOfMindLabelHappy), @(HKStateOfMindLabelHappy) ], @[ @(HKStateOfMindAssociationWork) ], HKStateOfMindKindDailyMood);
	CHECK([state.labels isEqual:(@[ @17, @17 ])] && [state.associations isEqual:@[ @17 ]]);
	CHECK(state.kind == 2 && state.valence == 0.5 && [state.startDate isEqual:state.endDate] && state.sampleType == [HKObjectType stateOfMindType]);
	HKStateOfMind *copy = archived(state, [HKStateOfMind class]);
	CHECK([copy isEqual:state] && [copy.labels isEqual:state.labels] && [copy.associations isEqual:state.associations] && copy.valence == 0.5 && copy.kind == 2);
	static const int firsts[] = {-100, -71, -42, -14, 15, 43, 72, 101};
	for (int class = 1; class <= 7; class++) {
		CHECK(mind(firsts[class - 1] / 100.0, @[], @[], 1).valenceClassification == class);
		CHECK(mind((firsts[class] - 1) / 100.0, @[], @[], 1).valenceClassification == class);
	}
	INVALID(mind(1.5, @[], @[], 1));
	INVALID(mind(0, @[], @[], 9));
	INVALID(mind(0, @[ @99 ], @[], 1));
	INVALID(mind(0, @[], @[ @99 ], 1));
}

static void testStore(void) {
	CHECK(![HKHealthStore isHealthDataAvailable]);
	HKHealthStore *store = [HKHealthStore new];
	HKCategoryType *type = [HKObjectType categoryTypeForIdentifier:HKCategoryTypeIdentifierMindfulSession];
	CHECK([store authorizationStatusForType:type] == HKAuthorizationStatusNotDetermined && !store.supportsHealthRecords);
	CHECK([store.earliestPermittedSampleDate isEqual:[NSDate distantPast]]);
	CHECK([raised(^{ [store requestAuthorizationToShareTypes:nil readTypes:nil completion:^(BOOL success, NSError *error) {}]; }) isEqual:NSInvalidArgumentException]);
	dispatch_semaphore_t answered = dispatch_semaphore_create(0);
	void (^unavailable)(BOOL, NSError *) = ^(BOOL success, NSError *error) {
		CHECK(!success && [error.domain isEqual:HKErrorDomain] && error.code == HKErrorHealthDataUnavailable && ![NSThread isMainThread]);
		dispatch_semaphore_signal(answered);
	};
	[store getRequestStatusForAuthorizationToShareTypes:[NSSet setWithObject:type] readTypes:[NSSet set] completion:^(HKAuthorizationRequestStatus status, NSError *error) {
		CHECK(status == HKAuthorizationRequestStatusUnknown);
		unavailable(NO, error);
	}];
	CHECK(dispatch_semaphore_wait(answered, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
	[store saveObject:sample(type, 0, 60) withCompletion:unavailable];
	CHECK(dispatch_semaphore_wait(answered, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
	[store saveObjects:@[ sample(type, 0, 60) ] withCompletion:unavailable];
	CHECK(dispatch_semaphore_wait(answered, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
	[store deleteObject:sample(type, 0, 60) withCompletion:unavailable];
	CHECK(dispatch_semaphore_wait(answered, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
	[store deleteObjects:@[ sample(type, 0, 60) ] withCompletion:unavailable];
	CHECK(dispatch_semaphore_wait(answered, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
}

int main(void) {
	@autoreleasepool {
		testTypes();
		testSamples();
		testStateOfMind();
		testStore();
	}
	printf(failures ? "%d checks failed\n" : "PASS\n", failures);
	return failures != 0;
}
