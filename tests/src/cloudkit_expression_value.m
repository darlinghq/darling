// CFLAGS: -fobjc-arc -framework Foundation -framework CloudKit
/* -[NSExpression CKExpressionValue], a method of CloudKit that News turns the predicates of its queries into
 * filters with, as it behaves on macOS 26.7.3. */
#import <CloudKit/CloudKit.h>
#include <stdio.h>

@interface NSExpression (CloudKitSPI)
- (id)CKExpressionValue;
@end

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

static NSExpression *constant(id value)
{
	return [NSExpression expressionForConstantValue:value];
}

static NSExpression *list(NSArray *expressions)
{
	return [NSExpression expressionForAggregate:expressions];
}

static NSString *raised(NSExpression *expression)
{
	@try {
		id value = [expression CKExpressionValue];
		return [@"no exception: " stringByAppendingString:[value description] ?: @"nil"];
	} @catch (NSException *exception) {
		return [exception.name isEqual:NSInvalidArgumentException] ? exception.reason : exception.name;
	}
}

int main(void)
{
	@autoreleasepool {
		CKRecordID *record = [[CKRecordID alloc] initWithRecordName:@"record"];
		CHECK([constant(record) CKExpressionValue] == record);
		CHECK([constant(@[ @1, @2 ]).CKExpressionValue isEqual:@[ @1, @2 ]]);
		CHECK([constant([NSNull null]) CKExpressionValue] == [NSNull null]);
		CHECK([constant(nil) CKExpressionValue] == nil);
		CHECK([[[NSExpression expressionForKeyPath:@"a.b"] CKExpressionValue] isEqual:@"a.b"]);
		CHECK([[[NSExpression expressionForVariable:@"v"] CKExpressionValue] isEqual:@"v"]);

		CHECK([[list(@[ constant(@1), constant(@"x") ]) CKExpressionValue] isEqual:@[ @1, @"x" ]]);
		CHECK([[list(@[]) CKExpressionValue] isEqual:@[]]);
		CHECK([[list(@[ constant(@1), constant(nil) ]) CKExpressionValue] isEqual:@[ @1, [NSNull null] ]]);
		CHECK([raised(list(@[ [NSExpression expressionForVariable:@"v"] ])) isEqual:@"Unexpected expression: NSAggregateExpression"]);
		CHECK([raised(list(@[ list(@[ constant(@1) ]) ])) isEqual:@"Unexpected expression: NSAggregateExpression"]);
		CHECK([raised(list(@[ constant(@1), [NSExpression expressionForKeyPath:@"k"] ])) isEqual:@"Unexpected expression: NSAggregateExpression"]);
		CHECK([raised([NSExpression expressionForEvaluatedObject]) isEqual:@"Unexpected expression: NSSelfExpression"]);
		CHECK([raised([NSExpression expressionForFunction:@"add:to:" arguments:@[ constant(@1), constant(@2) ]]) isEqual:@"Unexpected expression: NSFunctionExpression"]);

		NSComparisonPredicate *predicate = (NSComparisonPredicate *)[NSPredicate predicateWithFormat:@"name IN %@", @[ @"a", @"b" ]];
		CHECK([[predicate.leftExpression CKExpressionValue] isEqual:@"name"] && [[predicate.rightExpression CKExpressionValue] isEqual:@[ @"a", @"b" ]]);
		predicate = (NSComparisonPredicate *)[NSPredicate predicateWithFormat:@"name IN {'a', 'b'}"];
		CHECK([[predicate.rightExpression CKExpressionValue] isEqual:@[ @"a", @"b" ]]);
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
