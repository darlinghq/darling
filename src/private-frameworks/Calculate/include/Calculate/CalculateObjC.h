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

#ifndef CALCULATE_OBJC_H
#define CALCULATE_OBJC_H

#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>

// Option keys. NS_TYPED_EXTENSIBLE_ENUM makes Swift import them as CalculateKey members.
// GUESS: the strings of these 15 keys are unprobed and assumed equal to their names; they need Mac
// probe P13 (AllowConversions, AllowCurrencyConversions, AllowUnits, AutoScientificNotation, Engine,
// ExpectedUnitTypes, FlexibleFractionDigits, ForceResult, Format, IgnoreProbableSearches,
// LocalizeUnit, MatchLocale, MaximumConversions, PreferMixedUnits, UnitFormat).
typedef NSString *CalculateKey NS_TYPED_EXTENSIBLE_ENUM;
extern CalculateKey const CalculateKeyAllowConversions;
extern CalculateKey const CalculateKeyAllowCurrencyConversions;
extern CalculateKey const CalculateKeyAllowEqualSign;
extern CalculateKey const CalculateKeyAllowPartialExpressions;
extern CalculateKey const CalculateKeyAllowStaleCurrencyConversions;
extern CalculateKey const CalculateKeyAllowUnits;
extern CalculateKey const CalculateKeyAssumeDegrees;
extern CalculateKey const CalculateKeyAutoScientificNotation;
extern CalculateKey const CalculateKeyConvertTrivial;
extern CalculateKey const CalculateKeyEngine;
extern CalculateKey const CalculateKeyExpectedUnitTypes;
extern CalculateKey const CalculateKeyFlexibleFractionDigits;
extern CalculateKey const CalculateKeyForceResult;
extern CalculateKey const CalculateKeyFormat;
extern CalculateKey const CalculateKeyIgnoreProbableSearches;
extern CalculateKey const CalculateKeyLocales;
extern CalculateKey const CalculateKeyLocalizeUnit;
extern CalculateKey const CalculateKeyMatchLocale;
extern CalculateKey const CalculateKeyMaximumConversions;
extern CalculateKey const CalculateKeyNumberFormatter;
extern CalculateKey const CalculateKeyPreferMixedUnits;
extern CalculateKey const CalculateKeyScientificNotationFormat;
extern CalculateKey const CalculateKeyUnitFormat;
extern CalculateKey const CalculateKeyVariables;

// Only the field layout matters: it fixes the @encode strings the methods below must report.
struct UnitCount { int unit; int count; };
typedef struct TreeObject {
    int type;
    void (*function)(void);
    struct TreeObject *left;
    struct TreeObject *right;
    double value;
    struct { unsigned long long words[2]; } decimal;
    unsigned long long flags;
    struct UnitCount units[16];
    BOOL flagA, flagB, flagC, flagD;
    int extra;
} TreeObject;

typedef struct { unsigned long long w[2]; } CalculateDecimal128;
typedef id (^CalculateGraphableFunction)(void);
typedef struct { unsigned long long formats[17]; } CalculateUnitFormats;

@class UnitsInfo, UnitTypeInfo, UnitInfo, LocalizeNumberingSystem;
@class CalculateTerm, CalculateUnit, CalculateUnitCategory, CalculateUnitCollection;

