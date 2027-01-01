// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so no app is found, bought or installed.
DARLING_STUB_CLASS(ASDApp)
DARLING_STUB_CLASS(ASDAppLibrary)
DARLING_STUB_CLASS(ASDAppQuery)
DARLING_STUB_CLASS(ASDInstallApps)
DARLING_STUB_CLASS(ASDJobResult)
DARLING_STUB_CLASS(ASDPurchase)
DARLING_STUB_CLASS(ASDPurchaseManager)
DARLING_STUB_CLASS(ASDSubscriptionEntitlements)

EXPORT NSString *const ASDErrorDomain = @"ASDErrorDomain";
