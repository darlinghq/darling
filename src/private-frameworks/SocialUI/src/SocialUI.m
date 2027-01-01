// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#import <darling-stub-class.h>

// AppKit.h does not declare this class, neither here nor on macOS.
@interface NSTokenAttachmentCell : NSTextAttachmentCell
@end

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so no recipient is found or shown.
DARLING_STUB_CLASS_OF(SOChatViewController, NSViewController)
DARLING_STUB_SUBCLASS(SOAddRecipientFieldViewController, SOChatViewController)
DARLING_STUB_CLASS_OF(SOChatDisplayController, NSResponder)
DARLING_STUB_SUBCLASS(SOInputLineViewController, SOChatViewController)
DARLING_STUB_SUBCLASS(SONewChatDisplayController, SOChatDisplayController)
DARLING_STUB_SUBCLASS(SORecipientBarViewController, SOChatViewController)
DARLING_STUB_CLASS_OF(SOTokenAttachmentCell, NSTokenAttachmentCell)
DARLING_STUB_CLASS_OF(SOTokenField, NSTokenField)
DARLING_STUB_SUBCLASS(SOTokenFieldController, SOAddRecipientFieldViewController)

EXPORT NSString *const SOChatDisplayControllerRecipientsDidChangeNotification = @"SOChatDisplayControllerRecipientsDidChangeNotification";

EXPORT NSBundle *SOUIBundle(void)
{
	return [NSBundle bundleForClass:[SOTokenField class]];
}
