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

#import <Calculate/Calculate.h>
#import <Calculate/CalculateObjC.h>
#import <math.h>
#import "CalculateInternal.h"

// Ownership of trees (GUESS: the real rule is unknown). A tree built by initWithDouble: belongs to the result and is
// freed in dealloc whatever resultTree later points at; trees passed to resultWithResultTree:... or the setters stay
// owned by the caller.
static const void *kCalculateOwnedTreeKey = &kCalculateOwnedTreeKey;
static const void *kCalculateValueCacheKey = &kCalculateValueCacheKey;

// The numeric value of a result: its result tree, else its expression evaluated once and cached per expression text.
static BOOL CalculateResultValue(CalculateResult *result, double *out) {
    if (result.resultTree) {
        *out = result.resultTree->value;
        return YES;
    }
    NSString *expression = result.expression;
    if (!expression) return NO;
    NSArray *cached = objc_getAssociatedObject(result, kCalculateValueCacheKey);
    if (!cached || ![cached[0] isEqualToString:expression]) {
        double value;
        BOOL ok = CalculateEvaluate(expression.UTF8String, &value);
        cached = @[ [expression copy], ok ? (id)@(value) : (id)[NSNull null] ];
        objc_setAssociatedObject(result, kCalculateValueCacheKey, cached, OBJC_ASSOCIATION_RETAIN);
    }
    if (cached[1] == [NSNull null]) return NO;
    *out = [cached[1] doubleValue];
    return YES;
}

@implementation CalculateResult

@synthesize parent = _parent, parseTree = _parseTree, resultTree = _resultTree, localizeUnit = _localizeUnit;
@synthesize unitsInfo = _unitsInfo, typeInfo = _typeInfo, singleUnitID = _singleUnitID;
@synthesize variableLookups = _variableLookups, variableResultTrees = _variableResultTrees;
@synthesize variableResultTreesCount = _variableResultTreesCount, resolvedUnitFormats = _resolvedUnitFormats;
@synthesize numberingSystem = _numberingSystem, isSimpleVerticalMath = _isSimpleVerticalMath;
@synthesize expression = _expression, numberFormatter = _numberFormatter, locales = _locales;
@synthesize minimumFractionDigits = _minimumFractionDigits, autoScientificNotation = _autoScientificNotation;
@synthesize scientificNotationFormat = _scientificNotationFormat, unitFormat = _unitFormat, matchLocale = _matchLocale;
@synthesize flexibleFractionDigits = _flexibleFractionDigits, assumeDegrees = _assumeDegrees, isTrivial = _isTrivial;
@synthesize isPartialExpression = _isPartialExpression, unitType = _unitType, unitExponent = _unitExponent;
@synthesize terms = _terms, inputValueAndUnit = _inputValueAndUnit, conversions = _conversions;
@synthesize hasStaleCurrencyData = _hasStaleCurrencyData, synchronous = _synchronous;

+ (id)decimalNumberWithDecimal128:(CalculateDecimal128)value {
    CALC_UNIMPLEMENTED(); // GUESS: the Decimal128 word layout is unknown.
    return nil;
}

+ (id)defaultNumberFormatter:(NSArray *)locales {
    CALC_UNIMPLEMENTED(); // GUESS: Apple's default formatter settings are unknown.
    NSNumberFormatter *formatter = [[NSNumberFormatter alloc] init];
    formatter.numberStyle = NSNumberFormatterDecimalStyle;
    formatter.locale = locales.firstObject ?: [NSLocale currentLocale];
    formatter.maximumFractionDigits = 10; // GUESS: matches the 10 significant digits of CalculateExpression.
    return formatter;
}

+ (void)preferMeasurementSystemsForLocale:(id)locale preferred:(unsigned long long *)preferred fallback:(unsigned long long *)fallback {
    CALC_UNIMPLEMENTED(); // GUESS: the output encoding is unknown.
}

