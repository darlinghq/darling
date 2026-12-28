// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Keywords of the Internet Printing Protocol (RFC 8011, PWG 5100.13)
EXPORT NSString *const PKCopiesKey = @"copies";
EXPORT NSString *const PKDuplexKey = @"sides";
EXPORT NSString *const PKFileTypeKey = @"document-format";
EXPORT NSString *const PKOutputModeKey = @"print-color-mode";
EXPORT NSString *const PKOutputModeAutoGray = @"auto-monochrome";
EXPORT NSString *const PKOutputModeGray = @"monochrome";
EXPORT NSString *const PKOutputModeProcessGray = @"process-monochrome";
EXPORT NSString *const PKPageCountKey = @"job-impressions";
EXPORT NSString *const PKPageNumberKey = @"job-impressions-completed";

EXPORT NSString *const PKPrinterReasonsChangedNotification = @"PKPrinterReasonsChangedNotification";

// GUESS: the text is the name. On macOS it is longer.
EXPORT NSString *const PKiCloudPrintersChangedNotification = @"PKiCloudPrintersChangedNotification";

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(PKDefaults)
DARLING_STUB_CLASS(PKJob)
DARLING_STUB_CLASS(PKPrintSettings)
DARLING_STUB_CLASS(PKPrinter)
DARLING_STUB_CLASS(PKPrinterBrowser)
