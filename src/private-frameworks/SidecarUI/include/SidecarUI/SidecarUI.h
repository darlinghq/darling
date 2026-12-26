/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef _SIDECARUI_H_
#define _SIDECARUI_H_

#import <Foundation/Foundation.h>
#import <AppKit/NSWindowController.h>
#import <AppKit/NSPopover.h>

#ifndef SIDECARUI_EXPORT
#define SIDECARUI_EXPORT __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

extern SIDECARUI_EXPORT NSString *const SidecarDisplayMenuControllerMenuItemsChangedNotification;

/* GUESS: true symbol kind, parameter types, return types, and behavior are unknown. */
SIDECARUI_EXPORT void *SidecarLocalizedWirelessString(void);
SIDECARUI_EXPORT void *SidecarRequestFromRepresentedObject(void);

#ifdef __cplusplus
}
#endif

SIDECARUI_EXPORT
@interface SidecarAlertController : NSWindowController
@end

SIDECARUI_EXPORT
@interface SidecarDisplayMenuController : NSObject
@end

SIDECARUI_EXPORT
@interface SidecarMenuController : NSObject
@end

SIDECARUI_EXPORT
@interface SidecarPopover : NSPopover
@end

#endif /* _SIDECARUI_H_ */