+ (id)resultWithResultTree:(TreeObject *)resultTree parseTree:(TreeObject *)parseTree locales:(NSArray *)locales
            numberFormatter:(NSNumberFormatter *)numberFormatter unitsInfo:(UnitsInfo *)unitsInfo unitType:(int)unitType
                unitExponent:(int)unitExponent expression:(NSString *)expression isTrivial:(BOOL)isTrivial
         isPartialExpression:(BOOL)isPartialExpression variableLookups:(NSMutableDictionary *)variableLookups
          variableResultTrees:(TreeObject **)variableResultTrees variableResultTreesCount:(int)variableResultTreesCount
           resolvedUnitFormats:(CalculateUnitFormats)resolvedUnitFormats forceResult:(BOOL)forceResult
                  assumeDegrees:(BOOL)assumeDegrees localizeUnit:(BOOL)localizeUnit unitFormat:(unsigned long long)unitFormat
                    matchLocale:(BOOL)matchLocale numberingSystem:(LocalizeNumberingSystem *)numberingSystem
          autoScientificNotation:(BOOL)autoScientificNotation scientificNotationFormat:(unsigned long long)scientificNotationFormat
         flexibleFractionDigits:(BOOL)flexibleFractionDigits isSimpleVerticalMath:(BOOL)isSimpleVerticalMath
          minimumFractionDigits:(int)minimumFractionDigits hasStaleCurrencyData:(BOOL)hasStaleCurrencyData {
    CalculateResult *result = [[self alloc] init];
    result->_resultTree = resultTree;
    result->_parseTree = parseTree;
    result->_locales = [locales copy];
    result->_numberFormatter = numberFormatter;
    result->_unitsInfo = unitsInfo;
    result->_unitType = (unsigned long long)unitType;
    result->_unitExponent = unitExponent;
    result->_expression = [expression copy];
    result->_isTrivial = isTrivial;
    result->_isPartialExpression = isPartialExpression;
    result->_variableLookups = variableLookups;
    result->_variableResultTrees = variableResultTrees;
    result->_variableResultTreesCount = variableResultTreesCount;
    result->_resolvedUnitFormats = resolvedUnitFormats;
    if (forceResult) CALC_UNIMPLEMENTED(); // GUESS: forceResult has no ivar, so it is dropped.
    result->_assumeDegrees = assumeDegrees;
    result->_localizeUnit = localizeUnit;
    result->_unitFormat = unitFormat;
    result->_matchLocale = matchLocale;
    result->_numberingSystem = numberingSystem;
    result->_autoScientificNotation = autoScientificNotation;
    result->_scientificNotationFormat = scientificNotationFormat;
    result->_flexibleFractionDigits = flexibleFractionDigits;
    result->_isSimpleVerticalMath = isSimpleVerticalMath;
    result->_minimumFractionDigits = minimumFractionDigits;
    result->_hasStaleCurrencyData = hasStaleCurrencyData;
    return result;
}

- (id)init {
    return [super init];
}

- (id)initWithDouble:(double)value {
    if ((self = [super init])) {
        TreeObject *tree = calloc(1, sizeof(TreeObject));
        tree->value = value;
        _resultTree = tree;
        objc_setAssociatedObject(self, kCalculateOwnedTreeKey, [NSValue valueWithPointer:tree], OBJC_ASSOCIATION_RETAIN);
    }
    return self;
}

- (void)dealloc {
    NSValue *owned = objc_getAssociatedObject(self, kCalculateOwnedTreeKey);
    if (owned) free(owned.pointerValue);
}

- (NSString *)formattedExpression {
    CALC_UNIMPLEMENTED(); // GUESS: Apple may localize operators and digits; the raw expression is returned.
    return _expression;
}

- (NSString *)formattedResult {
    double value;
    if (!CalculateResultValue(self, &value)) return nil;
    if (_autoScientificNotation || _flexibleFractionDigits || _numberingSystem || _terms.count || _inputValueAndUnit) {
        CALC_UNIMPLEMENTED(); // GUESS: scientific notation, flexible digits, numbering systems and units are not applied.
    }
    if (isnan(value)) {
        CALC_UNIMPLEMENTED(); // GUESS: spelling of the not-a-number text.
        return @"NaN";
    }
    NSNumberFormatter *formatter = _numberFormatter ?: [CalculateResult defaultNumberFormatter:_locales];
    if (_minimumFractionDigits > 0) {
        formatter = [formatter copy];
        formatter.minimumFractionDigits = _minimumFractionDigits;
        if (formatter.maximumFractionDigits < _minimumFractionDigits) formatter.maximumFractionDigits = _minimumFractionDigits;
    }
    return [formatter stringFromNumber:@(value)];
}

