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

#pragma once

#import <UIKit/UIKitDefines.h>
#import <Foundation/Foundation.h>
#import <CoreGraphics/CGGeometry.h>

typedef NS_ENUM(NSInteger, UIBandSelectionInteractionState) {
	UIBandSelectionInteractionStatePossible = 0,
	UIBandSelectionInteractionStateBegan = 1,
	UIBandSelectionInteractionStateSelecting = 2,
	UIBandSelectionInteractionStateEnded = 3,
};

#import <UIKit/UIInteraction.h>
#import <UIKit/UIEvent.h>
#import <CoreGraphics/CGGeometry.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIBandSelectionInteraction : NSObject <UIInteraction>
- (instancetype)initWithSelectionHandler:(void (^)(UIBandSelectionInteraction *interaction))selectionHandler;
@property (nonatomic, getter=isEnabled) BOOL enabled;
@property (nonatomic, readonly) UIBandSelectionInteractionState state;
@property (nonatomic, readonly) CGRect selectionRect;
@property (nonatomic, readonly) UIKeyModifierFlags initialModifierFlags;
@property (nullable, nonatomic, copy) BOOL (^shouldBeginHandler)(UIBandSelectionInteraction *interaction, CGPoint point);
@end

NS_ASSUME_NONNULL_END
