// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known. No content is converted and no alert is shown.
DARLING_STUB_CLASS(WFAlert)
DARLING_STUB_CLASS(WFAlertButton)
DARLING_STUB_CLASS(WFApplicationContext)
DARLING_STUB_CLASS(WFContentCollection)
DARLING_STUB_CLASS(WFContentItem)
DARLING_STUB_CLASS(WFRepresentation)
DARLING_STUB_SUBCLASS(WFFileRepresentation, WFRepresentation)
DARLING_STUB_CLASS(WFTemporaryFileManager)

// People see this text, so the wording is Darling's own.
EXPORT NSString *const WFCategoryAppleIntelligence = @"Intelligence features";
EXPORT NSString *const WFHandoffSourceKey = @"Source";
EXPORT NSString *const WFHandoffWorkflowControllerStateDataKey = @"WorkflowControllerStateData";
EXPORT NSString *const WFHandoffWorkflowControllerStateKey = @"WorkflowControllerState";
EXPORT NSString *const WFWorkflowActiveURLScheme = @"shortcuts-production";

// GUESS: the text is the name. On macOS it is another one with 35 characters.
EXPORT NSString *const WFHandoffContinueWorkflowActivityType = @"WFHandoffContinueWorkflowActivityType";

// The names of the other categories are not known. Unknown ones give an empty text, as on macOS.
EXPORT NSString *WFLocalizedDisplayNameForContentCategory(NSString *category)
{
	return [category isEqualToString:WFCategoryAppleIntelligence] ? category : @"";
}
