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

/*
 GUESS: the strings of these 15 keys are unprobed and assumed equal to their names; they need Mac
 probe P13 (AllowConversions, AllowCurrencyConversions, AllowUnits, AutoScientificNotation, Engine,
 ExpectedUnitTypes, FlexibleFractionDigits, ForceResult, Format, IgnoreProbableSearches,
 LocalizeUnit, MatchLocale, MaximumConversions, PreferMixedUnits, UnitFormat).
*/
CalculateKey const CalculateKeyAllowConversions = @"CalculateKeyAllowConversions";
CalculateKey const CalculateKeyAllowCurrencyConversions = @"CalculateKeyAllowCurrencyConversions";
CalculateKey const CalculateKeyAllowEqualSign = @"CalculateKeyAllowEqualSign";
CalculateKey const CalculateKeyAllowPartialExpressions = @"CalculateKeyAllowPartialExpressions";
CalculateKey const CalculateKeyAllowStaleCurrencyConversions = @"CalculateKeyAllowStaleCurrencyConversions";
CalculateKey const CalculateKeyAllowUnits = @"CalculateKeyAllowUnits";
CalculateKey const CalculateKeyAssumeDegrees = @"CalculateKeyAssumeDegrees";
CalculateKey const CalculateKeyAutoScientificNotation = @"CalculateKeyAutoScientificNotation";
CalculateKey const CalculateKeyConvertTrivial = @"CalculateKeyConvertTrivial";
CalculateKey const CalculateKeyEngine = @"CalculateKeyEngine";
CalculateKey const CalculateKeyExpectedUnitTypes = @"CalculateKeyExpectedUnitTypes";
CalculateKey const CalculateKeyFlexibleFractionDigits = @"CalculateKeyFlexibleFractionDigits";
CalculateKey const CalculateKeyForceResult = @"CalculateKeyForceResult";
CalculateKey const CalculateKeyFormat = @"CalculateKeyFormat";
CalculateKey const CalculateKeyIgnoreProbableSearches = @"CalculateKeyIgnoreProbableSearches";
CalculateKey const CalculateKeyLocales = @"CalculateKeyLocales";
CalculateKey const CalculateKeyLocalizeUnit = @"CalculateKeyLocalizeUnit";
CalculateKey const CalculateKeyMatchLocale = @"CalculateKeyMatchLocale";
CalculateKey const CalculateKeyMaximumConversions = @"CalculateKeyMaximumConversions";
CalculateKey const CalculateKeyNumberFormatter = @"CalculateKeyNumberFormatter";
CalculateKey const CalculateKeyPreferMixedUnits = @"CalculateKeyPreferMixedUnits";
CalculateKey const CalculateKeyScientificNotationFormat = @"CalculateKeyScientificNotationFormat";
CalculateKey const CalculateKeyUnitFormat = @"CalculateKeyUnitFormat";
CalculateKey const CalculateKeyVariables = @"CalculateKeyVariables";
