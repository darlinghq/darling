/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PIP_H
#define PIP_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

#ifndef PIP_EXPORT
#define PIP_EXPORT __attribute__((visibility("default")))
#endif

PIP_EXPORT extern NSString * const PIPMachServiceName;

/* GUESS: signatures unknown. */
PIP_EXPORT void *PIPContentTypeCopyDescription(void);
PIP_EXPORT void *PIPControlStyleCopyDescription(void);
PIP_EXPORT void *PIPPrerollContentTypeCopyDescription(void);
PIP_EXPORT void *_PIPLogError(void);

PIP_EXPORT @interface PIPAgentProxy : NSObject @end
PIP_EXPORT @interface PIPPlaybackState : NSObject @end
PIP_EXPORT @interface PIPPrerollAttributes : NSObject @end
PIP_EXPORT @interface PIPMutablePlaybackState : PIPPlaybackState @end
PIP_EXPORT @interface PIPViewController : NSViewController @end

#endif