- (BOOL)isNaN {
    double value;
    return CalculateResultValue(self, &value) && isnan(value);
}

- (NSString *)description {
    CALC_UNIMPLEMENTED(); // GUESS: Apple's description format is unknown.
    return [NSString stringWithFormat:@"<%@: expression=%@ result=%@>", NSStringFromClass([self class]), _expression, [self formattedResult]];
}

- (BOOL)isEqual:(id)other {
    if (other == self) return YES;
    if (![other isKindOfClass:[CalculateResult class]]) return NO;
    double a, b;
    if (!CalculateResultValue(self, &a) || !CalculateResultValue(other, &b)) return NO;
    return a == b || (isnan(a) && isnan(b));
}

- (NSUInteger)hash {
    double value;
    return CalculateResultValue(self, &value) ? [@(value) hash] : 0;
}

- (NSInteger)compare:(id)other {
    double a, b;
    if (![other isKindOfClass:[CalculateResult class]] || !CalculateResultValue(self, &a) || !CalculateResultValue(other, &b)) {
        CALC_UNIMPLEMENTED(); // GUESS: ordering of valueless or foreign operands.
        return 0;
    }
    return a < b ? NSOrderedAscending : (a > b ? NSOrderedDescending : NSOrderedSame);
}

- (void)_setExpression:(NSString *)expression { _expression = [expression copy]; }
- (void)_setConversions:(NSArray *)conversions { _conversions = conversions; }
- (void)_setInputValueAndUnit:(CalculateResult *)inputValueAndUnit { _inputValueAndUnit = inputValueAndUnit; }
- (void)_setTerms:(NSArray *)terms { _terms = terms; }

- (TreeObject *)convertedTree:(id)tree from:(id)from needsUpdate:(BOOL *)needsUpdate { CALC_UNIMPLEMENTED(); return NULL; }
- (TreeObject *)convertedTree:(id)tree needsUpdate:(BOOL *)needsUpdate { CALC_UNIMPLEMENTED(); return NULL; }
- (id)availableConversions { CALC_UNIMPLEMENTED(); return nil; }
- (id)bestConversion { CALC_UNIMPLEMENTED(); return nil; }
- (id)conversionsForMetric:(BOOL)metric US:(BOOL)us UK:(BOOL)uk { CALC_UNIMPLEMENTED(); return nil; }
- (id)convertedTo:(id)unit { CALC_UNIMPLEMENTED(); return nil; }
- (id)convertedTo:(id)unit from:(id)from { CALC_UNIMPLEMENTED(); return nil; }
- (void)enableMeasurementSystemsForLocale:(id)locale metric:(BOOL *)metric US:(BOOL *)us UK:(BOOL *)uk { CALC_UNIMPLEMENTED(); }
- (CalculateGraphableFunction)graphableFunction { CALC_UNIMPLEMENTED(); return nil; }
- (CalculateGraphableFunction)graphableFunction2D { CALC_UNIMPLEMENTED(); return nil; }
- (CalculateGraphableFunction)graphableFunction3D { CALC_UNIMPLEMENTED(); return nil; }
- (CalculateGraphableFunction)graphableFunctionFor:(id)variable { CALC_UNIMPLEMENTED(); return nil; }
- (CalculateGraphableFunction)graphableFunction2DFor:(id)variable { CALC_UNIMPLEMENTED(); return nil; }
- (id)ignoringNaN { CALC_UNIMPLEMENTED(); return nil; }
- (BOOL)isAcceptableConversion:(TreeObject *)tree { CALC_UNIMPLEMENTED(); return NO; }
- (id)localizedConversions { CALC_UNIMPLEMENTED(); return nil; }
- (id)newUnit:(id)unit { CALC_UNIMPLEMENTED(); return nil; }
- (id)updateVariables:(id)variables { CALC_UNIMPLEMENTED(); return nil; }

@end
