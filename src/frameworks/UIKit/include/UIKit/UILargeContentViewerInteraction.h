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

#ifndef UIKIT_UILARGECONTENTVIEWERINTERACTION_H
#define UIKIT_UILARGECONTENTVIEWERINTERACTION_H

#import <UIKit/UIInteraction.h>

NS_ASSUME_NONNULL_BEGIN

@protocol UILargeContentViewerInteractionDelegate <NSObject>
@end

/* The large content viewer is an iOS accessibility aid; a Mac shows none. */
@interface UILargeContentViewerInteraction : NSObject <UIInteraction>
- (instancetype)initWithDelegate:(nullable id<UILargeContentViewerInteractionDelegate>)delegate;
@property (nullable, nonatomic, readonly, weak) id<UILargeContentViewerInteractionDelegate> delegate;
@property (class, nonatomic, readonly, getter=isEnabled) BOOL enabled;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UILARGECONTENTVIEWERINTERACTION_H */
