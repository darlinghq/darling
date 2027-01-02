/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PASSKITMACHELPERTEMP_H
#define PASSKITMACHELPERTEMP_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <ViewBridge/NSRemoteViewController.h>
#import <ViewBridge/NSServiceViewController.h>

#ifndef PASSKITMACHELPERTEMP_EXPORT
#define PASSKITMACHELPERTEMP_EXPORT __attribute__((visibility("default")))
#endif

PASSKITMACHELPERTEMP_EXPORT
@interface PKCatalystPaymentAuthorizationViewController : NSViewController
@end

PASSKITMACHELPERTEMP_EXPORT
@interface PKExtensionRemoteViewController : NSRemoteViewController
@end

PASSKITMACHELPERTEMP_EXPORT
@interface PKExtensionServiceViewController : NSServiceViewController
@end

PASSKITMACHELPERTEMP_EXPORT
@interface PKMacSharedPaymentAuthorizationHostProtocolHandler : NSObject
@end

PASSKITMACHELPERTEMP_EXPORT
@interface PKPaymentAuthorizationController : NSObject
@end

PASSKITMACHELPERTEMP_EXPORT
@interface PKPaymentAuthorizationViewController : NSViewController
@end

PASSKITMACHELPERTEMP_EXPORT
@interface PKPaymentButton : NSButton
@end

PASSKITMACHELPERTEMP_EXPORT
@interface PassKitMacHelper : NSObject
@end

#endif
