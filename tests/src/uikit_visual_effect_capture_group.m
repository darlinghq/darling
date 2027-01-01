// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Private +[UIVisualEffect _effectCopyingFromCaptureGroup:] class method:
// selector registration, encodings, capture-group retention/release, copy
// behavior, UIVisualEffectView integration, and subclass return type.

#import <UIKit/UIKit.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface UIVisualEffect (TestCaptureGroup)
+ (instancetype)_effectCopyingFromCaptureGroup:(nullable id)captureGroup;
- (nullable id)_captureGroup;
@end

@interface TestVisualEffectSubclass : UIVisualEffect
@end

@implementation TestVisualEffectSubclass
@end

static int failures = 0;

static void expect(int cond, const char *what)
{
	printf("%s: %s\n", cond ? "ok" : "FAIL", what);
	if (!cond) failures++;
}

int main(void)
{
	@autoreleasepool {
		SEL factory = @selector(_effectCopyingFromCaptureGroup:);
		expect([UIVisualEffect respondsToSelector:factory], "UIVisualEffect responds to _effectCopyingFromCaptureGroup:");
		expect([TestVisualEffectSubclass respondsToSelector:factory], "subclass inherits _effectCopyingFromCaptureGroup:");

		Method cm = class_getClassMethod([UIVisualEffect class], factory);
		expect(cm != NULL, "class method registered");
		if (cm) {
			char ret[8] = {0}, arg[8] = {0};
			method_getReturnType(cm, ret, sizeof(ret));
			expect(strcmp(ret, @encode(id)) == 0, "factory returns id");
			expect(method_getNumberOfArguments(cm) == 3, "factory takes 1 explicit arg");
			method_getArgumentType(cm, 2, arg, sizeof(arg));
			expect(strcmp(arg, @encode(id)) == 0, "factory arg is id");
		}

		SEL getter = @selector(_captureGroup);
		expect([UIVisualEffect instancesRespondToSelector:getter], "UIVisualEffect responds to _captureGroup");
		expect([TestVisualEffectSubclass instancesRespondToSelector:getter], "subclass inherits _captureGroup");

		Method im = class_getInstanceMethod([UIVisualEffect class], getter);
		expect(im != NULL, "instance method _captureGroup registered");
		if (im) {
			char ret[8] = {0};
			method_getReturnType(im, ret, sizeof(ret));
			expect(strcmp(ret, @encode(id)) == 0, "getter returns id");
			expect(method_getNumberOfArguments(im) == 2, "getter takes 0 explicit args");
		}

		if ([UIVisualEffect respondsToSelector:factory] && [UIVisualEffect instancesRespondToSelector:getter]) {
			UIVisualEffect *nilEffect = [UIVisualEffect _effectCopyingFromCaptureGroup:nil];
			expect(nilEffect != nil && [nilEffect isKindOfClass:[UIVisualEffect class]], "nil captureGroup returns UIVisualEffect");
			expect([nilEffect _captureGroup] == nil, "nil captureGroup stores nil");

			NSObject *g1 = [[NSObject alloc] init];
			NSObject *g2 = [[NSObject alloc] init];
			UIVisualEffect *e1 = [UIVisualEffect _effectCopyingFromCaptureGroup:g1];
			UIVisualEffect *e2 = [UIVisualEffect _effectCopyingFromCaptureGroup:g2];
			expect(e1 != nil && e2 != nil && e1 != e2, "factory returns distinct instances");
			expect([e1 _captureGroup] == g1 && [e2 _captureGroup] == g2, "distinct effects keep independent capture groups");

			__weak NSObject *weakGroup = nil;
			@autoreleasepool {
				__attribute__((objc_precise_lifetime)) UIVisualEffect *effect = nil;
				__attribute__((objc_precise_lifetime)) UIVisualEffect *copied = nil;
				@autoreleasepool {
					NSObject *group = [[NSObject alloc] init];
					weakGroup = group;
					effect = [UIVisualEffect _effectCopyingFromCaptureGroup:group];
					expect(effect != nil && [effect _captureGroup] == group, "non-nil captureGroup is stored");

					copied = [effect copy];
					expect(copied == effect && [copied _captureGroup] == group, "copy preserves effect and captureGroup");
				}
				expect(weakGroup != nil, "effect retains captureGroup while alive");
				copied = nil;
				effect = nil;
			}
			expect(weakGroup == nil, "deallocating effect releases captureGroup");

			__weak NSObject *weakVevGroup = nil;
			@autoreleasepool {
				__attribute__((objc_precise_lifetime)) UIVisualEffectView *vev = nil;
				@autoreleasepool {
					NSObject *group = [[NSObject alloc] init];
					weakVevGroup = group;
					UIVisualEffect *effect = [UIVisualEffect _effectCopyingFromCaptureGroup:group];
					vev = [[UIVisualEffectView alloc] initWithEffect:[UIBlurEffect effectWithStyle:UIBlurEffectStyleDark]];
					expect([vev backgroundColor] != nil, "blur effect sets backdrop color");
					[vev setEffect:effect];
					expect([vev effect] == effect, "UIVisualEffectView accepts capture-group effect");
					expect([vev backgroundColor] == nil, "capture-group effect clears blur backdrop");
				}
				expect(weakVevGroup != nil, "UIVisualEffectView retains capture-group effect");
				vev = nil;
			}
			expect(weakVevGroup == nil, "deallocating UIVisualEffectView releases captureGroup");

			TestVisualEffectSubclass *sub = [TestVisualEffectSubclass _effectCopyingFromCaptureGroup:@"grp"];
			expect(sub != nil && [sub isKindOfClass:[TestVisualEffectSubclass class]]
				&& [[sub _captureGroup] isEqual:@"grp"], "subclass factory returns subclass instance");
		}

		printf("%s\n", failures == 0 ? "PASS" : "FAILED");
		fflush(stdout);
		return failures == 0 ? 0 : 1;
	}
}
