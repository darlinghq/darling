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

#ifndef _EVENTKITUI_H_
#define _EVENTKITUI_H_

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

@class EKEventStore, EKEvent, EKEventEditViewController;

typedef NS_ENUM(NSInteger, EKEventEditViewAction) {
	EKEventEditViewActionCanceled,
	EKEventEditViewActionSaved,
	EKEventEditViewActionDeleted,
};

@protocol EKEventEditViewDelegate <NSObject>
@required
- (void)eventEditViewController:(EKEventEditViewController *)controller didCompleteWithAction:(EKEventEditViewAction)action;
@end

@interface EKEventEditViewController : UINavigationController
@property (nonatomic, weak, nullable) id<EKEventEditViewDelegate> editViewDelegate;
@property (nonatomic, strong) EKEventStore *eventStore;
@property (nonatomic, strong, nullable) EKEvent *event;
- (void)cancelEditing;
@end

NS_ASSUME_NONNULL_END

#endif
