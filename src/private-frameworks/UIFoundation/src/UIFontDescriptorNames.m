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
/* The UIKit names of the font descriptor attributes.  The values, which are
 * those of the matching NSFontDescriptor keys, were read in a Mac Catalyst
 * process on macOS 27.3. */
#import <Foundation/Foundation.h>
#import <CoreGraphics/CGBase.h>

NSString *const UIFontDescriptorFaceAttribute = @"NSFontFaceAttribute";
NSString *const UIFontDescriptorVisibleNameAttribute = @"NSFontVisibleNameAttribute";
NSString *const UIFontDescriptorMatrixAttribute = @"NSFontMatrixAttribute";
NSString *const UIFontDescriptorCharacterSetAttribute = @"NSCTFontCharacterSetAttribute";
NSString *const UIFontDescriptorCascadeListAttribute = @"NSCTFontCascadeListAttribute";
NSString *const UIFontDescriptorFixedAdvanceAttribute = @"NSCTFontFixedAdvanceAttribute";
NSString *const UIFontSymbolicTrait = @"NSCTFontSymbolicTrait";
NSString *const UIFontWeightTrait = @"NSCTFontWeightTrait";
NSString *const UIFontWidthTrait = @"NSCTFontProportionTrait";
NSString *const UIFontSlantTrait = @"NSCTFontSlantTrait";

const CGFloat UIFontWidthCondensed = -0.2;
const CGFloat UIFontWidthStandard = 0;
const CGFloat UIFontWidthExpanded = 0.2;
const CGFloat UIFontWidthCompressed = -0.3;
