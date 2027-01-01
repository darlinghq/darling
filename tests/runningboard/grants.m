/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */
// Checks only the declared contract: class hierarchy, the factory method and
// observer registration. Behaviour that needs probe data is not asserted.
#import <Foundation/NSArray.h>
#import <Foundation/NSError.h>
#import <Foundation/NSObject.h>
#import <Foundation/NSString.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <unistd.h>

@interface NSObject (RunningBoardGrantFixture)
+ (id)targetWithPid:(pid_t)pid;
+ (id)attributeWithDomain:(NSString *)domain name:(NSString *)name;
+ (id)grantWithNamespace:(NSString *)endowmentNamespace sourceEnvironment:(NSString *)sourceEnvironment
              attributes:(NSArray *)attributes;
- (id)initWithExplanation:(NSString *)explanation target:(id)target attributes:(NSArray *)attributes;
- (void)addObserver:(id)observer;
- (void)removeObserver:(id)observer;
- (void)invalidate;
@end

@interface GrantTestObserver : NSObject
@end
@implementation GrantTestObserver
- (void)assertionWillInvalidate:(id)assertion {}
- (void)assertion:(id)assertion didInvalidateWithError:(NSError *)error {}
@end

#define CHECK(code, cond) do { if (!(cond)) { fprintf(stderr, "check %d failed: %s\n", code, #cond); return code; } } while (0)

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/Library/PrivateFrameworks/RunningBoardServices.framework/Versions/A/RunningBoardServices", RTLD_NOW)) {
			fprintf(stderr, "%s\n", dlerror());
			return 2;
		}

		Class attributeClass = NSClassFromString(@"RBSAttribute");
		Class grantClass = NSClassFromString(@"RBSGrant");
		Class hereditaryClass = NSClassFromString(@"RBSHereditaryGrant");
		CHECK(3, grantClass && hereditaryClass);
		CHECK(4, class_getSuperclass(grantClass) == attributeClass);
		CHECK(5, class_getSuperclass(hereditaryClass) == grantClass);

		id domain = [NSClassFromString(@"RBSDomainAttribute") attributeWithDomain:@"com.apple.common" name:@"Test"];
		id grant = [hereditaryClass grantWithNamespace:@"test.namespace" sourceEnvironment:@"env"
		                                    attributes:@[domain]];
		CHECK(6, grant && [grant isKindOfClass:hereditaryClass] && [grant isKindOfClass:attributeClass]);
		CHECK(7, [hereditaryClass grantWithNamespace:@"test.namespace" sourceEnvironment:@"env" attributes:nil]);

		id target = [NSClassFromString(@"RBSTarget") targetWithPid:getpid()];
		id assertion = [[NSClassFromString(@"RBSAssertion") alloc] initWithExplanation:@"grant test" target:target
		                                                                    attributes:@[grant]];
		CHECK(8, assertion);
		GrantTestObserver *observer = [[GrantTestObserver alloc] init];
		[assertion addObserver:observer];
		[assertion removeObserver:observer];
		[assertion invalidate];
		puts("ok");
	}
	return 0;
}
