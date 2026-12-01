/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <AddressBook/ABMultiValue.h>

// GUESS: the documentation text I used does not state what a multi-value without entries answers. DEVONthink's address book import
// plugin binds the class, and without it the plugin does not load. This class has no entries: the count is 0, an index raises
// NSRangeException (as an array does), an identifier is not found (NSNotFound, nil) and there is no primary identifier.
@implementation ABMultiValue

- (NSUInteger) count
{
    return 0;
}

- (void) _raiseForIndex: (NSUInteger) index
{
    [NSException raise: NSRangeException
                format: @"*** -[%@ %@]: index %lu beyond bounds for an empty multi-value", [self class],
                        NSStringFromSelector(_cmd), (unsigned long) index];
}

- (id) valueAtIndex: (NSUInteger) index
{
    [self _raiseForIndex: index];
    return nil;
}

- (NSString *) labelAtIndex: (NSUInteger) index
{
    [self _raiseForIndex: index];
    return nil;
}

- (NSString *) identifierAtIndex: (NSUInteger) index
{
    [self _raiseForIndex: index];
    return nil;
}

- (NSUInteger) indexForIdentifier: (NSString *) identifier
{
    return NSNotFound;
}

- (id) valueForIdentifier: (NSString *) identifier
{
    return nil;
}

- (NSString *) labelForIdentifier: (NSString *) identifier
{
    return nil;
}

- (NSString *) primaryIdentifier
{
    return nil;
}

@end
