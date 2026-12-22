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

#ifndef _CORESPOTLIGHT_CSUSERQUERYCONTEXT_H_
#define _CORESPOTLIGHT_CSUSERQUERYCONTEXT_H_

#import <CoreSpotlight/CSSearchQuery.h>
#import <CoreSpotlight/CSSuggestion.h>

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(macos(13.0), ios(16.0)) CS_TVOS_UNAVAILABLE
@interface CSUserQueryContext : CSSearchQueryContext
{
@private
    NSInteger _maxResultCount;
    NSInteger _maxSuggestionCount;
    NSInteger _maxRankedResultCount;
    BOOL _enableRankedResults;
    BOOL _disableSemanticSearch;
    id _internal; // the current suggestion
}

+ (CSUserQueryContext *)userQueryContext;
+ (CSUserQueryContext *)userQueryContextWithCurrentSuggestion:(nullable CSSuggestion *)currentSuggestion;

// 0 means no limit (macOS SDK, CoreSpotlight/CSUserQuery.h). GUESS: so does a negative value.
@property (nonatomic, assign) NSInteger maxResultCount;
@property (nonatomic, assign) NSInteger maxSuggestionCount;
@property (nonatomic, assign) NSInteger maxRankedResultCount API_AVAILABLE(macos(15.0), ios(18.0));
@property (nonatomic, assign) BOOL enableRankedResults;
@property (nonatomic, assign) BOOL disableSemanticSearch API_AVAILABLE(macos(15.0), ios(18.0));

@end

NS_ASSUME_NONNULL_END

#endif /* _CORESPOTLIGHT_CSUSERQUERYCONTEXT_H_ */
