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
#ifndef UIKIT_UIFONTDESCRIPTORNAMES_H
#define UIKIT_UIFONTDESCRIPTORNAMES_H

#import <UIKit/UIFont.h>
#import <UIKit/UIKitDefines.h>

UIKIT_EXTERN NSString *const UIFontDescriptorFaceAttribute;
UIKIT_EXTERN NSString *const UIFontDescriptorVisibleNameAttribute;
UIKIT_EXTERN NSString *const UIFontDescriptorMatrixAttribute;
UIKIT_EXTERN NSString *const UIFontDescriptorCharacterSetAttribute;
UIKIT_EXTERN NSString *const UIFontDescriptorCascadeListAttribute;
UIKIT_EXTERN NSString *const UIFontDescriptorFixedAdvanceAttribute;
UIKIT_EXTERN NSString *const UIFontSymbolicTrait;
UIKIT_EXTERN NSString *const UIFontWeightTrait;
UIKIT_EXTERN NSString *const UIFontWidthTrait;
UIKIT_EXTERN NSString *const UIFontSlantTrait;
UIKIT_EXTERN const CGFloat UIFontWidthCondensed;
UIKIT_EXTERN const CGFloat UIFontWidthStandard;
UIKIT_EXTERN const CGFloat UIFontWidthExpanded;
UIKIT_EXTERN const CGFloat UIFontWidthCompressed;

@interface UIFont (UIFontWidth)
+ (UIFont *)systemFontOfSize:(CGFloat)fontSize weight:(CGFloat)weight width:(CGFloat)width;
@end

#endif
