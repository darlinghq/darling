/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef WORKFLOWKIT_SHIM_H
#define WORKFLOWKIT_SHIM_H

#import <WorkflowKit/WorkflowKit.h>

NS_ASSUME_NONNULL_BEGIN

/* External classes declared for Swift ClangImporter without polluting public SDK headers. */
@interface WFIcon : NSObject
@end

@interface WFExecutableAppShortcut : NSObject
@end

@interface WFDatabase (DarlingTransactionLock)
- (NSRecursiveLock *)_darlingTransactionLock;
@end

NS_ASSUME_NONNULL_END

#endif /* WORKFLOWKIT_SHIM_H */