@interface CalculateResult : NSObject {
    BOOL _autoScientificNotation, _matchLocale, _flexibleFractionDigits, _assumeDegrees, _isTrivial;
    BOOL _isPartialExpression, _hasStaleCurrencyData, _synchronous, _localizeUnit, _isSimpleVerticalMath;
    int _minimumFractionDigits, _unitExponent, _singleUnitID, _variableResultTreesCount;
    NSString *_expression;
    NSNumberFormatter *_numberFormatter;
    NSArray *_locales;
    unsigned long long _scientificNotationFormat, _unitFormat, _unitType;
    NSArray *_terms;
    CalculateResult *_inputValueAndUnit;
    NSArray *_conversions;
    __weak CalculateResult *_parent;
    TreeObject *_parseTree;
    TreeObject *_resultTree;
    UnitsInfo *_unitsInfo;
    UnitTypeInfo *_typeInfo;
    NSMutableDictionary *_variableLookups;
    TreeObject **_variableResultTrees;
    LocalizeNumberingSystem *_numberingSystem;
    CalculateUnitFormats _resolvedUnitFormats;
}
@property (nonatomic, weak) CalculateResult *parent;
@property (nonatomic) TreeObject *parseTree;
@property (nonatomic) TreeObject *resultTree;
@property (nonatomic) BOOL localizeUnit;
@property (nonatomic, strong) UnitsInfo *unitsInfo;
@property (nonatomic, strong) UnitTypeInfo *typeInfo;
@property (nonatomic) int singleUnitID;
@property (nonatomic, strong) NSMutableDictionary *variableLookups;
@property (nonatomic) TreeObject **variableResultTrees;
@property (nonatomic) int variableResultTreesCount;
@property (nonatomic) CalculateUnitFormats resolvedUnitFormats;
@property (nonatomic, strong) LocalizeNumberingSystem *numberingSystem;
@property (nonatomic) BOOL isSimpleVerticalMath;
@property (nonatomic, readonly) NSString *expression;
@property (nonatomic, readonly) NSString *formattedExpression;
@property (nonatomic, strong) NSNumberFormatter *numberFormatter;
@property (nonatomic, strong) NSArray *locales;
@property (nonatomic) int minimumFractionDigits;
@property (nonatomic) BOOL autoScientificNotation;
@property (nonatomic) unsigned long long scientificNotationFormat;
@property (nonatomic) unsigned long long unitFormat;
@property (nonatomic) BOOL matchLocale;
@property (nonatomic) BOOL flexibleFractionDigits;
@property (nonatomic, readonly) BOOL assumeDegrees;
@property (nonatomic, readonly) BOOL isTrivial;
@property (nonatomic, readonly) BOOL isPartialExpression;
@property (nonatomic, readonly) unsigned long long unitType;
@property (nonatomic, readonly) int unitExponent;
@property (nonatomic, readonly) NSString *formattedResult;
@property (nonatomic, readonly) NSArray *terms;
@property (nonatomic, readonly) CalculateResult *inputValueAndUnit;
@property (nonatomic, readonly) NSArray *conversions;
@property (nonatomic, readonly) BOOL hasStaleCurrencyData;
@property (nonatomic, readonly) CalculateGraphableFunction graphableFunction;
@property (nonatomic, readonly) CalculateGraphableFunction graphableFunction2D;
@property (nonatomic, readonly) CalculateGraphableFunction graphableFunction3D;
@property (nonatomic, readonly) BOOL isNaN;
@property (nonatomic) BOOL synchronous;

+ (id)decimalNumberWithDecimal128:(CalculateDecimal128)value;
+ (id)defaultNumberFormatter:(NSArray *)locales;
+ (void)preferMeasurementSystemsForLocale:(id)locale preferred:(unsigned long long *)preferred fallback:(unsigned long long *)fallback;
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
          minimumFractionDigits:(int)minimumFractionDigits hasStaleCurrencyData:(BOOL)hasStaleCurrencyData;

- (id)initWithDouble:(double)value;
- (NSInteger)compare:(id)other;
- (TreeObject *)convertedTree:(id)tree from:(id)from needsUpdate:(BOOL *)needsUpdate;
- (TreeObject *)convertedTree:(id)tree needsUpdate:(BOOL *)needsUpdate;
- (void)_setExpression:(NSString *)expression;
- (void)_setConversions:(NSArray *)conversions;
- (void)_setInputValueAndUnit:(CalculateResult *)inputValueAndUnit;
- (void)_setTerms:(NSArray *)terms;
- (id)availableConversions;
- (id)bestConversion;
- (id)conversionsForMetric:(BOOL)metric US:(BOOL)us UK:(BOOL)uk;
- (id)convertedTo:(id)unit;
- (id)convertedTo:(id)unit from:(id)from;
- (void)enableMeasurementSystemsForLocale:(id)locale metric:(BOOL *)metric US:(BOOL *)us UK:(BOOL *)uk;
- (CalculateGraphableFunction)graphableFunctionFor:(id)variable;
- (CalculateGraphableFunction)graphableFunction2DFor:(id)variable;
- (id)ignoringNaN;
- (BOOL)isAcceptableConversion:(TreeObject *)tree;
- (id)localizedConversions;
- (id)newUnit:(id)unit;
- (id)updateVariables:(id)variables;
@end

