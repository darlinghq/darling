// CFLAGS: -framework Foundation -framework AddressBook
// Copyright (C) 2026 Lubos Dolezel
//
// ABMultiValue / ABMutableMultiValue (AddressBook) and the C ABMultiValueRef API they are toll-free bridged with. The expected
// results come from the public documentation of the classes and from reading them on macOS 26.7.3 and 10.14.4 (the same on both):
// the identifiers are UUID strings, the first value added is the primary one and removing the primary value makes the first
// remaining one primary, an out-of-bounds index or a nil argument raises NSInvalidArgumentException, a copy of a mutable
// multi-value is mutable, and the C functions answer false or NULL where the methods raise.
// Prints OK, or the failures with a non-zero exit status.
#import <AddressBook/AddressBook.h>
#import <AddressBook/ABAddressBookC.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

#if __has_feature(objc_arc)
#define OBJ(x) ((__bridge id)(x))
#else
#define OBJ(x) ((id)(x))
#endif

#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static BOOL raisesInvalidArgument(void (^block)(void))
{
	@try {
		block();
	} @catch (NSException *e) {
		return [[e name] isEqualToString:NSInvalidArgumentException];
	}
	return NO;
}

static ABMutableMultiValue *single(id value)
{
	ABMutableMultiValue *m = [[ABMutableMultiValue alloc] init];
	[m addValue:value withLabel:@"l"];
	return m;
}

