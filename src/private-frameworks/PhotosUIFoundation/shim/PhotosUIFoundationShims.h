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

#ifndef PHOTOSUIFOUNDATION_SHIMS_H
#define PHOTOSUIFOUNDATION_SHIMS_H

#import <Foundation/Foundation.h>

typedef struct PXSimpleIndexPath {
    NSInteger dataSourceIdentifier;
    NSInteger section;
    NSInteger item;
    NSInteger subitem;
} PXSimpleIndexPath;

extern const PXSimpleIndexPath PXSimpleIndexPathNull;

#endif /* PHOTOSUIFOUNDATION_SHIMS_H */
