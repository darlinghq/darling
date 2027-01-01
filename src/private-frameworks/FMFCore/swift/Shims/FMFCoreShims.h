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

#ifndef FMFCORE_SHIMS_H
#define FMFCORE_SHIMS_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface FMSystemInfo : NSObject
@end

@interface FMFFence : NSObject
@end

typedef enum SPMotionActivityState : NSInteger {
    SPMotionActivityStateUnknown = 0,
    SPMotionActivityStateStationary = 1,
    SPMotionActivityStateWalking = 2,
    SPMotionActivityStateRunning = 3,
    SPMotionActivityStateAutomotive = 4,
    SPMotionActivityStateCycling = 5,
} SPMotionActivityState;

NS_ASSUME_NONNULL_END

#endif /* FMFCORE_SHIMS_H */
