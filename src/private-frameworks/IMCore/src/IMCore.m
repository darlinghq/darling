// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define IMCORE_EXPORT __attribute__((visibility("default")))

// GUESS: the type and the texts. Nothing posts these notifications.
IMCORE_EXPORT NSString * const IMDaemonConnectionLostNotification = @"IMDaemonConnectionLostNotification";
IMCORE_EXPORT NSString * const IMDaemonDidConnectNotification = @"IMDaemonDidConnectNotification";
IMCORE_EXPORT NSString * const IMDaemonDidDisconnectNotification = @"IMDaemonDidDisconnectNotification";

// Stubs: the methods and superclasses of these classes are not known.
DARLING_STUB_CLASS(IMAccount)
DARLING_STUB_CLASS(IMAccountController)
DARLING_STUB_CLASS(IMChatRegistry)
DARLING_STUB_CLASS(IMDaemonController)
DARLING_STUB_CLASS(IMHandle)
DARLING_STUB_CLASS(IMServiceImpl)
