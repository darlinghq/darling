/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#import <RunningBoardServices/RunningBoardServices.h>
#import <Foundation/NSString.h>

@implementation RBSGrant
@end

// Equality, hash, description, coding and the accessors for the stored values
// are not declared by the interface; see the probe data in the pull request.
@implementation RBSHereditaryGrant

+ (instancetype)grantWithNamespace:(NSString *)endowmentNamespace
                 sourceEnvironment:(NSString *)sourceEnvironment
                        attributes:(NSArray<RBSAttribute *> *)attributes
{
	RBSHereditaryGrant *grant = [[[self alloc] init] autorelease];
	grant->_endowmentNamespace = [endowmentNamespace copy];
	grant->_sourceEnvironment = [sourceEnvironment copy];
	grant->_attributes = [attributes copy];
	return grant;
}

- (void)dealloc
{
	[_endowmentNamespace release];
	[_sourceEnvironment release];
	[_attributes release];
	[super dealloc];
}
@end
