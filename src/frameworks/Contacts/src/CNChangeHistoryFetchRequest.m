/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <Contacts/CNChangeHistoryFetchRequest.h>

// 64-bit only, as the change history itself
#ifdef __LP64__

@implementation CNChangeHistoryFetchRequest

@synthesize startingToken = _startingToken;
@synthesize additionalContactKeyDescriptors = _additionalContactKeyDescriptors;
@synthesize shouldUnifyResults = _shouldUnifyResults;
@synthesize mutableObjects = _mutableObjects;
@synthesize includeGroupChanges = _includeGroupChanges;
@synthesize excludedTransactionAuthors = _excludedTransactionAuthors;

- (instancetype)init
{
	if ((self = [super init]))
		_shouldUnifyResults = YES;
	return self;
}

- (void)dealloc
{
	[_startingToken release];
	[_additionalContactKeyDescriptors release];
	[_excludedTransactionAuthors release];
	[super dealloc];
}

@end

#else

#pragma clang diagnostic ignored "-Wincomplete-implementation"

@implementation CNChangeHistoryFetchRequest
@end

#endif
