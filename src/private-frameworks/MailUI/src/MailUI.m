/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MailUI/MailUI.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "MailUI.m must be compiled with MRC (-fno-objc-arc)"
#endif

MAILUI_EXPORT NSString * const DefaultsKeyViewMessagesWithDarkBackgrounds = @"ViewMessagesWithDarkBackgrounds";
MAILUI_EXPORT NSString * const MFImageGlyphAccountInfoUnread = @"circlebadge.fill";
MAILUI_EXPORT NSString * const MFImageGlyphAccountInfoUnreadHeader = @"circlebadge.fill";
MAILUI_EXPORT NSString * const MFImageGlyphAddLink = @"link.badge.plus";
MAILUI_EXPORT NSString * const MFImageGlyphAddressHistoryPerson = @"person.crop.circle";
MAILUI_EXPORT NSString * const MFImageGlyphCloseXMark = @"xmark";
MAILUI_EXPORT NSString * const MFImageGlyphCommonAlert = @"exclamationmark.triangle.fill";
MAILUI_EXPORT NSString * const MFImageGlyphCommonAscendingSort = @"chevron.up";
MAILUI_EXPORT NSString * const MFImageGlyphCommonBlockedSender = @"nosign";
MAILUI_EXPORT NSString * const MFImageGlyphCommonDescendingSort = @"chevron.down";
MAILUI_EXPORT NSString * const MFImageGlyphCommonOffline = @"bolt.horizontal.circle.fill";
MAILUI_EXPORT NSString * const MFImageGlyphCommonScrollArrowDown = @"arrowtriangle.down.fill";
MAILUI_EXPORT NSString * const MFImageGlyphCommonScrollArrowUp = @"arrowtriangle.up.fill";
MAILUI_EXPORT NSString * const MFImageGlyphComposeAttachmentsPlaceholder = @"arrow.down.circle";
MAILUI_EXPORT NSString * const MFImageGlyphComposeEncryptionOff = @"lock.open.fill";
MAILUI_EXPORT NSString * const MFImageGlyphComposeEncryptionOn = @"lock.fill";
MAILUI_EXPORT NSString * const MFImageGlyphComposeExcludeAttachments = @"rectangle.dashed.and.paperclip";
MAILUI_EXPORT NSString * const MFImageGlyphComposeIncludeAttachments = @"rectangle.and.paperclip";
MAILUI_EXPORT NSString * const MFImageGlyphComposeMailDrop = @"icloud.and.arrow.down";
MAILUI_EXPORT NSString * const MFImageGlyphComposePlainText = @"text.document";
MAILUI_EXPORT NSString * const MFImageGlyphComposeReply = @"arrowshape.turn.up.backward";
MAILUI_EXPORT NSString * const MFImageGlyphComposeReplyAll = @"arrowshape.turn.up.backward.2";
MAILUI_EXPORT NSString * const MFImageGlyphComposeRichText = @"richtext.page";
MAILUI_EXPORT NSString * const MFImageGlyphComposeSignature = @"checkmark.circle.fill";
MAILUI_EXPORT NSString * const MFImageGlyphComposeSignatureOff = @"xmark.seal.fill";
MAILUI_EXPORT NSString * const MFImageGlyphComposeSignatureOn = @"checkmark.seal.fill";
MAILUI_EXPORT NSString * const MFImageGlyphDecreaseQuoteLevel = @"decrease.quotelevel";
MAILUI_EXPORT NSString * const MFImageGlyphFavoritesDropDown = @"chevron.down";
MAILUI_EXPORT NSString * const MFImageGlyphFavoritesToolbarMore = @"chevron.forward.2";
MAILUI_EXPORT NSString * const MFImageGlyphFilter = @"line.3.horizontal.decrease";
MAILUI_EXPORT NSString * const MFImageGlyphFilterFollowUpMailbox = @"envelope.open.badge.clock";
MAILUI_EXPORT NSString * const MFImageGlyphFilterToggleSystemImage = @"line.3.horizontal.decrease.circle";
MAILUI_EXPORT NSString * const MFImageGlyphFilterTouchedByCleanupMailbox = @"tray.badge.sparkles";
MAILUI_EXPORT NSString * const MFImageGlyphFilteringAttachments = @"paperclip";
MAILUI_EXPORT NSString * const MFImageGlyphFilteringDisabled = @"line.horizontal.3.decrease.circle";
MAILUI_EXPORT NSString * const MFImageGlyphFilteringEnabled = @"line.horizontal.3.decrease.circle.fill";
MAILUI_EXPORT NSString * const MFImageGlyphFilteringFlagged = @"flag";
MAILUI_EXPORT NSString * const MFImageGlyphFilteringMailbox = @"tray";
MAILUI_EXPORT NSString * const MFImageGlyphFilteringUnread = @"envelope.badge";
MAILUI_EXPORT NSString * const MFImageGlyphFilteringVIP = @"star";
MAILUI_EXPORT NSString * const MFImageGlyphFocusCircle = @"moon.circle.fill";
MAILUI_EXPORT NSString * const MFImageGlyphHME = @"envelope.badge.shield.half.filled";
MAILUI_EXPORT NSString * const MFImageGlyphIncreaseQuoteLevel = @"increase.quotelevel";
MAILUI_EXPORT NSString * const MFImageGlyphInsertDrawing = @"pencil.tip.crop.circle";
MAILUI_EXPORT NSString * const MFImageGlyphInstantAnswersArrowForward = @"arrow.forward";
MAILUI_EXPORT NSString * const MFImageGlyphInstantAnswersFlightIcon = @"airplane.circle.fill";
MAILUI_EXPORT NSString * const MFImageGlyphInstantAnswersHotelIcon = @"bed.double.circle.fill";
MAILUI_EXPORT NSString * const MFImageGlyphLink = @"link";
MAILUI_EXPORT NSString * const MFImageGlyphLoadBlockedContent = @"link.icloud";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplayAttachment = @"paperclip";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplayEncrypted = @"lock.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplayEncryptionError = @"lock.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplayFlag = @"flag.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplayFoundInMailbox = @"folder.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplayFoundInSent = @"paperplane.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplayInfo = @"info.circle";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplayMailboxHeader = @"folder";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplaySignatureError = @"xmark.seal";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplaySigned = @"checkmark.seal.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplayUnread = @"circlebadge.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplayVIPFilled = @"star.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplayVIPOutline = @"star";
MAILUI_EXPORT NSString * const MFImageGlyphMessageDisplayVerified = @"checkmark.circle.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListAttachment = @"paperclip";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListBlocked = @"nosign";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListFlag = @"flag";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListFlagFilled = @"flag.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListFollowUp = @"envelope.open.badge.clock";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListHideMyEmailWarningSign = @"exclamationmark.circle.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListHighPriority = @"exclamationmark.2";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListMuteFilled = @"bell.slash.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListMuteOutline = @"bell.slash";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListSwipeAddReadLater = @"clock.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListSwipeArchive = @"archivebox.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListSwipeDelete = @"trash.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListSwipeRead = @"envelope.open.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListSwipeRemoveFollowUp = @"bell.slash.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListSwipeRemoveReadLater = @"clock.badge.xmark.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListSwipeUnread = @"envelope.badge.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListSwipeUpdateReadLater = @"clock.badge.checkmark.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListThread = @"arrow.up.arrow.down";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListUnread = @"circlebadge.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListUnreadOutline = @"circlebadge";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListVIPFilled = @"star.fill";
MAILUI_EXPORT NSString * const MFImageGlyphMessageListVIPOutline = @"star";
MAILUI_EXPORT NSString * const MFImageGlyphMessageViewerJunk = @"xmark.bin";
MAILUI_EXPORT NSString * const MFImageGlyphMessageViewerMute = @"bell.slash";
MAILUI_EXPORT NSString * const MFImageGlyphMessageViewerNotJunk = @"arrow.up.bin";
MAILUI_EXPORT NSString * const MFImageGlyphMessageViewerUnmute = @"bell";
MAILUI_EXPORT NSString * const MFImageGlyphPasteAndMatchStyle = @"document.on.clipboard";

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
