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

#ifndef UIKIT_UIDEFERREDMENUELEMENT_H
#define UIKIT_UIDEFERREDMENUELEMENT_H

#import <UIKit/UIMenuElement.h>

NS_ASSUME_NONNULL_BEGIN

typedef void (^UIDeferredMenuElementProviderBlock)(void (^completion)(NSArray<UIMenuElement *> *elements));

@interface UIDeferredMenuElement : UIMenuElement
+ (instancetype)elementWithProvider:(UIDeferredMenuElementProviderBlock)elementProvider;
+ (instancetype)elementWithUncachedProvider:(UIDeferredMenuElementProviderBlock)elementProvider;
@end

typedef NSString *UIDeferredMenuElementIdentifier NS_TYPED_EXTENSIBLE_ENUM;

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIDEFERREDMENUELEMENT_H */
