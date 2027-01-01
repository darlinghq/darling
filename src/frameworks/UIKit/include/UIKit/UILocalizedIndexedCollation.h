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
#ifndef UIKIT_UILOCALIZEDINDEXEDCOLLATION_H
#define UIKIT_UILOCALIZEDINDEXEDCOLLATION_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface UILocalizedIndexedCollation : NSObject
+ (instancetype)currentCollation;
@property (nonatomic, readonly) NSArray<NSString *> *sectionTitles;
@property (nonatomic, readonly) NSArray<NSString *> *sectionIndexTitles;
- (NSInteger)sectionForSectionIndexTitleAtIndex:(NSInteger)indexTitleIndex;
- (NSInteger)sectionForObject:(id)object collationStringSelector:(SEL)selector;
- (NSArray *)sortedArrayFromArray:(NSArray *)array collationStringSelector:(SEL)selector;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UILOCALIZEDINDEXEDCOLLATION_H */
