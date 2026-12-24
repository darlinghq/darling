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
#ifndef UIKIT_UIUSERACTIVITY_H
#define UIKIT_UIUSERACTIVITY_H

#import <Foundation/Foundation.h>
#import <UIKit/UIResponder.h>
#import <UIKit/UIScene.h>

NS_ASSUME_NONNULL_BEGIN

@protocol UIUserActivityRestoring <NSObject>
- (void)restoreUserActivityState:(NSUserActivity *)userActivity;
@end

@interface UIResponder (UIUserActivity) <UIUserActivityRestoring>
@property (nullable, nonatomic, strong) NSUserActivity *userActivity;
- (void)updateUserActivityState:(NSUserActivity *)activity;
- (void)restoreUserActivityState:(NSUserActivity *)activity;
@end

@interface UISceneSession (UIUserActivity)
@property (nullable, nonatomic, strong) NSUserActivity *stateRestorationActivity;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIUSERACTIVITY_H */
