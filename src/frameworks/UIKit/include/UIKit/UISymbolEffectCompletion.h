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
@class UISymbolEffectCompletionContext;

typedef void (^UISymbolEffectCompletion)(UISymbolEffectCompletionContext *context);

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface UISymbolEffectCompletionContext : NSObject
@property (nonatomic, readonly, getter=isFinished) BOOL finished;
@property (nullable, nonatomic, readonly, weak) id sender;
/* NSSymbolEffect and NSSymbolContentTransition of the Symbols framework. */
@property (nullable, nonatomic, readonly) id effect;
@property (nullable, nonatomic, readonly) id contentTransition;
@end

@interface UISymbolContentTransition : NSObject
+ (instancetype)transitionWithContentTransition:(id)contentTransition;
+ (instancetype)transitionWithContentTransition:(id)contentTransition options:(nullable id)options;
@property (nonatomic, readonly, strong) id contentTransition;
@property (nullable, nonatomic, readonly, strong) id options;
@end

NS_ASSUME_NONNULL_END
