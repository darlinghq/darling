/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef HYDRA_H
#define HYDRA_H

#import <Foundation/Foundation.h>

/* GUESS: the superclasses. */
__attribute__((visibility("default")))
@interface HYDExportParams : NSObject
@end

__attribute__((visibility("default")))
@interface HYDRenderer : NSObject
@end

__attribute__((visibility("default")))
@interface HYDSceneNode : NSObject
@end

__attribute__((visibility("default")))
@interface HYDStageTransformParams : NSObject
@end

#endif
