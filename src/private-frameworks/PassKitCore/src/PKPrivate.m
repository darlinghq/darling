// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(PKCurrencyAmount)
DARLING_STUB_CLASS(PKPaymentService)
DARLING_STUB_CLASS(PKPaymentSetupConfiguration)
DARLING_STUB_CLASS(PKWalletVisibility)

// Stub: which networks belong to which type is not known here, so no type has one.
NSString *PKLegacyTransitNetworkIdentifierForCredentialType(NSInteger type)
{
	NSLog(@"STUB: PKLegacyTransitNetworkIdentifierForCredentialType(%ld) called", (long)type);
	return nil;
}
