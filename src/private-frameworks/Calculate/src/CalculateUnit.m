/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <Calculate/CalculateObjC.h>
#import "CalculateInternal.h"

@implementation CalculateUnit

@synthesize category = _category, displayNames = _displayNames, displayNamesLocale = _displayNamesLocale;
@synthesize displayName = _displayName, shortName = _shortName, unitInfo = _unitInfo, nextSmallest = _nextSmallest;
@synthesize name = _name, exponent = _exponent, unitType = _unitType;

+ (id)localizedNameForValue:(double)value locale:(id)locale retainingFormat:(BOOL)retain unitFormat:(unsigned long long)unitFormat
                   unitType:(unsigned long long)unitType name:(id)name {
    CALC_UNIMPLEMENTED(); // GUESS: the localization tables are not available.
    return nil;
}

+ (id)unitWithID:(int)unitID unitsInfo:(UnitsInfo *)unitsInfo exponent:(int)exponent {
    CALC_UNIMPLEMENTED(); // GUESS: UnitsInfo is an opaque class.
    return nil;
}

- (NSString *)compactName {
    CALC_UNIMPLEMENTED(); // GUESS: compact falls back to the full name.
    return _shortName ?: _name;
}

- (BOOL)isNumerator {
    CALC_UNIMPLEMENTED(); // GUESS: sign of the exponent.
    return _exponent > 0;
}

- (BOOL)isDenominator {
    CALC_UNIMPLEMENTED(); // GUESS: sign of the exponent.
    return _exponent < 0;
}
- (id)locale { return _displayNamesLocale; }

- (NSString *)description {
    CALC_UNIMPLEMENTED(); // GUESS: Apple's description format is unknown.
    return _name;
}

- (BOOL)isEqual:(id)other {
    if (other == self) return YES;
    if (![other isKindOfClass:[CalculateUnit class]]) return NO;
    CalculateUnit *unit = other;
    return _exponent == unit->_exponent && (_name == unit->_name || [_name isEqual:unit->_name]);
}

- (NSUInteger)hash {
    return _name.hash ^ (NSUInteger)_exponent;
}

- (NSInteger)compare:(id)other {
    if (![other isKindOfClass:[CalculateUnit class]]) {
        CALC_UNIMPLEMENTED(); // GUESS: ordering against foreign operands.
        return 0;
    }
    return [_name compare:((CalculateUnit *)other)->_name];
}

- (BOOL)contains:(id)other { CALC_UNIMPLEMENTED(); return NO; }
- (BOOL)isBaseUnit { CALC_UNIMPLEMENTED(); return NO; }
- (BOOL)isPreferredUnit { CALC_UNIMPLEMENTED(); return NO; }
- (BOOL)formatNextSmallest { CALC_UNIMPLEMENTED(); return NO; }
- (id)localizedNameForFormat:(unsigned long long)format { CALC_UNIMPLEMENTED(); return nil; }
- (id)localizedNameForValue:(double)value locale:(id)locale retainingFormat:(BOOL)retain unitFormat:(unsigned long long)unitFormat {
    CALC_UNIMPLEMENTED();
    return nil;
}

@end
