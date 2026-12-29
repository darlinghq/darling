/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CONTACTSUICORE_CONTACTSUICORE_H
#define CONTACTSUICORE_CONTACTSUICORE_H

#import <Foundation/Foundation.h>

/* Their methods are not known: a message that they do not understand is logged and returns zero. */
__attribute__((visibility("default"))) @interface CNContactsAppIntentDependencyManager : NSObject
@end

__attribute__((visibility("default"))) @interface CNUIMeContactMonitor : NSObject
@end

#endif
