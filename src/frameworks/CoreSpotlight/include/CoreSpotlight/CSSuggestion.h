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

#ifndef _CORESPOTLIGHT_CSSUGGESTION_H_
#define _CORESPOTLIGHT_CSSUGGESTION_H_

#import <CoreSpotlight/CSBase.h>

NS_ASSUME_NONNULL_BEGIN

// CSSuggestionHighlightAttributeName is not defined: a program that imports it still fails at load.

// Numbers: macOS SDK, CoreSpotlight/CSSuggestion.h.
typedef NS_ENUM(NSInteger, CSSuggestionKind) {
    CSSuggestionKindNone,
    CSSuggestionKindCustom,
    CSSuggestionKindDefault,
} NS_SWIFT_NAME(CSSuggestion.SuggestionKind) API_AVAILABLE(macos(13.0), ios(16.0)) CS_TVOS_UNAVAILABLE;

API_AVAILABLE(macos(13.0), ios(16.0)) CS_TVOS_UNAVAILABLE
@interface CSSuggestion : NSObject <NSSecureCoding, NSCopying>
{
@private
    NSAttributedString *_localizedAttributedSuggestion;
    NSInteger _suggestionKind;
}

@property (nonatomic, readonly) CSSuggestionKind suggestionKind;
@property (nonatomic, readonly) NSAttributedString *localizedAttributedSuggestion NS_REFINED_FOR_SWIFT;

- (NSComparisonResult)compare:(CSSuggestion *)other;
- (NSComparisonResult)compareByRank:(CSSuggestion *)other;

@end

NS_ASSUME_NONNULL_END

#endif /* _CORESPOTLIGHT_CSSUGGESTION_H_ */
