/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef IDSKVSTORE_H
#define IDSKVSTORE_H

#import <Foundation/Foundation.h>

#ifndef IDSKVSTORE_EXPORT
#define IDSKVSTORE_EXPORT __attribute__((visibility("default")))
#endif

IDSKVSTORE_EXPORT
@interface IDSKVDeleteContext : NSObject
@end

IDSKVSTORE_EXPORT
@interface IDSKVStore : NSObject
@end

#endif
