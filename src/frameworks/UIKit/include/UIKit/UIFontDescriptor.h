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

#pragma once

#import <UIKit/UIKitDefines.h>
#import <Foundation/Foundation.h>
#import <CoreGraphics/CGGeometry.h>

typedef NSString *UIFontDescriptorAttributeName NS_TYPED_EXTENSIBLE_ENUM;

typedef NSUInteger UIFontDescriptorClass;

typedef NSString *UIFontDescriptorFeatureKey NS_TYPED_EXTENSIBLE_ENUM;

typedef NSString *UIFontDescriptorSystemDesign NS_TYPED_ENUM;

typedef NSString *UIFontDescriptorTraitKey NS_TYPED_EXTENSIBLE_ENUM;

typedef CGFloat UIFontWeight NS_TYPED_EXTENSIBLE_ENUM;

typedef CGFloat UIFontWidth;

FOUNDATION_EXPORT UIFontDescriptorAttributeName const UIFontDescriptorCascadeListAttribute;
FOUNDATION_EXPORT UIFontDescriptorAttributeName const UIFontDescriptorCharacterSetAttribute;
FOUNDATION_EXPORT UIFontDescriptorAttributeName const UIFontDescriptorFaceAttribute;
FOUNDATION_EXPORT UIFontDescriptorAttributeName const UIFontDescriptorFixedAdvanceAttribute;
FOUNDATION_EXPORT UIFontDescriptorAttributeName const UIFontDescriptorMatrixAttribute;
FOUNDATION_EXPORT UIFontDescriptorAttributeName const UIFontDescriptorVisibleNameAttribute;
FOUNDATION_EXPORT UIFontDescriptorTraitKey const UIFontSlantTrait;
FOUNDATION_EXPORT UIFontDescriptorTraitKey const UIFontSymbolicTrait;
FOUNDATION_EXPORT const UIFontWidth UIFontWidthCompressed;
FOUNDATION_EXPORT const UIFontWidth UIFontWidthCondensed;
FOUNDATION_EXPORT const UIFontWidth UIFontWidthExpanded;
FOUNDATION_EXPORT const UIFontWidth UIFontWidthStandard;
FOUNDATION_EXPORT UIFontDescriptorTraitKey const UIFontWidthTrait;
