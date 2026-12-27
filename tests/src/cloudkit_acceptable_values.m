// CFLAGS: -fobjc-arc -framework Foundation -framework CloudKit -framework CoreLocation
/* Which values a CloudKit query may compare with, as on macOS 26.7.3. News asks this about its queries. */
#import <CloudKit/CloudKit.h>
#import <CoreLocation/CoreLocation.h>
#include <stdio.h>

NSSet<Class> *CKAcceptableValueClasses(void);
NSSet<Class> *CKAcceptablePredicateValueClasses(void);
BOOL CKValueIsAcceptablePredicateClass(id value);

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

int main(void)
{
	@autoreleasepool {
		NSURL *file = [NSURL fileURLWithPath:@"/etc/hosts"];
		CKRecordID *recordID = [[CKRecordID alloc] initWithRecordName:@"record"];
		NSDictionary *accepted = @{
			@"string": @"text", @"mutable string": [NSMutableString string], @"number": @300, @"double": @1.5, @"boolean": @YES,
			@"decimal": [NSDecimalNumber one], @"date": [NSDate date], @"data": [NSData data], @"mutable data": [NSMutableData data],
			@"location": [[CLLocation alloc] initWithLatitude:1 longitude:2], @"asset": [[CKAsset alloc] initWithFileURL:file],
			@"reference": [[CKReference alloc] initWithRecordID:recordID action:CKReferenceActionNone],
			@"record ID": recordID, @"record": [[CKRecord alloc] initWithRecordType:@"Type" recordID:recordID],
			@"predicate": [NSPredicate predicateWithValue:YES], @"empty array": @[], @"array": @[@1, @2],
			/* only the array itself is looked at */
			@"mixed array": @[@1, @"text"], @"array of others": @[[NSUUID UUID]],
		};
		NSDictionary *refused = @{
			@"range": [NSValue valueWithRange:NSMakeRange(1, 2)], @"zone ID": [[CKRecordZoneID alloc] initWithZoneName:@"zone" ownerName:@"owner"],
			@"URL": file, @"null": [NSNull null], @"UUID": [NSUUID UUID], @"object": [NSObject new], @"set": [NSSet setWithObject:@1],
			@"ordered set": [NSOrderedSet orderedSetWithObject:@1], @"dictionary": @{@"key": @1}, @"class": [NSString class],
		};
		for (NSString *name in accepted) {
			printf("%s: ", [name UTF8String]);
			CHECK(CKValueIsAcceptablePredicateClass(accepted[name]));
		}
		for (NSString *name in refused) {
			printf("%s: ", [name UTF8String]);
			CHECK(!CKValueIsAcceptablePredicateClass(refused[name]));
		}
		CHECK(!CKValueIsAcceptablePredicateClass(nil));

		NSSet *values = CKAcceptableValueClasses(), *predicateValues = CKAcceptablePredicateValueClasses();
		CHECK([values containsObject:[NSNumber class]] && [values containsObject:[CKReference class]] && [values containsObject:[NSArray class]]);
		for (NSString *name in @[@"CKStreamingAsset", @"CKEncryptedString", @"CKEncryptedLongLong", @"CKEncryptedDouble", @"CKEncryptedData",
				@"CKEncryptedDate", @"CKEncryptedLocation", @"CKEncryptedReference", @"CKEncryptedStringArray", @"CKEncryptedLongLongArray",
				@"CKEncryptedDoubleArray", @"CKEncryptedDateArray", @"CKEncryptedLocationArray", @"CKEncryptedEmptyArray"]) {
			Class cls = NSClassFromString(name);
			printf("%s: ", [name UTF8String]);
			CHECK(cls != Nil && [values containsObject:cls]);
		}
		CHECK(![values containsObject:[CKRecord class]] && ![values containsObject:[CKRecordID class]] && ![values containsObject:[NSPredicate class]]);
		CHECK([values isSubsetOfSet:predicateValues] && [predicateValues count] == [values count] + 3);
		CHECK(CKAcceptableValueClasses() == values && CKAcceptablePredicateValueClasses() == predicateValues);
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
