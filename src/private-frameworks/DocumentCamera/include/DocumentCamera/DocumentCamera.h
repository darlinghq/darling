/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef DOCUMENTCAMERA_H
#define DOCUMENTCAMERA_H

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#endif

#define DOCUMENTCAMERA_EXPORT __attribute__((visibility("default")))

#ifdef __cplusplus
extern "C" {
#endif

/* Orientations are numbered as in UIImageOrientation: up, down, left, right, then the same four mirrored. */
DOCUMENTCAMERA_EXPORT long dc_orientationByRotatingLeft(long orientation);
DOCUMENTCAMERA_EXPORT long dc_orientationByRotatingRight(long orientation);
/* The number of clockwise quarter turns; mirroring does not change it. */
DOCUMENTCAMERA_EXPORT long dc_clockwiseRotationsFromUpToMatchOrientation(long orientation);

#ifdef __cplusplus
}
#endif

#ifdef __OBJC__
/* Placeholders: a message that NSObject does not answer is logged and returns zero. */
DOCUMENTCAMERA_EXPORT @interface ICDocCamImageFilters : NSObject
@end

DOCUMENTCAMERA_EXPORT @interface ICDocCamImageQuad : NSObject
@end
#endif

#endif