int main(void)
{
	@autoreleasepool {
		// An empty multi-value.
		ABMultiValue *empty = [[ABMultiValue alloc] init];
		CHECK(empty != nil);
		CHECK([empty count] == 0);
		CHECK([empty primaryIdentifier] == nil);
		CHECK([empty propertyType] == kABErrorInProperty);
		CHECK([empty indexForIdentifier:@"x"] == NSNotFound);
		CHECK([empty valueForIdentifier:@"x"] == nil);
		CHECK([empty labelForIdentifier:@"x"] == nil);
		CHECK(raisesInvalidArgument(^{ (void)[empty valueAtIndex:0]; }));
		CHECK(raisesInvalidArgument(^{ (void)[empty labelAtIndex:0]; }));
		CHECK(raisesInvalidArgument(^{ (void)[empty identifierAtIndex:3]; }));
		CHECK(raisesInvalidArgument(^{ (void)[empty indexForIdentifier:nil]; }));
		CHECK(raisesInvalidArgument(^{ (void)[empty valueForIdentifier:nil]; }));
		CHECK([empty copy] == empty);
		int enumerated = 0;
		for (NSString *i in empty) { (void)i; enumerated++; }
		CHECK(enumerated == 0);

		// Adding and inserting.
		ABMutableMultiValue *m = [[ABMutableMultiValue alloc] init];
		CHECK([m isKindOfClass:[ABMultiValue class]]);
		CHECK(raisesInvalidArgument(^{ (void)[m addValue:nil withLabel:@"home"]; }));
		CHECK(raisesInvalidArgument(^{ (void)[m addValue:@"x" withLabel:nil]; }));
		NSString *i1 = [m addValue:@"111" withLabel:@"home"];
		NSString *i2 = [m addValue:@"222" withLabel:@"work"];
		NSString *i3 = [m addValue:@"333" withLabel:@"custom"];
		CHECK([i1 length] == 36 && ![i1 isEqual:i2] && ![i2 isEqual:i3]);
		CHECK([m count] == 3);
		CHECK([[m primaryIdentifier] isEqual:i1]);
		CHECK([m propertyType] == kABMultiStringProperty);
		CHECK([[m valueAtIndex:1] isEqual:@"222"] && [[m labelAtIndex:2] isEqual:@"custom"] && [[m identifierAtIndex:2] isEqual:i3]);
		CHECK([m indexForIdentifier:i2] == 1 && [m indexForIdentifier:@"bogus"] == NSNotFound);
		CHECK([[m valueForIdentifier:i3] isEqual:@"333"] && [[m labelForIdentifier:i3] isEqual:@"custom"]);
		CHECK([m valueForIdentifier:@"bogus"] == nil && [m labelForIdentifier:@"bogus"] == nil);
		CHECK(raisesInvalidArgument(^{ (void)[m valueAtIndex:3]; }));
		CHECK(raisesInvalidArgument(^{ (void)[m labelForIdentifier:nil]; }));

		NSString *mid = [m insertValue:@"150" withLabel:@"ins" atIndex:1];
		NSString *end = [m insertValue:@"999" withLabel:@"end" atIndex:[m count]];
		CHECK([m indexForIdentifier:mid] == 1 && [m indexForIdentifier:end] == 4 && [m count] == 5);
		CHECK([[m primaryIdentifier] isEqual:i1]);
		CHECK(raisesInvalidArgument(^{ (void)[m insertValue:@"x" withLabel:@"y" atIndex:[m count] + 1]; }));
		CHECK(raisesInvalidArgument(^{ (void)[m insertValue:nil withLabel:@"y" atIndex:0]; }));

		NSMutableArray *order = [NSMutableArray array];
		for (NSString *i in m) [order addObject:i];
		CHECK([order isEqual:@[ i1, mid, i2, i3, end ]]);

		// Replacing keeps the identifier.
		CHECK([m replaceValueAtIndex:0 withValue:@"AAA"] && [[m valueAtIndex:0] isEqual:@"AAA"]);
		CHECK([m replaceLabelAtIndex:0 withLabel:@"newlabel"] && [[m labelAtIndex:0] isEqual:@"newlabel"]);
		CHECK([[m identifierAtIndex:0] isEqual:i1]);
		CHECK(raisesInvalidArgument(^{ (void)[m replaceValueAtIndex:0 withValue:nil]; }));
		CHECK(raisesInvalidArgument(^{ (void)[m replaceValueAtIndex:99 withValue:@"x"]; }));
		CHECK(raisesInvalidArgument(^{ (void)[m replaceLabelAtIndex:0 withLabel:nil]; }));
		CHECK(raisesInvalidArgument(^{ (void)[m replaceLabelAtIndex:99 withLabel:@"x"]; }));

		// The primary identifier.
		CHECK([m setPrimaryIdentifier:i3] && [[m primaryIdentifier] isEqual:i3]);
		CHECK(![m setPrimaryIdentifier:@"bogus"] && [[m primaryIdentifier] isEqual:i3]);
		CHECK(raisesInvalidArgument(^{ (void)[m setPrimaryIdentifier:nil]; }));
		CHECK([m removeValueAndLabelAtIndex:[m indexForIdentifier:end]]);
		CHECK([[m primaryIdentifier] isEqual:i3]);
		CHECK([m removeValueAndLabelAtIndex:[m indexForIdentifier:i3]]);
		CHECK([[m primaryIdentifier] isEqual:i1]);
		CHECK(raisesInvalidArgument(^{ (void)[m removeValueAndLabelAtIndex:99]; }));
		CHECK([m count] == 3);

		// Values and labels are copied in.
		NSMutableString *text = [NSMutableString stringWithString:@"orig"];
		ABMutableMultiValue *c = [[ABMutableMultiValue alloc] init];
		[c addValue:text withLabel:text];
		[text appendString:@"+"];
		CHECK([[c valueAtIndex:0] isEqual:@"orig"] && [[c labelAtIndex:0] isEqual:@"orig"]);

		// Copies keep the identifiers; a copy of a mutable multi-value is mutable and independent.
		ABMultiValue *copy = [m copy];
		CHECK([copy isKindOfClass:[ABMutableMultiValue class]] && copy != m && [copy isEqual:m]);
		CHECK([[copy primaryIdentifier] isEqual:[m primaryIdentifier]] && [[copy identifierAtIndex:0] isEqual:[m identifierAtIndex:0]]);
		ABMutableMultiValue *mc = [empty mutableCopy];
		CHECK([mc isKindOfClass:[ABMutableMultiValue class]] && [mc count] == 0);
		ABMutableMultiValue *mcopy = [m mutableCopy];
		[mcopy addValue:@"new" withLabel:@"l"];
		CHECK([m count] == 3 && [mcopy count] == 4);
		ABMutableMultiValue *a = [[ABMutableMultiValue alloc] init], *b = [[ABMutableMultiValue alloc] init];
		CHECK([a isEqual:b]);
		CHECK(![single(@"v") isEqual:single(@"v")]);
		CHECK(![m isEqual:nil] && ![m isEqual:@"x"]);

		// Removing everything leaves no primary identifier; with two the first remaining value becomes primary.
		ABMutableMultiValue *two = [[ABMutableMultiValue alloc] init];
		[two addValue:@"1" withLabel:@"a"];
		NSString *second = [two addValue:@"2" withLabel:@"b"];
		[two removeValueAndLabelAtIndex:0];
		CHECK([[two primaryIdentifier] isEqual:second]);
		[two removeValueAndLabelAtIndex:0];
		CHECK([two primaryIdentifier] == nil && [two count] == 0);

		// The property type of the values (all of one type, or kABErrorInProperty).
		CHECK([single(@3) propertyType] == kABMultiIntegerProperty);
		CHECK([single(@(3LL << 40)) propertyType] == kABMultiIntegerProperty);
		CHECK([single(@3.5) propertyType] == kABMultiRealProperty);
		CHECK([single([NSDate date]) propertyType] == kABMultiDateProperty);
		CHECK([single(@[ @1 ]) propertyType] == kABMultiArrayProperty);
		CHECK([single(@{ @"Street" : @"x" }) propertyType] == kABMultiDictionaryProperty);
		CHECK([single([NSData data]) propertyType] == kABMultiDataProperty);
		CHECK([single([NSMutableString stringWithString:@"x"]) propertyType] == kABMultiStringProperty);
		CHECK([single(@YES) propertyType] == kABErrorInProperty);
		CHECK([single([NSNull null]) propertyType] == kABErrorInProperty);
		ABMutableMultiValue *mixed = single(@"s");
		[mixed addValue:[NSDate date] withLabel:@"b"];
		CHECK([mixed propertyType] == kABErrorInProperty);
		ABMutableMultiValue *numbers = single(@3);
		[numbers addValue:@3.5 withLabel:@"b"];
		CHECK([numbers propertyType] == kABErrorInProperty);
		CHECK(kABMultiStringProperty == 0x101 && kABMultiDataProperty == 0x107 && kABMultiValueMask == 0x100);

		// The C API: the refs are the same objects.
		ABMutableMultiValueRef r = ABMultiValueCreateMutable();
		CHECK(r != NULL && [OBJ(r) isKindOfClass:[ABMutableMultiValue class]]);
		CFStringRef id1 = NULL, id2 = NULL;
		CHECK(ABMultiValueAdd(r, CFSTR("111"), CFSTR("home"), &id1) && id1 != NULL);
		CHECK(ABMultiValueAdd(r, CFSTR("222"), CFSTR("work"), NULL));
		CHECK(ABMultiValueInsert(r, CFSTR("150"), CFSTR("mid"), 1, &id2) && id2 != NULL);
		CHECK(!ABMultiValueInsert(r, CFSTR("x"), CFSTR("y"), 99, NULL));
		CHECK(!ABMultiValueAdd(r, NULL, CFSTR("x"), NULL) && !ABMultiValueAdd(r, CFSTR("x"), NULL, NULL));
		CHECK(ABMultiValueCount(r) == 3 && ABMultiValuePropertyType(r) == kABMultiStringProperty);
		CHECK([OBJ(r) count] == 3 && [[OBJ(r) identifierAtIndex:0] isEqual:OBJ(id1)]);
		CFStringRef primary = ABMultiValueCopyPrimaryIdentifier(r);
		CHECK(primary != NULL && CFEqual(primary, id1));
		CFTypeRef v = ABMultiValueCopyValueAtIndex(r, 1);
		CFStringRef l = ABMultiValueCopyLabelAtIndex(r, 2);
		CHECK(v != NULL && CFEqual(v, CFSTR("150")) && l != NULL && CFEqual(l, CFSTR("work")));
		CHECK(ABMultiValueCopyValueAtIndex(r, 9) == NULL && ABMultiValueCopyLabelAtIndex(r, 9) == NULL && ABMultiValueCopyIdentifierAtIndex(r, 9) == NULL);
		CHECK(ABMultiValueIndexForIdentifier(r, id2) == 1 && ABMultiValueIndexForIdentifier(r, CFSTR("bogus")) == (CFIndex)NSNotFound);
		CHECK(ABMultiValueReplaceValue(r, CFSTR("AAA"), 0) && ABMultiValueReplaceLabel(r, CFSTR("L"), 0));
		CHECK(!ABMultiValueReplaceValue(r, CFSTR("A"), 99) && !ABMultiValueReplaceLabel(r, CFSTR("A"), 99));
		CHECK(ABMultiValueSetPrimaryIdentifier(r, id2) && !ABMultiValueSetPrimaryIdentifier(r, CFSTR("bogus")));
		CHECK(ABMultiValueRemove(r, 1) && !ABMultiValueRemove(r, 99));
		CFStringRef primary2 = ABMultiValueCopyPrimaryIdentifier(r);
		CHECK(primary2 != NULL && CFEqual(primary2, id1));
		ABMultiValueRef cr = ABMultiValueCreateCopy(r);
		ABMutableMultiValueRef cm = ABMultiValueCreateMutableCopy(cr);
		CHECK(cr != NULL && cr != r && ABMultiValueCount(cr) == 2 && cm != NULL && ABMultiValueCount(cm) == 2);
		ABMultiValueRef ce = ABMultiValueCreate();
		CHECK(ce != NULL && ABMultiValueCount(ce) == 0 && ![OBJ(ce) respondsToSelector:@selector(addValue:withLabel:)]);
		if (id1) CFRelease(id1);
		if (id2) CFRelease(id2);
		if (primary) CFRelease(primary);
		if (primary2) CFRelease(primary2);
		if (v) CFRelease(v);
		if (l) CFRelease(l);
		CFRelease(cr);
		CFRelease(cm);
		CFRelease(ce);
		CFRelease(r);
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
