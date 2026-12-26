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
#ifndef UIKIT_UIACCESSIBILITYCONTAINER_H
#define UIKIT_UIACCESSIBILITYCONTAINER_H

#import <Foundation/Foundation.h>
#import <UIKit/UIAccessibility.h>

NS_ASSUME_NONNULL_BEGIN

@interface NSObject (UIAccessibilityContainer)
- (NSInteger)accessibilityElementCount;
- (nullable id)accessibilityElementAtIndex:(NSInteger)index;
- (NSInteger)indexOfAccessibilityElement:(id)element;
@property (nullable, nonatomic, strong) NSArray *accessibilityElements;
@property (nonatomic) UIAccessibilityContainerType accessibilityContainerType;
@property (nullable, nonatomic, strong) NSArray *automationElements;
@end

@protocol UIAccessibilityContainerDataTableCell <NSObject>
- (NSRange)accessibilityRowRange;
- (NSRange)accessibilityColumnRange;
@end

@protocol UIAccessibilityContainerDataTable <NSObject>
- (nullable id<UIAccessibilityContainerDataTableCell>)accessibilityDataTableCellElementForRow:(NSUInteger)row column:(NSUInteger)column;
- (NSUInteger)accessibilityRowCount;
- (NSUInteger)accessibilityColumnCount;
@optional
- (nullable NSArray<id<UIAccessibilityContainerDataTableCell>> *)accessibilityHeaderElementsForRow:(NSUInteger)row;
- (nullable NSArray<id<UIAccessibilityContainerDataTableCell>> *)accessibilityHeaderElementsForColumn:(NSUInteger)column;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIACCESSIBILITYCONTAINER_H */
