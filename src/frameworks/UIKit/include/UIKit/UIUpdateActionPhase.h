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
#ifndef UIKIT_UIUPDATEACTIONPHASE_H
#define UIKIT_UIUPDATEACTIONPHASE_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>

NS_ASSUME_NONNULL_BEGIN

__attribute__((visibility("default")))
@interface UIUpdateActionPhase : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
@property (class, nonatomic, readonly) UIUpdateActionPhase *afterUpdateScheduled;
@property (class, nonatomic, readonly) UIUpdateActionPhase *beforeEventDispatch;
@property (class, nonatomic, readonly) UIUpdateActionPhase *afterEventDispatch;
@property (class, nonatomic, readonly) UIUpdateActionPhase *beforeCADisplayLinkDispatch;
@property (class, nonatomic, readonly) UIUpdateActionPhase *afterCADisplayLinkDispatch;
@property (class, nonatomic, readonly) UIUpdateActionPhase *beforeCATransactionCommit;
@property (class, nonatomic, readonly) UIUpdateActionPhase *afterCATransactionCommit;
@property (class, nonatomic, readonly) UIUpdateActionPhase *beforeLowLatencyEventDispatch;
@property (class, nonatomic, readonly) UIUpdateActionPhase *afterLowLatencyEventDispatch;
@property (class, nonatomic, readonly) UIUpdateActionPhase *beforeLowLatencyCATransactionCommit;
@property (class, nonatomic, readonly) UIUpdateActionPhase *afterLowLatencyCATransactionCommit;
@property (class, nonatomic, readonly) UIUpdateActionPhase *afterUpdateComplete;
@end

NS_ASSUME_NONNULL_END

#endif
