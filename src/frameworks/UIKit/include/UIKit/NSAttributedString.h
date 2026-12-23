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
#ifndef UIKIT_NSATTRIBUTEDSTRING_H
#define UIKIT_NSATTRIBUTEDSTRING_H

/* The text attribute names, shared with AppKit's declarations. */
#import <AppKit/NSAttributedString.h>

typedef NSString *NSTextEffectStyle NS_TYPED_EXTENSIBLE_ENUM;

typedef NSString *NSTextHighlightColorScheme NS_TYPED_EXTENSIBLE_ENUM;

typedef NSString *NSTextHighlightStyle NS_TYPED_EXTENSIBLE_ENUM;

static const NSUnderlineStyle NSUnderlineByWord = NSUnderlineStyleByWord;
static const NSUnderlineStyle NSUnderlinePatternDash = NSUnderlineStylePatternDash;
static const NSUnderlineStyle NSUnderlinePatternDashDot = NSUnderlineStylePatternDashDot;
static const NSUnderlineStyle NSUnderlinePatternDashDotDot = NSUnderlineStylePatternDashDotDot;
static const NSUnderlineStyle NSUnderlinePatternDot = NSUnderlineStylePatternDot;
static const NSUnderlineStyle NSUnderlinePatternSolid = NSUnderlineStylePatternSolid;

FOUNDATION_EXPORT NSAttributedStringDocumentAttributeKey const NSDefaultFontExcludedDocumentAttribute;
FOUNDATION_EXPORT NSAttributedStringDocumentAttributeKey const NSPaperMarginDocumentAttribute;
FOUNDATION_EXPORT NSAttributedStringDocumentAttributeKey const NSSourceTextScalingDocumentAttribute;
FOUNDATION_EXPORT NSAttributedStringDocumentReadingOptionKey const NSSourceTextScalingDocumentOption;
FOUNDATION_EXPORT NSAttributedStringDocumentReadingOptionKey const NSTargetTextScalingDocumentOption;
FOUNDATION_EXPORT NSTextEffectStyle const NSTextEffectLetterpressStyle;
FOUNDATION_EXPORT NSAttributedStringKey const NSTextHighlightColorSchemeAttributeName;
FOUNDATION_EXPORT NSTextHighlightColorScheme const NSTextHighlightColorSchemeBlue;
FOUNDATION_EXPORT NSTextHighlightColorScheme const NSTextHighlightColorSchemeDefault;
FOUNDATION_EXPORT NSTextHighlightColorScheme const NSTextHighlightColorSchemeMint;
FOUNDATION_EXPORT NSTextHighlightColorScheme const NSTextHighlightColorSchemeOrange;
FOUNDATION_EXPORT NSTextHighlightColorScheme const NSTextHighlightColorSchemePink;
FOUNDATION_EXPORT NSTextHighlightColorScheme const NSTextHighlightColorSchemePurple;
FOUNDATION_EXPORT NSAttributedStringKey const NSTextHighlightStyleAttributeName;
FOUNDATION_EXPORT NSTextHighlightStyle const NSTextHighlightStyleDefault;
FOUNDATION_EXPORT NSAttributedStringDocumentReadingOptionKey const NSTextKit1ListMarkerFormatDocumentOption;
FOUNDATION_EXPORT NSAttributedStringDocumentAttributeKey const NSTextScalingDocumentAttribute;
FOUNDATION_EXPORT NSAttributedStringKey const NSTrackingAttributeName;
FOUNDATION_EXPORT NSAttributedStringKey const NSWritingToolsExclusionAttributeName;

#endif
