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

#ifndef UIKIT_UIDRAGDROPSESSION_H
#define UIKIT_UIDRAGDROPSESSION_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIDragItem.h>

NS_ASSUME_NONNULL_BEGIN

@class UIView;

typedef NS_ENUM(NSUInteger, UIDropOperation) {
	UIDropOperationCancel = 0,
	UIDropOperationForbidden = 1,
	UIDropOperationCopy = 2,
	UIDropOperationMove = 3,
};

@protocol UIDragDropSession <NSObject>
@property (nonatomic, readonly) NSArray<UIDragItem *> *items;
- (CGPoint)locationInView:(UIView *)view;
@property (nonatomic, readonly) BOOL allowsMoveOperation;
- (BOOL)hasItemsConformingToTypeIdentifiers:(NSArray<NSString *> *)typeIdentifiers;
- (BOOL)canLoadObjectsOfClass:(Class<NSItemProviderReading>)aClass;
@end

@protocol UIDragSession <UIDragDropSession>
@property (nullable, nonatomic, strong) id localContext;
@end

@protocol UIDropSession <UIDragDropSession>
@property (nullable, nonatomic, readonly) id<UIDragSession> localDragSession;
- (NSProgress *)loadObjectsOfClass:(Class<NSItemProviderReading>)aClass
	completion:(void (^)(NSArray<__kindof id<NSItemProviderReading>> *objects))completion;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIDRAGDROPSESSION_H */