@interface CalculateTerm : NSObject {
    NSNumber *_value;
    NSArray *_units;
    __weak CalculateResult *_result;
    NSNumber *_forceScientificNotation;
    CalculateDecimal128 _decimalValue;
}
@property (nonatomic, weak) CalculateResult *result;
@property (nonatomic) CalculateDecimal128 decimalValue;
@property (nonatomic, strong) NSNumber *value;
@property (nonatomic, strong) NSNumber *forceScientificNotation;
@property (nonatomic, readonly) NSArray *units;
@property (nonatomic, readonly) NSString *formattedResult;
@property (nonatomic, readonly) NSString *formattedValue;
@property (nonatomic, readonly) NSString *formattedUnit;
@property (nonatomic, readonly) CalculateUnit *primaryUnit;

+ (id)termWithValue:(NSNumber *)value units:(NSArray *)units result:(CalculateResult *)result;
- (id)locale;
- (NSInteger)compare:(id)other;
- (id)numberFormatter;
- (BOOL)isCurrency;
- (double)_valueWithoutIrrelevantDecimals;
- (id)resultContainingNumberFormatter;
- (void)_setDecimalValue:(CalculateDecimal128)value;
- (id)emptyNumeratorString;
- (id)formattedResultBeforeNumberingSystem;
- (id)formattedUnitBeforeNumberingSystem;
- (id)formattedUnitReplacingFirstNumerator:(id)string;
- (id)formattedValueBeforeNumberingSystem;
- (void)getMaximumFractionDigits:(unsigned long long *)maximum minimumFractionDigits:(unsigned long long *)minimum;
- (void)getMaximumFractionDigits:(unsigned long long *)maximum minimumFractionDigits:(unsigned long long *)minimum forValue:(CalculateDecimal128)value;
- (id)localizedNameForValue:(double)value locale:(id)locale retainingFormat:(BOOL)retain unit:(id)unit;
- (id)replaceNumberingSystem:(id)string;
@end

@interface CalculateUnit : NSObject {
    int _exponent;
    NSString *_name, *_displayName, *_shortName;
    unsigned long long _unitType;
    __weak CalculateUnitCategory *_category;
    CalculateUnit *_nextSmallest;
    NSString *_displayNames;
    NSLocale *_displayNamesLocale;
    UnitInfo *_unitInfo;
}
@property (nonatomic, weak) CalculateUnitCategory *category;
@property (nonatomic, strong) NSString *displayNames;
@property (nonatomic, strong) NSLocale *displayNamesLocale;
@property (nonatomic, strong) NSString *displayName;
@property (nonatomic, strong) NSString *shortName;
@property (nonatomic, strong) UnitInfo *unitInfo;
@property (nonatomic, strong) CalculateUnit *nextSmallest;
@property (nonatomic, readonly) NSString *name;
@property (nonatomic, readonly) NSString *compactName;
@property (nonatomic, readonly) int exponent;
@property (nonatomic, readonly) unsigned long long unitType;
@property (nonatomic, readonly) BOOL isBaseUnit;
@property (nonatomic, readonly) BOOL isPreferredUnit;
@property (nonatomic, readonly) BOOL formatNextSmallest;

+ (id)localizedNameForValue:(double)value locale:(id)locale retainingFormat:(BOOL)retain unitFormat:(unsigned long long)unitFormat
                   unitType:(unsigned long long)unitType name:(id)name;
