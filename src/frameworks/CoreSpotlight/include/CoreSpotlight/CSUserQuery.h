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

#ifndef _CORESPOTLIGHT_CSUSERQUERY_H_
#define _CORESPOTLIGHT_CSUSERQUERY_H_

#import <CoreSpotlight/CSSearchQuery.h>
#import <CoreSpotlight/CSSearchableItem.h>
#import <CoreSpotlight/CSSuggestion.h>
#import <CoreSpotlight/CSUserQueryContext.h>

NS_ASSUME_NONNULL_BEGIN

// Numbers: macOS SDK, CoreSpotlight/CSUserQuery.h.
typedef NS_ENUM(NSInteger, CSUserInteraction) {
    CSUserInteractionSelect,
    CSUserInteractionDefault = CSUserInteractionSelect,
    CSUserInteractionFocus,
} NS_SWIFT_NAME(CSUserQuery.UserInteractionKind) API_AVAILABLE(macos(15.0), ios(18.0)) CS_TVOS_UNAVAILABLE;

API_AVAILABLE(macos(13.0), ios(16.0)) CS_TVOS_UNAVAILABLE
@interface CSUserQuery : CSSearchQuery
{
@private
    void (^_foundSuggestionsHandler)(NSArray<CSSuggestion *> *suggestions);
}

- (instancetype)initWithUserQueryString:(nullable NSString *)userQueryString
                       userQueryContext:(nullable CSUserQueryContext *)userQueryContext;

+ (void)prepare API_AVAILABLE(macos(15.0), ios(18.0));
+ (void)prepareProtectionClasses:(NSArray<NSString *> *)protectionClasses API_AVAILABLE(macos(15.0), ios(18.0));

@property (copy, nullable) void (^foundSuggestionsHandler)(NSArray<CSSuggestion *> *suggestions);
@property (readonly) NSInteger foundSuggestionCount;

- (void)userEngagedWithItem:(CSSearchableItem *)item
               visibleItems:(NSArray<CSSearchableItem *> *)visibleItems
        userInteractionType:(CSUserInteraction)userInteractionType API_AVAILABLE(macos(15.0), ios(18.0));
- (void)userEngagedWithSuggestion:(CSSuggestion *)suggestion
               visibleSuggestions:(NSArray<CSSuggestion *> *)visibleSuggestions
              userInteractionType:(CSUserInteraction)userInteractionType API_AVAILABLE(macos(15.0), ios(18.0));

@end

NS_ASSUME_NONNULL_END

#endif /* _CORESPOTLIGHT_CSUSERQUERY_H_ */
