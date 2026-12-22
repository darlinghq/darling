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

@implementation CalculateUnitCategory

@synthesize typeInfo = _typeInfo, collection = _collection, units = _units;

+ (id)categoryWithTypeInfo:(UnitTypeInfo *)typeInfo unitsInfo:(UnitsInfo *)unitsInfo collection:(CalculateUnitCollection *)collection {
    return [[self alloc] initWithTypeInfo:typeInfo unitsInfo:unitsInfo collection:collection];
}

- (id)initWithTypeInfo:(UnitTypeInfo *)typeInfo unitsInfo:(UnitsInfo *)unitsInfo collection:(CalculateUnitCollection *)collection {
    if ((self = [super init])) {
        _typeInfo = typeInfo;
        _collection = collection;
        // GUESS: units are derived from unitsInfo, an opaque class; none are created.
    }
    return self;
}

- (id)locale { return _collection.locales.firstObject; }

- (BOOL)contains:(id)unit { return [_units containsObject:unit]; }

- (id)findUnitWithName:(NSString *)name {
    for (CalculateUnit *unit in _units) {
        if ([unit.name isEqualToString:name]) return unit;
    }
    return nil;
}

- (NSString *)name { CALC_UNIMPLEMENTED(); return nil; }
- (NSString *)displayName { CALC_UNIMPLEMENTED(); return nil; }
- (unsigned long long)unitType { CALC_UNIMPLEMENTED(); return 0; }
- (CalculateUnit *)preferredFromUnit { CALC_UNIMPLEMENTED(); return nil; }
- (CalculateUnit *)preferredToUnit { CALC_UNIMPLEMENTED(); return nil; }
- (id)preferredUnits { CALC_UNIMPLEMENTED(); return nil; }
- (id)findUnitsWithQuery:(NSString *)query { CALC_UNIMPLEMENTED(); return nil; }
- (void)_findPreferredSIUnit:(CalculateUnit *__autoreleasing *)si metric:(CalculateUnit *__autoreleasing *)metric
                          US:(CalculateUnit *__autoreleasing *)us UK:(CalculateUnit *__autoreleasing *)uk {
    CALC_UNIMPLEMENTED();
}

@end

@implementation CalculateUnitCollection

@synthesize categories = _categories, locales = _locales;

+ (id)collectionWithLocales:(NSArray *)locales {
    return [[self alloc] initWithLocales:locales];
}

+ (id)expectedCategoryNames {
    CALC_UNIMPLEMENTED(); // GUESS: the category name list is data from the unit tables.
    return nil;
}

- (id)init {
    return [self initWithLocales:nil];
}

- (id)initWithLocales:(NSArray *)locales {
    if ((self = [super init])) {
        _locales = [locales copy];
        CALC_UNIMPLEMENTED(); // GUESS: the unit tables are not available, so the collection has no categories.
        _categories = @[];
    }
    return self;
}

- (id)findCategoryWithName:(NSString *)name {
    for (CalculateUnitCategory *category in _categories) {
        if ([category.name isEqualToString:name]) return category;
    }
    return nil;
}

- (id)findUnitWithName:(NSString *)name {
    for (CalculateUnitCategory *category in _categories) {
        id unit = [category findUnitWithName:name];
        if (unit) return unit;
    }
    return nil;
}

@end
