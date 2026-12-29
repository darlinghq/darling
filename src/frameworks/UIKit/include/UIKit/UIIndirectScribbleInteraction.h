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

typedef id<NSCopying, NSObject> UIScribbleElementIdentifier;

#import <UIKit/UIInteraction.h>
#import <CoreGraphics/CGGeometry.h>

NS_ASSUME_NONNULL_BEGIN

@class UIResponder;
@protocol UITextInput, UIScribbleInteractionDelegate, UIIndirectScribbleInteractionDelegate;

@interface UIScribbleInteraction : NSObject <UIInteraction>
- (instancetype)initWithDelegate:(id<UIScribbleInteractionDelegate>)delegate;
@property (nullable, nonatomic, readonly, weak) id<UIScribbleInteractionDelegate> delegate;
@property (nonatomic, readonly, getter=isHandlingWriting) BOOL handlingWriting;
@property (class, nonatomic, readonly, getter=isPencilInputExpected) BOOL pencilInputExpected;
@end

@protocol UIScribbleInteractionDelegate <NSObject>
@optional
- (BOOL)scribbleInteraction:(UIScribbleInteraction *)interaction shouldBeginAtLocation:(CGPoint)location;
- (BOOL)scribbleInteractionShouldDelayFocus:(UIScribbleInteraction *)interaction;
- (void)scribbleInteractionWillBeginWriting:(UIScribbleInteraction *)interaction;
- (void)scribbleInteractionDidFinishWriting:(UIScribbleInteraction *)interaction;
@end

@interface UIIndirectScribbleInteraction : NSObject <UIInteraction>
- (instancetype)initWithDelegate:(id<UIIndirectScribbleInteractionDelegate>)delegate;
@property (nullable, nonatomic, readonly, weak) id<UIIndirectScribbleInteractionDelegate> delegate;
@property (nonatomic, readonly, getter=isHandlingWriting) BOOL handlingWriting;
@end

@protocol UIIndirectScribbleInteractionDelegate <NSObject>
- (void)indirectScribbleInteraction:(UIIndirectScribbleInteraction *)interaction requestElementsInRect:(CGRect)rect completion:(void (^)(NSArray<UIScribbleElementIdentifier> *elements))completion;
- (BOOL)indirectScribbleInteraction:(UIIndirectScribbleInteraction *)interaction isElementFocused:(UIScribbleElementIdentifier)elementIdentifier;
- (CGRect)indirectScribbleInteraction:(UIIndirectScribbleInteraction *)interaction frameForElement:(UIScribbleElementIdentifier)elementIdentifier;
- (void)indirectScribbleInteraction:(UIIndirectScribbleInteraction *)interaction focusElementIfNeeded:(UIScribbleElementIdentifier)elementIdentifier referencePoint:(CGPoint)focusReferencePoint completion:(void (^)(UIResponder<UITextInput> *_Nullable focusedInput))completion;
@optional
- (BOOL)indirectScribbleInteraction:(UIIndirectScribbleInteraction *)interaction shouldDelayFocusForElement:(UIScribbleElementIdentifier)elementIdentifier;
- (void)indirectScribbleInteraction:(UIIndirectScribbleInteraction *)interaction willBeginWritingInElement:(UIScribbleElementIdentifier)elementIdentifier;
- (void)indirectScribbleInteraction:(UIIndirectScribbleInteraction *)interaction didFinishWritingInElement:(UIScribbleElementIdentifier)elementIdentifier;
@end

NS_ASSUME_NONNULL_END
