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

#ifndef UIKIT_UIDRAGINTERACTION_H
#define UIKIT_UIDRAGINTERACTION_H

#import <UIKit/UIDragDropSession.h>
#import <UIKit/UIInteraction.h>
#import <UIKit/UIViewPropertyAnimator.h>

NS_ASSUME_NONNULL_BEGIN

@class UIDragInteraction;

@protocol UIDragAnimating <NSObject>
- (void)addAnimations:(void (^)(void))animations;
- (void)addCompletion:(void (^)(UIViewAnimatingPosition finalPosition))completion;
@end

@protocol UIDragInteractionDelegate <NSObject>
- (NSArray<UIDragItem *> *)dragInteraction:(UIDragInteraction *)interaction
	itemsForBeginningSession:(id<UIDragSession>)session;
@optional
- (void)dragInteraction:(UIDragInteraction *)interaction sessionWillBegin:(id<UIDragSession>)session;
- (void)dragInteraction:(UIDragInteraction *)interaction sessionDidMove:(id<UIDragSession>)session;
- (void)dragInteraction:(UIDragInteraction *)interaction session:(id<UIDragSession>)session
	willEndWithOperation:(UIDropOperation)operation;
- (void)dragInteraction:(UIDragInteraction *)interaction session:(id<UIDragSession>)session
	didEndWithOperation:(UIDropOperation)operation;
@end

@interface UIDragInteraction : NSObject <UIInteraction>
- (instancetype)initWithDelegate:(id<UIDragInteractionDelegate>)delegate;
@property (nullable, nonatomic, readonly, weak) id<UIDragInteractionDelegate> delegate;
@property (nonatomic, getter=isEnabled) BOOL enabled;
@property (class, nonatomic, readonly, getter=isEnabledByDefault) BOOL enabledByDefault;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIDRAGINTERACTION_H */
