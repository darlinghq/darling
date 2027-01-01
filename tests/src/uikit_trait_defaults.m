// Copyright (C) 2026 Lubos Dolezel
//
// CFLAGS: -framework UIKit -framework Foundation -framework CoreGraphics
//
// A trait set to its default counts as unspecified in a trait collection, but trait overrides keep it. The expectations hold on
// macOS 26.7.3 (Mac Catalyst). Needs a display.

#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;

#define CHECK(condition, what) \
	do { \
		if (!(condition)) { \
			printf("FAIL line %d: %s\n", __LINE__, what); \
			failures++; \
		} \
	} while (0)

@interface IntegerTrait : NSObject <UINSIntegerTraitDefinition>
@end
@implementation IntegerTrait
+ (NSInteger)defaultValue { return 5; }
@end

@interface FloatTrait : NSObject <UICGFloatTraitDefinition>
@end
@implementation FloatTrait
+ (CGFloat)defaultValue { return 2.5; }
@end

@interface ObjectTrait : NSObject <UIObjectTraitDefinition>
@end
@implementation ObjectTrait
+ (id<NSObject>)defaultValue { return @"d"; }
@end

static UITraitCollection *merge(UITraitCollection *first, UITraitCollection *second)
{
	return [UITraitCollection traitCollectionWithTraitsFromCollections:@[first, second]];
}

static BOOL isEmpty(UITraitCollection *traits)
{
	UITraitCollection *empty = [[UITraitCollection alloc] init];
	return [traits isEqual:empty] && [[traits changedTraitsFromTraitCollection:empty] count] == 0;
}

int main(void)
{
	@autoreleasepool {
		Class weight = [UITraitLegibilityWeight class], integer = [IntegerTrait class];
		UITraitCollection *empty = [[UITraitCollection alloc] init];
		UITraitCollection *bold = [UITraitCollection traitCollectionWithLegibilityWeight:UILegibilityWeightBold];
		UITraitCollection *plain = [UITraitCollection traitCollectionWithLegibilityWeight:UILegibilityWeightUnspecified];
		UITraitMutations clear = ^(id<UIMutableTraits> traits) { traits.legibilityWeight = UILegibilityWeightUnspecified; };
		CHECK(isEmpty(plain), "factory");
		CHECK([merge(bold, plain) legibilityWeight] == UILegibilityWeightBold, "merged unspecified value");
		CHECK(isEmpty([empty traitCollectionByModifyingTraits:clear]), "set on an empty collection");
		CHECK(isEmpty([bold traitCollectionByModifyingTraits:clear]), "set over a value");
		CHECK(isEmpty([UITraitCollection traitCollectionWithNSIntegerValue:-1 forTrait:weight]), "by value");
		CHECK(isEmpty([bold traitCollectionByReplacingNSIntegerValue:-1 forTrait:weight]), "replaced");

		UITraitCollection *seven = [UITraitCollection traitCollectionWithNSIntegerValue:7 forTrait:integer];
		UITraitCollection *five = [UITraitCollection traitCollectionWithNSIntegerValue:5 forTrait:integer];
		CHECK(!isEmpty(seven) && isEmpty(five), "integer trait");
		CHECK([merge(seven, five) valueForNSIntegerTrait:integer] == 7, "merged integer default");
		CHECK(isEmpty([UITraitCollection traitCollectionWithCGFloatValue:2.5 forTrait:[FloatTrait class]]), "number default");
		CHECK(!isEmpty([UITraitCollection traitCollectionWithCGFloatValue:7 forTrait:[FloatTrait class]]), "number");
		CHECK(isEmpty([UITraitCollection traitCollectionWithObject:[NSMutableString stringWithString:@"d"]
		                                                 forTrait:[ObjectTrait class]]), "object default");
		CHECK(!isEmpty([UITraitCollection traitCollectionWithObject:@"x" forTrait:[ObjectTrait class]]), "object");

		UIView *outer = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 9, 9)];
		UIView *inner = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 5, 5)];
		[outer addSubview:inner];
		[outer.traitOverrides setNSIntegerValue:7 forTrait:integer];
		outer.traitOverrides.legibilityWeight = UILegibilityWeightBold;
		[outer updateTraitsIfNeeded];
		[inner updateTraitsIfNeeded];
		CHECK([inner.traitCollection valueForNSIntegerTrait:integer] == 7
		    && inner.traitCollection.legibilityWeight == UILegibilityWeightBold, "inherited");
		CHECK(![inner.traitOverrides containsTrait:integer], "no override");
		[inner.traitOverrides setNSIntegerValue:5 forTrait:integer];
		inner.traitOverrides.legibilityWeight = UILegibilityWeightUnspecified;
		[inner updateTraitsIfNeeded];
		CHECK([inner.traitCollection valueForNSIntegerTrait:integer] == 5
		    && inner.traitCollection.legibilityWeight == UILegibilityWeightUnspecified, "overridden with the default");
		CHECK([inner.traitOverrides containsTrait:integer] && [inner.traitOverrides containsTrait:weight], "override");
	}
	printf(failures == 0 ? "PASS\n" : "%d checks failed\n", failures);
	return failures == 0 ? 0 : 1;
}
