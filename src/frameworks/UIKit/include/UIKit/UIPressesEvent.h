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

#ifndef UIKIT_UIPRESSESEVENT_H
#define UIKIT_UIPRESSESEVENT_H

#import <UIKit/UIEvent.h>
#import <UIKit/UIPress.h>

NS_ASSUME_NONNULL_BEGIN

@class UIGestureRecognizer;

@interface UIPressesEvent : UIEvent
@property (nonatomic, readonly) NSSet<UIPress *> *allPresses;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIPRESSESEVENT_H */
