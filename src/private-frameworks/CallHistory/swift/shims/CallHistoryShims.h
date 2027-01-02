/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALLHISTORY_SHIMS_H
#define CALLHISTORY_SHIMS_H

#import <Foundation/Foundation.h>

/* Objective-C classes defined in CallHistory.m and named in CallHistory Swift signatures. */
@interface CHHandle : NSObject
@end

@interface CHRecentCall : NSObject
@end

#endif
