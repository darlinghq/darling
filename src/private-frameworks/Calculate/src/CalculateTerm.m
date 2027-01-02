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

@implementation CalculateTerm

@synthesize result = _result, decimalValue = _decimalValue, value = _value;
@synthesize forceScientificNotation = _forceScientificNotation, units = _units;

+ (id)termWithValue:(NSNumber *)value units:(NSArray *)units result:(CalculateResult *)result {
    CalculateTerm *term = [[self alloc] init];
    term->_value = value;
    term->_units = [units copy];
    term->_result = result;
    return term;
}

- (id)init {
    return [super init];
}

- (id)numberFormatter {
    return _result.numberFormatter;
}

- (id)locale {
    return _result.locales.firstObject;
}

- (CalculateUnit *)primaryUnit {
    CALC_UNIMPLEMENTED(); // GUESS: the first unit is taken as the primary one.
    return _units.firstObject;
}

- (double)_valueWithoutIrrelevantDecimals {
    CALC_UNIMPLEMENTED(); // GUESS: the decimal trimming rule is unknown, so the value is returned as is.
    return _value.doubleValue;
}

- (NSString *)formattedValue {
    if (!_value) return nil;
    NSNumberFormatter *formatter = self.numberFormatter ?: [CalculateResult defaultNumberFormatter:_result.locales];
    return [formatter stringFromNumber:_value];
}

- (NSString *)formattedResult {
    CALC_UNIMPLEMENTED(); // GUESS: separator and unit placement.
    NSString *unit = self.formattedUnit;
    return unit.length ? [NSString stringWithFormat:@"%@ %@", self.formattedValue, unit] : self.formattedValue;
}

- (NSString *)formattedUnit {
    CALC_UNIMPLEMENTED(); // GUESS: exponents and numerator/denominator layout are not rendered.
    NSMutableArray *names = [NSMutableArray array];
    for (CalculateUnit *unit in _units) [names addObject:unit.shortName ?: unit.name];
    return [names componentsJoinedByString:@" "];
}

- (NSString *)description {
    CALC_UNIMPLEMENTED(); // GUESS: Apple's description format is unknown.
    return [NSString stringWithFormat:@"<%@: %@ %@>", NSStringFromClass([self class]), _value, _units];
}

- (BOOL)isEqual:(id)other {
    if (other == self) return YES;
    if (![other isKindOfClass:[CalculateTerm class]]) return NO;
    CalculateTerm *term = other;
    return (_value == term->_value || [_value isEqual:term->_value]) && (_units == term->_units || [_units isEqual:term->_units]);
}

- (NSUInteger)hash {
    return _value.hash;
}

- (NSInteger)compare:(id)other {
    if (![other isKindOfClass:[CalculateTerm class]]) {
        CALC_UNIMPLEMENTED(); // GUESS: ordering against foreign operands.
        return 0;
    }
    NSNumber *rhs = ((CalculateTerm *)other)->_value;
    if (!_value || !rhs) {
        CALC_UNIMPLEMENTED(); // GUESS: a term without a value sorts first.
        return _value == rhs ? NSOrderedSame : (_value ? NSOrderedDescending : NSOrderedAscending);
    }
    return [_value compare:rhs];
}

- (void)_setDecimalValue:(CalculateDecimal128)value { _decimalValue = value; }

- (BOOL)isCurrency { CALC_UNIMPLEMENTED(); return NO; }
- (id)resultContainingNumberFormatter { CALC_UNIMPLEMENTED(); return nil; }
- (id)emptyNumeratorString { CALC_UNIMPLEMENTED(); return nil; }
- (id)formattedResultBeforeNumberingSystem { CALC_UNIMPLEMENTED(); return nil; }
- (id)formattedUnitBeforeNumberingSystem { CALC_UNIMPLEMENTED(); return nil; }
- (id)formattedUnitReplacingFirstNumerator:(id)string { CALC_UNIMPLEMENTED(); return nil; }
- (id)formattedValueBeforeNumberingSystem { CALC_UNIMPLEMENTED(); return nil; }
- (void)getMaximumFractionDigits:(unsigned long long *)maximum minimumFractionDigits:(unsigned long long *)minimum { CALC_UNIMPLEMENTED(); }
- (void)getMaximumFractionDigits:(unsigned long long *)maximum minimumFractionDigits:(unsigned long long *)minimum
                        forValue:(CalculateDecimal128)value { CALC_UNIMPLEMENTED(); }
- (id)localizedNameForValue:(double)value locale:(id)locale retainingFormat:(BOOL)retain unit:(id)unit { CALC_UNIMPLEMENTED(); return nil; }
- (id)replaceNumberingSystem:(id)string { CALC_UNIMPLEMENTED(); return nil; }

@end
