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
#ifndef UIKIT_UINIBLOADING_H
#define UIKIT_UINIBLOADING_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *UINibOptionsKey NS_TYPED_ENUM;

/* A dictionary of objects, keyed by the identifier given to each external
 * object placeholder in Interface Builder, that the placeholders resolve to. */
UIKIT_EXTERN UINibOptionsKey const UINibExternalObjects;

@interface NSBundle (UINibLoadingAdditions)
/* Instantiates the nib named name in the bundle with owner as its File's
 * Owner; returns its top-level objects. */
- (nullable NSArray *)loadNibNamed:(NSString *)name owner:(nullable id)owner
                           options:(nullable NSDictionary<UINibOptionsKey, id> *)options;
@end

@interface NSObject (UINibLoadingAdditions)
/* Sent to every object a nib instantiates once all of its connections are made. */
- (void)awakeFromNib;
/* Sent by Interface Builder's designable rendering only; never at run time. */
- (void)prepareForInterfaceBuilder;
@end

/* The former name of UINibExternalObjects. */
UIKIT_EXTERN NSString *const UINibProxiedObjectsKey;

NS_ASSUME_NONNULL_END

#endif
