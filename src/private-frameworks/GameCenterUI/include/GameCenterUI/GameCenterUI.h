/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef DARLING_GAMECENTERUI_H
#define DARLING_GAMECENTERUI_H

/* The Objective-C types that the Swift API of GameCenterUI names. */
#import <Foundation/Foundation.h>

@interface GKDashboardRequest : NSObject
@end

/* Only named in a signature and defined elsewhere, so nothing here may link against the class. */
__attribute__((objc_runtime_visible))
@interface GKGameRecord : NSObject
@end

#endif
