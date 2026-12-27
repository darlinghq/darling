/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MailUI/MailUI.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "MailUI.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void MailUIForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

// The class is asked, not super: NSTokenAttachmentCell gives a void signature for every selector.
#define MAILUI_FWD_CLASS(Cls) \
	MAILUI_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { MailUIForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [object_getClass(self) instanceMethodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { MailUIForwardInvocation(self, inv); } \
	@end

MAILUI_FWD_CLASS(MUIAvatarViewController)
MAILUI_FWD_CLASS(MUICatchUpFeedbackController)
MAILUI_FWD_CLASS(MUICategoryMailboxCountHelper)
MAILUI_FWD_CLASS(MUIFlagIconFactory)
MAILUI_FWD_CLASS(MUIFramework)
MAILUI_FWD_CLASS(MUIHighlightedMessagesController)
MAILUI_FWD_CLASS(MUIHighlightedMessagesViewControllerFactory)
MAILUI_FWD_CLASS(MUILocalizedAccessibilityStrings)
MAILUI_FWD_CLASS(MUILocalizedBlackPearlStrings)
MAILUI_FWD_CLASS(MUILocalizedBocceBallStrings)
MAILUI_FWD_CLASS(MUILocalizedDialogStrings)
MAILUI_FWD_CLASS(MUILocalizedMessageListStrings)
MAILUI_FWD_CLASS(MUIMailboxFilter)
MAILUI_FWD_CLASS(MUIManagedDeviceRestrictions)
MAILUI_FWD_CLASS(MUIManualSummaryController)
MAILUI_FWD_CLASS(MUIManualSummaryViewManager)
MAILUI_FWD_CLASS(MUIManualSummaryViewModel)
MAILUI_FWD_CLASS(MUIMessageListObjectProxy)
MAILUI_FWD_CLASS(MUIOpenWithApplicationHelper)
MAILUI_FWD_CLASS(MUIOriginalMessageInfo)
MAILUI_FWD_CLASS(MUIRecategorizationMenuController)
MAILUI_FWD_CLASS(MUIRecategorizationViewModel)
MAILUI_FWD_CLASS(MUIRemoteImageCollector)
MAILUI_FWD_CLASS(MUISearchInAllMailboxesSuggestion)
MAILUI_FWD_CLASS(MUISearchRankedSuggester)
MAILUI_FWD_CLASS(MUISearchRecentSuggester)
MAILUI_FWD_CLASS(MUISearchResultsSuggester)
MAILUI_FWD_CLASS(MUISearchSenderQueryManager)
MAILUI_FWD_CLASS(MUISearchSuggestion)
MAILUI_FWD_CLASS(MUISearchSuggestionCategory)
MAILUI_FWD_CLASS(MUISearchSuggestionPhraseManager)
MAILUI_FWD_CLASS(MUISearchSuggestionsGenerator)
MAILUI_FWD_CLASS(MUISuggestionToken)
MAILUI_FWD_CLASS(MUITokenAddress)
MAILUI_FWD_CLASS(MUIWKWebViewConfigurationManager)
MAILUI_FWD_CLASS(MUIWebAttachment)
MAILUI_FWD_CLASS(MUIWebDocument)
MAILUI_FWD_CLASS(MUIiCloudMailCleanupService)
MAILUI_FWD_CLASS(MessageListCellLayoutValuesHelper)
MAILUI_FWD_CLASS(MUIAboutCategoriesViewController)
MAILUI_FWD_CLASS(MUIAddressField)
MAILUI_FWD_CLASS(MUIAddressTokenAttachmentCell)
MAILUI_FWD_CLASS(MUIAppleIntelligenceOnboardingViewController)
MAILUI_FWD_CLASS(MUIAppleIntelligenceOnboardingWindowController)
MAILUI_FWD_CLASS(MUIAttachmentInfo)
MAILUI_FWD_CLASS(MUICollectionCellView)
MAILUI_FWD_CLASS(MUICollectionView)
MAILUI_FWD_CLASS(MUIMenuItem)
MAILUI_FWD_CLASS(MUIMessageListTableCellView)
MAILUI_FWD_CLASS(MUIResultSuggestion)
MAILUI_FWD_CLASS(MUIRichTableRowView)
MAILUI_FWD_CLASS(MUISearchAtomSuggestion)
MAILUI_FWD_CLASS(MUISearchInstantAnswersSuggestion)
MAILUI_FWD_CLASS(MUIWebDocumentView)
MAILUI_FWD_CLASS(ToCCIndicator)
MAILUI_FWD_CLASS(MUIContactSuggestion)
MAILUI_FWD_CLASS(MUIDocumentSuggestion)
MAILUI_FWD_CLASS(MUIGenericSuggestion)
MAILUI_FWD_CLASS(MUILinkSuggestion)
MAILUI_FWD_CLASS(MUILocationSuggestion)
MAILUI_FWD_CLASS(MUIRichMessageCellBase)
MAILUI_FWD_CLASS(RichMessageCellView)
MAILUI_FWD_CLASS(RichMessageChildCellView)

#undef MAILUI_FWD_CLASS
