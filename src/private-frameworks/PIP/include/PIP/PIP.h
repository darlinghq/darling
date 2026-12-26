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

PIP_EXPORT @interface PIPAgentProxy : NSObject @end
PIP_EXPORT @interface PIPPlaybackState : NSObject @end
PIP_EXPORT @interface PIPPrerollAttributes : NSObject @end
PIP_EXPORT @interface PIPMutablePlaybackState : PIPPlaybackState @end
PIP_EXPORT @interface PIPViewController : NSViewController @end

#endif