+ (id)unitWithID:(int)unitID unitsInfo:(UnitsInfo *)unitsInfo exponent:(int)exponent;
- (BOOL)contains:(id)other;
- (id)locale;
- (NSInteger)compare:(id)other;
- (BOOL)isDenominator;
- (BOOL)isNumerator;
- (id)localizedNameForFormat:(unsigned long long)format;
- (id)localizedNameForValue:(double)value locale:(id)locale retainingFormat:(BOOL)retain unitFormat:(unsigned long long)unitFormat;
@end

@interface CalculateUnitCategory : NSObject {
    NSArray *_units;
    UnitTypeInfo *_typeInfo;
    __weak CalculateUnitCollection *_collection;
}
@property (nonatomic, strong) UnitTypeInfo *typeInfo;
@property (nonatomic, weak) CalculateUnitCollection *collection;
@property (nonatomic, strong) NSArray *units;
@property (nonatomic, readonly) unsigned long long unitType;
@property (nonatomic, readonly) NSString *name;
@property (nonatomic, readonly) NSString *displayName;
@property (nonatomic, readonly) CalculateUnit *preferredFromUnit;
@property (nonatomic, readonly) CalculateUnit *preferredToUnit;

+ (id)categoryWithTypeInfo:(UnitTypeInfo *)typeInfo unitsInfo:(UnitsInfo *)unitsInfo collection:(CalculateUnitCollection *)collection;
- (BOOL)contains:(id)unit;
- (id)locale;
- (void)_findPreferredSIUnit:(CalculateUnit *__autoreleasing *)si metric:(CalculateUnit *__autoreleasing *)metric
                          US:(CalculateUnit *__autoreleasing *)us UK:(CalculateUnit *__autoreleasing *)uk;
- (id)findUnitWithName:(NSString *)name;
- (id)findUnitsWithQuery:(NSString *)query;
- (id)initWithTypeInfo:(UnitTypeInfo *)typeInfo unitsInfo:(UnitsInfo *)unitsInfo collection:(CalculateUnitCollection *)collection;
- (id)preferredUnits;
@end

@interface CalculateUnitCollection : NSObject {
    NSArray *_locales;
    NSArray *_categories;
}
@property (nonatomic, strong) NSArray *categories;
@property (nonatomic, strong) NSArray *locales;

+ (id)collectionWithLocales:(NSArray *)locales;
+ (id)expectedCategoryNames;
- (id)findCategoryWithName:(NSString *)name;
- (id)findUnitWithName:(NSString *)name;
- (id)initWithLocales:(NSArray *)locales;
@end

@interface CalculateCurrencyCache : NSObject <NSXMLParserDelegate> {
    unsigned long long _uuid;
    NSDate *_lastRefreshDate;
    double _refreshInterval, _timeout;
    NSDictionary *_currencyData;
    NSString *_currentCurrency;
    NSNumber *_currentRate;
    NSMutableString *_currentString;
    NSMutableDictionary *_mutableCurrencyCache;
    NSObject<OS_dispatch_queue> *_serializer;
    double _lastRefreshTimeInternal;
    NSLock *_lock;
}
@property (nonatomic, strong) NSObject<OS_dispatch_queue> *serializer;
@property (nonatomic) double lastRefreshTimeInternal;
@property (nonatomic, strong) NSLock *lock;
@property (nonatomic) double refreshInterval;
@property (readonly) unsigned long long uuid;
@property (nonatomic, readonly) NSDate *lastRefreshDate;
@property (nonatomic, readonly) BOOL needsRefresh;
@property (nonatomic) double timeout;
@property (nonatomic, readonly) NSDictionary *currencyData;

+ (id)shared;
- (BOOL)refresh;
- (id)_consumerSecret;
- (BOOL)_queue_refresh:(double)timeout;
- (BOOL)refreshIfNeeded;
- (id)_consumerKey;
- (void)_loadPersistedCurrencyCache;
- (BOOL)_needsRefresh;
- (void)_queue_persistCurrencyCache;
- (BOOL)_queue_refresh;
- (void)_reloadPersistedCurrencyCacheForTesting;
- (id)createCredential;
- (BOOL)refreshWithTimeOut:(float)timeout;
- (BOOL)updateCurrencyCacheWithData:(id)data;
@end

#endif
