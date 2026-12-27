/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef BACKUP_H
#define BACKUP_H

#import <Foundation/Foundation.h>
#import <QuartzCore/CALayer.h>

#ifndef BACKUP_EXPORT
#define BACKUP_EXPORT __attribute__((visibility("default")))
#endif

BACKUP_EXPORT @interface BUStarfieldTimelineLayer : CALayer @end

#endif
