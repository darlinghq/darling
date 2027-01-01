/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CORECDPUI_H
#define CORECDPUI_H

#import <Foundation/Foundation.h>

#define CORECDPUI_EXPORT __attribute__((visibility("default")))

CORECDPUI_EXPORT @interface CDPUIDeviceToDeviceEncryptionFlowContext : NSObject
@end

CORECDPUI_EXPORT @interface CDPUIDeviceToDeviceEncryptionHelper : NSObject
@end

#endif
