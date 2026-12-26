/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <CoreSpotlight/CoreSpotlight.h>

__attribute__((visibility("default")))
double CoreSpotlightVersionNumber = 2400.18;

__attribute__((visibility("default")))
const unsigned char CoreSpotlightVersionString[] = "@(#)PROGRAM:CoreSpotlight\n";

NSString * const CSSearchableItemActionType = @"com.apple.corespotlightitem";
NSString * const CSSearchableItemActivityIdentifier = @"CSSearchableItemActivityIdentifier";
NSString * const CSQueryContinuationActionType = @"CSQueryContinuationActionType";
NSString * const CSSearchQueryString = @"CSSearchQueryString";

// Imported by Mac apps. The values were read by calling dlsym on each constant of
// macOS.
// Test: tests/src/corespotlight_suggestion_attribute.m
NSAttributedStringKey const CSSuggestionHighlightAttributeName = @"CSSuggestionHighlightAttribute";

// Values read via dlsym on macOS 26 (arm64e).
// Test: tests/src/corespotlight-extra-symbols.m
__attribute__((visibility("default")))
NSString * const CSItemSummaryTypeAttachment = @"attachment";
__attribute__((visibility("default")))
NSString * const CSItemSummaryTypeContact = @"contact";
__attribute__((visibility("default")))
NSString * const CSItemSummaryTypeDate = @"date";
__attribute__((visibility("default")))
NSString * const CSItemSummaryTypeText = @"text";
__attribute__((visibility("default")))
NSString * const MDItemContentType = @"kMDItemContentType";
__attribute__((visibility("default")))
NSString * const MDItemKind = @"kMDItemKind";
__attribute__((visibility("default")))
NSString * const MDItemUniqueIdentifier = @"_kMDItemExternalID";
