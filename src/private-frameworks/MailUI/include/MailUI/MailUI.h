/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef MAILUI_H
#define MAILUI_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <MailSupport/MailSupport.h>
#import <OnBoardingKit/OnBoardingKit.h>

#ifndef MAILUI_EXPORT
#define MAILUI_EXPORT __attribute__((visibility("default")))
#endif

/* Not in AppKit's public headers. */
@interface NSTokenAttachmentCell : NSTextAttachmentCell @end
MAILUI_EXPORT @interface MUIAvatarViewController : NSObject @end
MAILUI_EXPORT @interface MUICatchUpFeedbackController : NSObject @end
MAILUI_EXPORT @interface MUICategoryMailboxCountHelper : NSObject @end
MAILUI_EXPORT @interface MUIFlagIconFactory : NSObject @end
MAILUI_EXPORT @interface MUIFramework : NSObject @end
MAILUI_EXPORT @interface MUIHighlightedMessagesController : NSObject @end
MAILUI_EXPORT @interface MUIHighlightedMessagesViewControllerFactory : NSObject @end
MAILUI_EXPORT @interface MUILocalizedAccessibilityStrings : NSObject @end
MAILUI_EXPORT @interface MUILocalizedBlackPearlStrings : NSObject @end
MAILUI_EXPORT @interface MUILocalizedBocceBallStrings : NSObject @end
MAILUI_EXPORT @interface MUILocalizedDialogStrings : NSObject @end
MAILUI_EXPORT @interface MUILocalizedMessageListStrings : NSObject @end
MAILUI_EXPORT @interface MUIMailboxFilter : NSObject @end
MAILUI_EXPORT @interface MUIManagedDeviceRestrictions : NSObject @end
MAILUI_EXPORT @interface MUIManualSummaryController : NSObject @end
MAILUI_EXPORT @interface MUIManualSummaryViewManager : NSObject @end
MAILUI_EXPORT @interface MUIManualSummaryViewModel : NSObject @end
MAILUI_EXPORT @interface MUIMessageListObjectProxy : NSObject @end
MAILUI_EXPORT @interface MUIOpenWithApplicationHelper : NSObject @end
MAILUI_EXPORT @interface MUIOriginalMessageInfo : NSObject @end
MAILUI_EXPORT @interface MUIRecategorizationMenuController : NSObject @end
MAILUI_EXPORT @interface MUIRecategorizationViewModel : NSObject @end
MAILUI_EXPORT @interface MUIRemoteImageCollector : NSObject @end
MAILUI_EXPORT @interface MUISearchInAllMailboxesSuggestion : NSObject @end
MAILUI_EXPORT @interface MUISearchRankedSuggester : NSObject @end
MAILUI_EXPORT @interface MUISearchRecentSuggester : NSObject @end
MAILUI_EXPORT @interface MUISearchResultsSuggester : NSObject @end
MAILUI_EXPORT @interface MUISearchSenderQueryManager : NSObject @end
MAILUI_EXPORT @interface MUISearchSuggestion : NSObject @end
MAILUI_EXPORT @interface MUISearchSuggestionCategory : NSObject @end
MAILUI_EXPORT @interface MUISearchSuggestionPhraseManager : NSObject @end
MAILUI_EXPORT @interface MUISearchSuggestionsGenerator : NSObject @end
MAILUI_EXPORT @interface MUISuggestionToken : NSObject @end
MAILUI_EXPORT @interface MUITokenAddress : NSObject @end
MAILUI_EXPORT @interface MUIWKWebViewConfigurationManager : NSObject @end
MAILUI_EXPORT @interface MUIWebAttachment : NSObject @end
MAILUI_EXPORT @interface MUIWebDocument : NSObject @end
MAILUI_EXPORT @interface MUIiCloudMailCleanupService : NSObject @end
MAILUI_EXPORT @interface MessageListCellLayoutValuesHelper : NSObject @end
MAILUI_EXPORT @interface MUIAboutCategoriesViewController : NSViewController @end
MAILUI_EXPORT @interface MUIAddressField : NSControl @end
MAILUI_EXPORT @interface MUIAddressTokenAttachmentCell : NSTokenAttachmentCell @end
MAILUI_EXPORT @interface MUIAppleIntelligenceOnboardingViewController : OBTemplateContainerViewController @end
MAILUI_EXPORT @interface MUIAppleIntelligenceOnboardingWindowController : NSWindowController @end
MAILUI_EXPORT @interface MUIAttachmentInfo : MSAttachmentInfo @end
MAILUI_EXPORT @interface MUICollectionCellView : NSView @end
MAILUI_EXPORT @interface MUICollectionView : NSView @end
MAILUI_EXPORT @interface MUIMenuItem : NSMenuItem @end
MAILUI_EXPORT @interface MUIMessageListTableCellView : NSTableCellView @end
MAILUI_EXPORT @interface MUIResultSuggestion : MUISearchSuggestion @end
MAILUI_EXPORT @interface MUIRichTableRowView : NSTableRowView @end
MAILUI_EXPORT @interface MUISearchAtomSuggestion : MUISearchSuggestion @end
MAILUI_EXPORT @interface MUISearchInstantAnswersSuggestion : MUISearchSuggestion @end
MAILUI_EXPORT @interface MUIWebDocumentView : NSView @end
MAILUI_EXPORT @interface ToCCIndicator : NSTextField @end
MAILUI_EXPORT @interface MUIContactSuggestion : MUISearchAtomSuggestion @end
MAILUI_EXPORT @interface MUIDocumentSuggestion : MUIResultSuggestion @end
MAILUI_EXPORT @interface MUIGenericSuggestion : MUISearchAtomSuggestion @end
MAILUI_EXPORT @interface MUILinkSuggestion : MUIResultSuggestion @end
MAILUI_EXPORT @interface MUILocationSuggestion : MUIResultSuggestion @end
MAILUI_EXPORT @interface MUIRichMessageCellBase : MUIMessageListTableCellView @end
MAILUI_EXPORT @interface RichMessageCellView : MUIRichMessageCellBase @end
MAILUI_EXPORT @interface RichMessageChildCellView : MUIRichMessageCellBase @end

#endif
