/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

/* Attribute and font descriptor keys that macOS exports from UIFoundation.
 * Values as observed from a Mac Catalyst program on macOS 27.3. */
#import <Foundation/Foundation.h>

NSString *const NSDefaultFontExcludedDocumentAttribute = @"NoDefaultFonts";
NSString *const NSPaperMarginDocumentAttribute = @"PaperMargin";
NSString *const NSSourceTextScalingDocumentAttribute = @"SourceTextScaling";
NSString *const NSSourceTextScalingDocumentOption = @"SourceTextScaling";
NSString *const NSTargetTextScalingDocumentOption = @"TargetTextScaling";
NSString *const NSTextEffectLetterpressStyle = @"_UIKitNewLetterpressStyle";
NSString *const NSTextHighlightColorSchemeAttributeName = @"NSTextHighlightColorScheme";
NSString *const NSTextHighlightColorSchemeBlue = @"NSTextHighlightColorSchemeBlue";
NSString *const NSTextHighlightColorSchemeDefault = @"NSTextHighlightColorSchemeDefault";
NSString *const NSTextHighlightColorSchemeMint = @"NSTextHighlightColorSchemeMint";
NSString *const NSTextHighlightColorSchemeOrange = @"NSTextHighlightColorSchemeOrange";
NSString *const NSTextHighlightColorSchemePink = @"NSTextHighlightColorSchemePink";
NSString *const NSTextHighlightColorSchemePurple = @"NSTextHighlightColorSchemePurple";
NSString *const NSTextHighlightStyleAttributeName = @"NSTextHighlightStyle";
NSString *const NSTextHighlightStyleDefault = @"NSTextHighlightStyleDefault";
NSString *const NSTextScalingDocumentAttribute = @"TextScaling";
NSString *const NSTrackingAttributeName = @"CTTracking";
NSString *const NSWritingToolsExclusionAttributeName = @"WTWritingToolsPreserved";
NSString *const UIFontDescriptorCascadeListAttribute = @"NSCTFontCascadeListAttribute";
NSString *const UIFontDescriptorCharacterSetAttribute = @"NSCTFontCharacterSetAttribute";
NSString *const UIFontDescriptorFaceAttribute = @"NSFontFaceAttribute";
NSString *const UIFontDescriptorFixedAdvanceAttribute = @"NSCTFontFixedAdvanceAttribute";
NSString *const UIFontDescriptorMatrixAttribute = @"NSFontMatrixAttribute";
NSString *const UIFontDescriptorVisibleNameAttribute = @"NSFontVisibleNameAttribute";
NSString *const UIFontSlantTrait = @"NSCTFontSlantTrait";
NSString *const UIFontSymbolicTrait = @"NSCTFontSymbolicTrait";
NSString *const UIFontWeightTrait = @"NSCTFontWeightTrait";
NSString *const UIFontWidthTrait = @"NSCTFontProportionTrait";
const CGFloat UIFontWidthCompressed = -0.30000001192092896;
const CGFloat UIFontWidthCondensed = -0.20000000298023224;
const CGFloat UIFontWidthExpanded = 0.20000000298023224;
const CGFloat UIFontWidthStandard = 0;

/* UIKit declares these, but applications also bind them in AppKit, which re-exports this framework. */
const CGFloat UICollectionLayoutSectionOrthogonalScrollingDecelerationRateAutomatic = -1;
const CGFloat UICollectionLayoutSectionOrthogonalScrollingDecelerationRateNormal = 0.998;
const CGFloat UICollectionLayoutSectionOrthogonalScrollingDecelerationRateFast = 0.99;
