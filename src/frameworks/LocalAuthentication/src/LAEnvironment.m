/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <LocalAuthentication/LAEnvironment.h>

// Darling cannot verify a user (see LAContext.m), so the password is neither set nor usable, and there is no
// biometric sensor and no companion device. That never changes: one object of each kind is enough.
static id sharedInstance(Class cls, id *slot)
{
	@synchronized (cls) {
		if (*slot == nil) {
			*slot = [[cls alloc] init];
		}
	}
	return *slot;
}

@implementation LAEnvironmentMechanism

- (BOOL)isUsable
{
	return NO;
}

- (NSString *)localizedName
{
	return @"";
}

- (NSString *)iconSystemName
{
	return @"";
}

@end

@implementation LAEnvironmentMechanismUserPassword

- (BOOL)isSet
{
	return NO;
}

// The name and the icon are the ones macOS 26.7.3 answers.
- (NSString *)localizedName
{
	return @"User Password";
}

- (NSString *)iconSystemName
{
	return @"lock.shield";
}

@end

@implementation LAEnvironmentState

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

- (LAEnvironmentMechanismBiometry *)biometry
{
	return nil;
}

- (LAEnvironmentMechanismUserPassword *)userPassword
{
	static id password;

	return sharedInstance([LAEnvironmentMechanismUserPassword class], &password);
}

- (NSArray *)companions
{
	return @[];
}

- (NSArray *)allMechanisms
{
	return @[ [self userPassword] ];
}

@end

@implementation LAEnvironment

+ (LAEnvironment *)currentUser
{
	static id environment;

	return sharedInstance([LAEnvironment class], &environment);
}

- (LAEnvironmentState *)state
{
	static id state;

	return sharedInstance([LAEnvironmentState class], &state);
}

// The state never changes, so there is nothing to tell an observer.
- (void)addObserver:(id<LAEnvironmentObserver>)observer
{
}

- (void)removeObserver:(id<LAEnvironmentObserver>)observer
{
}

@end
