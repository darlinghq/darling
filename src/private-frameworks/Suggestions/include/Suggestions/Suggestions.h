/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef _Suggestions_H_
#define _Suggestions_H_

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>

extern NSString *const SGTMailQueryGeniusAccountKey;
extern NSString *const SGTMailQueryGeniusDisplayNameKey;
extern NSString *const SGTMailQueryGeniusRepresentedObjectKey;

@interface SGTSuggester : NSObject
@end

@interface SGTSearchQuerySuggester : SGTSuggester
@end

@interface SGTCoreSpotlightBasedSuggester : SGTSearchQuerySuggester
@end

@interface SGTMailboxSuggester : SGTSuggester
@end

@interface SGTCategory : NSObject
@end

@interface SGTInput : NSObject
@end

@interface SGTQueryGenius : NSObject
@end

@interface SGTMailQueryGenius : SGTQueryGenius
@end

@interface SGTSearchField : NSSearchField
@end

#endif
