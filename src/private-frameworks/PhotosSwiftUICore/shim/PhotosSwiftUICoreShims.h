/*
 * Copyright (C) 2026 Darling Developers
 *
 * This file is part of Darling.
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef PHOTOSSWIFTUICORE_SHIMS_H
#define PHOTOSSWIFTUICORE_SHIMS_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *PXActionType NS_TYPED_EXTENSIBLE_ENUM;

@protocol PXFastEnumeration <NSObject, NSFastEnumeration>
@end

@protocol PXMenuElement <NSObject>
@end

NS_ASSUME_NONNULL_END

#endif /* PHOTOSSWIFTUICORE_SHIMS_H */
