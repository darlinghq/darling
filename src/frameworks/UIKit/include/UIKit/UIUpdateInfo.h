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
#ifndef UIKIT_UIUPDATEINFO_H
#define UIKIT_UIUPDATEINFO_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIView.h>

NS_ASSUME_NONNULL_BEGIN

@class UIWindowScene;

__attribute__((visibility("default")))
@interface UIUpdateInfo : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/* nil outside an update of a link. */
+ (nullable instancetype)currentUpdateInfoForWindowScene:(UIWindowScene *)windowScene;
+ (nullable instancetype)currentUpdateInfoForView:(UIView *)view;
@property (nonatomic, readonly) NSTimeInterval modelTime;
@property (nonatomic, readonly) NSTimeInterval completionDeadlineTime;
@property (nonatomic, readonly) NSTimeInterval estimatedPresentationTime;
@property (nonatomic, readonly, getter=isImmediatePresentationExpected) BOOL immediatePresentationExpected;
@property (nonatomic, readonly, getter=isLowLatencyEventDispatchConfirmed) BOOL lowLatencyEventDispatchConfirmed;
@property (nonatomic, readonly, getter=isPerformingLowLatencyPhases) BOOL performingLowLatencyPhases;
@end

NS_ASSUME_NONNULL_END

#endif
