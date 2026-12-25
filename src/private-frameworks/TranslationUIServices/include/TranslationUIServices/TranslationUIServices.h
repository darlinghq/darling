/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef TRANSLATIONUISERVICES_H
#define TRANSLATIONUISERVICES_H

#import <Foundation/Foundation.h>
#import <AppKit/NSViewController.h>
#import <ViewBridge/NSServiceViewController.h>

FOUNDATION_EXPORT NSString *const LTUIErrorDomain;
FOUNDATION_EXPORT NSString *const kLTUICPLIntervalIDParameterKey;
FOUNDATION_EXPORT NSString *const kLTUIConsentDisplayOnlyParameterKey;
FOUNDATION_EXPORT NSString *const kLTUIIgnoredAttributesParameterKey;
FOUNDATION_EXPORT NSString *const kLTUIReplacementAvailableParameterKey;
FOUNDATION_EXPORT NSString *const kLTUISkipFirstUseParameterKey;
FOUNDATION_EXPORT NSString *const kLTUISourceLocaleParameterKey;
FOUNDATION_EXPORT NSString *const kLTUISourceMetaParameterKey;
FOUNDATION_EXPORT NSString *const kLTUITargetLocaleParameterKey;
FOUNDATION_EXPORT NSString *const kLTUIViewServiceProtocol;

@interface LTUIExtensionVendorViewController : NSServiceViewController
@end

@interface LTUISourceMeta : NSObject
@end

@interface LTUITranslationViewController : NSViewController
@end

#endif
