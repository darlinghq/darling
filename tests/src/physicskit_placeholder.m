// CFLAGS: -Isrc/private-frameworks/PhysicsKit/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework PhysicsKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The names of PhysicsKit that Xcode imports resolve, and nothing is simulated. */

#import <PhysicsKit/PhysicsKit.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	if (!ok) {
		fprintf(stderr, "FAIL: %s\n", what);
		++failures;
	}
}

@protocol UnknownMethods
+ (id)darlingUnknownClassMethod;
- (id)darlingUnknown:(id)first with:(id)second;
@end

/* Xcode's SpriteKit has classes that inherit from this one and call initializers that are not known. */
@interface PKPhysicsBody (Unknown)
- (id)initWithDarling:(id)first test:(id)second;
@end
@interface DerivedBody : PKPhysicsBody {
	int _value;
}
- (id)initDerived;
- (int)value;
@end
@implementation DerivedBody
- (id)initDerived
{
	if ((self = [super initWithDarling:nil test:nil]))
		_value = 7;
	return self;
}
- (int)value
{
	return _value;
}
@end

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	void *image = dlopen("/System/Library/PrivateFrameworks/PhysicsKit.framework/Versions/A/PhysicsKit", RTLD_NOW);
	if (!image) {
		fprintf(stderr, "FAIL: %s\n", dlerror());
		return 1;
	}

	static const char *const names[] = {
		"PKArrayFromCGPath", "PKCGPathCreateFromArray", "PKGet_INV_PTM_RATIO", "PKGet_PTM_RATIO",
		"PKPathCreateFromCGPathWithOptions", "_ZN6PKPath10createPathEv", "_ZN9PKCAether9EvaluatorC1EPKS_",
		"_ZNK9PKCAether9Evaluator14evalFieldsVec2EP17PKFieldSampleVec2i", "fieldRepresentedObject",
		"snoise2", "srdnoise3",
	};
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
		expect(dlsym(image, names[i]) != NULL, names[i]);

	__typeof__(&PKGet_PTM_RATIO) ratio = (__typeof__(&PKGet_PTM_RATIO))dlsym(image, "PKGet_PTM_RATIO");
	__typeof__(&PKGet_INV_PTM_RATIO) inverse = (__typeof__(&PKGet_INV_PTM_RATIO))dlsym(image, "PKGet_INV_PTM_RATIO");
	if (ratio && inverse)
		expect(ratio() != 0 && ratio() * inverse() == 1, "the ratios are not zero and are inverses");

	NSString *const classes[] = {
		@"PKPhysicsBody",
		@"PKPhysicsContact",
		@"PKPhysicsFieldCustomBlock",
		@"PKPhysicsFieldDrag",
		@"PKPhysicsFieldElectric",
		@"PKPhysicsFieldLinearGravity",
		@"PKPhysicsFieldMagnetic",
		@"PKPhysicsFieldNoise",
		@"PKPhysicsFieldRadialGravity",
		@"PKPhysicsFieldSpring",
		@"PKPhysicsFieldTurbulence",
		@"PKPhysicsFieldVelocity",
		@"PKPhysicsFieldVortex",
		@"PKPhysicsGrid",
		@"PKPhysicsJoint",
		@"PKPhysicsJointDistance",
		@"PKPhysicsJointPrismatic",
		@"PKPhysicsJointRevolute",
		@"PKPhysicsJointRope",
		@"PKPhysicsJointWeld",
		@"PKPhysicsWorld",
		@"PKRegion",
	};
	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); ++i) {
		Class cls = NSClassFromString(classes[i]);
		expect(cls != Nil, [classes[i] UTF8String]);
		id object = [[cls alloc] init];
		expect(object != nil, [classes[i] UTF8String]);
		expect([(id<UnknownMethods>)object darlingUnknown:@"a" with:@"b"] == nil, [classes[i] UTF8String]);
		expect([(Class<UnknownMethods>)cls darlingUnknownClassMethod] == nil, [classes[i] UTF8String]);
		[object release];
	}

	DerivedBody *derived = [[DerivedBody alloc] initDerived];
	expect([derived value] == 7, "a class can inherit from PKPhysicsBody");
	[derived release];

	printf("%s\n", failures ? "FAIL" : "PASS");
	[pool drain];
	return failures != 0;
}
