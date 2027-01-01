// CFLAGS: -Isrc/private-frameworks/MailUI/include -Isrc/private-frameworks/MailSupport/include -Isrc/private-frameworks/OnBoardingKit/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework MailUI -framework AppKit -framework MailSupport -framework OnBoardingKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for MailUI.framework (MRC). */

#if !defined(__LP64__)
#error "mailui.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <MailUI/MailUI.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "mailui.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/MailUI.framework/Versions/A/MailUI";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_DefaultsKeyViewMessagesWithDarkBackgrounds", "_EMCategoryTypeForBucket", "_MFImageGlyphAccountInfoUnread", "_MFImageGlyphAccountInfoUnreadHeader",
	"_MFImageGlyphAddLink", "_MFImageGlyphAddressHistoryPerson", "_MFImageGlyphCloseXMark", "_MFImageGlyphCommonAlert", "_MFImageGlyphCommonAscendingSort",
	"_MFImageGlyphCommonBlockedSender", "_MFImageGlyphCommonDescendingSort", "_MFImageGlyphCommonOffline", "_MFImageGlyphCommonScrollArrowDown",
	"_MFImageGlyphCommonScrollArrowUp", "_MFImageGlyphComposeAttachmentsPlaceholder", "_MFImageGlyphComposeEncryptionOff",
	"_MFImageGlyphComposeEncryptionOn", "_MFImageGlyphComposeExcludeAttachments", "_MFImageGlyphComposeIncludeAttachments", "_MFImageGlyphComposeMailDrop",
	"_MFImageGlyphComposePlainText", "_MFImageGlyphComposeReply", "_MFImageGlyphComposeReplyAll", "_MFImageGlyphComposeRichText",
	"_MFImageGlyphComposeSignature", "_MFImageGlyphComposeSignatureOff", "_MFImageGlyphComposeSignatureOn", "_MFImageGlyphDecreaseQuoteLevel",
	"_MFImageGlyphFavoritesDropDown", "_MFImageGlyphFavoritesToolbarMore", "_MFImageGlyphFilter", "_MFImageGlyphFilterFollowUpMailbox",
	"_MFImageGlyphFilterToggleSystemImage", "_MFImageGlyphFilterTouchedByCleanupMailbox", "_MFImageGlyphFilteringAttachments",
	"_MFImageGlyphFilteringDisabled", "_MFImageGlyphFilteringEnabled", "_MFImageGlyphFilteringFlagged", "_MFImageGlyphFilteringMailbox",
	"_MFImageGlyphFilteringUnread", "_MFImageGlyphFilteringVIP", "_MFImageGlyphFocusCircle", "_MFImageGlyphHME", "_MFImageGlyphIncreaseQuoteLevel",
	"_MFImageGlyphInsertDrawing", "_MFImageGlyphInstantAnswersArrowForward", "_MFImageGlyphInstantAnswersFlightIcon",
	"_MFImageGlyphInstantAnswersHotelIcon", "_MFImageGlyphLink", "_MFImageGlyphLoadBlockedContent", "_MFImageGlyphMessageDisplayAttachment",
	"_MFImageGlyphMessageDisplayEncrypted", "_MFImageGlyphMessageDisplayEncryptionError", "_MFImageGlyphMessageDisplayFlag",
	"_MFImageGlyphMessageDisplayFoundInMailbox", "_MFImageGlyphMessageDisplayFoundInSent", "_MFImageGlyphMessageDisplayInfo",
	"_MFImageGlyphMessageDisplayMailboxHeader", "_MFImageGlyphMessageDisplaySignatureError", "_MFImageGlyphMessageDisplaySigned",
	"_MFImageGlyphMessageDisplayUnread", "_MFImageGlyphMessageDisplayVIPFilled", "_MFImageGlyphMessageDisplayVIPOutline",
	"_MFImageGlyphMessageDisplayVerified", "_MFImageGlyphMessageListAttachment", "_MFImageGlyphMessageListBlocked", "_MFImageGlyphMessageListFlag",
	"_MFImageGlyphMessageListFlagFilled", "_MFImageGlyphMessageListFollowUp", "_MFImageGlyphMessageListHideMyEmailWarningSign",
	"_MFImageGlyphMessageListHighPriority", "_MFImageGlyphMessageListMuteFilled", "_MFImageGlyphMessageListMuteOutline",
	"_MFImageGlyphMessageListSwipeAddReadLater", "_MFImageGlyphMessageListSwipeArchive", "_MFImageGlyphMessageListSwipeDelete",
	"_MFImageGlyphMessageListSwipeRead", "_MFImageGlyphMessageListSwipeRemoveFollowUp", "_MFImageGlyphMessageListSwipeRemoveReadLater",
	"_MFImageGlyphMessageListSwipeUnread", "_MFImageGlyphMessageListSwipeUpdateReadLater", "_MFImageGlyphMessageListThread",
	"_MFImageGlyphMessageListUnread", "_MFImageGlyphMessageListUnreadOutline", "_MFImageGlyphMessageListVIPFilled", "_MFImageGlyphMessageListVIPOutline",
	"_MFImageGlyphMessageViewerJunk", "_MFImageGlyphMessageViewerMute", "_MFImageGlyphMessageViewerNotJunk", "_MFImageGlyphMessageViewerUnmute",
	"_MFImageGlyphPasteAndMatchStyle", "_MFImageGlyphQuickReplySend", "_MFImageGlyphQuoteLevel", "_MFImageGlyphReadLater",
	"_MFImageGlyphSearchDefaultLink", "_MFImageGlyphSearchDefaultLocation", "_MFImageGlyphSendLater", "_MFImageGlyphShowWritingTools",
	"_MFImageGlyphSidebarAddMailbox", "_MFImageGlyphSidebarAllInboxes", "_MFImageGlyphSidebarAllMailboxes", "_MFImageGlyphSidebarArchive",
	"_MFImageGlyphSidebarBusinesses", "_MFImageGlyphSidebarDrafts", "_MFImageGlyphSidebarError", "_MFImageGlyphSidebarFlagFilled",
	"_MFImageGlyphSidebarFlagged", "_MFImageGlyphSidebarFolder", "_MFImageGlyphSidebarFollowUp", "_MFImageGlyphSidebarInbox", "_MFImageGlyphSidebarJunk",
	"_MFImageGlyphSidebarOutbox", "_MFImageGlyphSidebarReadLater", "_MFImageGlyphSidebarSendLater", "_MFImageGlyphSidebarSent",
	"_MFImageGlyphSidebarSmartMailbox", "_MFImageGlyphSidebarTrash", "_MFImageGlyphSidebarVIPs", "_MFImageGlyphToolbarInsertAttachment",
	"_MFImageGlyphToolbarInsertOriginalAttachment", "_MFImageGlyphToolbarInsertPhoto", "_MFImageGlyphToolbarViewOptions",
	"_MFImageGlyphToolbarViewOptionsCircle", "_MFImageGlyphTouchBarArchive", "_MFImageGlyphTouchBarCompose", "_MFImageGlyphTouchBarDrafts",
	"_MFImageGlyphTouchBarFlagClear", "_MFImageGlyphTouchBarForward", "_MFImageGlyphTouchBarGenericMailbox", "_MFImageGlyphTouchBarGoBack",
	"_MFImageGlyphTouchBarInbox", "_MFImageGlyphTouchBarJunk", "_MFImageGlyphTouchBarMarkAsRead", "_MFImageGlyphTouchBarMarkAsUnread",
	"_MFImageGlyphTouchBarMarkup", "_MFImageGlyphTouchBarMoveChevron", "_MFImageGlyphTouchBarMoveTo", "_MFImageGlyphTouchBarRelatedMessages",
	"_MFImageGlyphTouchBarReply", "_MFImageGlyphTouchBarReplyAll", "_MFImageGlyphTouchBarSend", "_MFImageGlyphTouchBarSent",
	"_MFImageGlyphTouchBarSidebar", "_MFImageGlyphTouchBarTrash", "_MUIAccessibilityIdentifierForBucket", "_MUIAddressPasteboardType",
	"_MUIBucketAllowsPriorityMessageDisplay", "_MUIBucketFromEMCategoryType", "_MUICGRectFromNSDictionary", "_MUIComposeGroupIdentifier",
	"_MUIContextMenuAbsoluteLinkURLKey", "_MUIContextMenuAttachmentIdentifierKey", "_MUIContextMenuSelectedAttachmentIdentifiersKey",
	"_MUIContextMenuSelectionIsRichLinkKey", "_MUIContextMenuSelectionIsWebAddressKey", "_MUICustomImageGlyphNameEditLink",
	"_MUICustomImageGlyphNameRemoveLink", "_MUICustomImageGlyphNameRemoveStyle", "_MUICustomImageGlyphNameUnsubscribe", "_MUIKeyPathAddresses",
	"_MUILocalizedOnboardingStringPrimaryInformation", "_MUILocalizedStringFromBucket", "_MUIManagedDeviceRestrictionApplicationAccessDomain",
	"_MUIMessageListObjectProxyGeneratedNoSenderNotification", "_MUIMessageListObjectProxyKeyPathAttachmentString",
	"_MUIMessageListObjectProxyKeyPathFirstFlagName", "_MUIMessageListTableCellViewLayoutString", "_MUIOnboardingTipFromBucket",
	"_MUIOnboardingTipKeyForTip", "_MUIPlatformTextColorForBucket", "_MUIRichMessageCellBaseKeyPathDateLabelTextEncapsulation",
	"_MUIRichMessageCellBaseKeyPathDateTimeString", "_MUIRichMessageCellBaseKeyPathFirstFlagImage", "_MUISolariumFeatureEnabled", "_MUIStringFromBucket",
	"_MUIStringKeyOpenMultipleAttachmentTitle", "_MUIStringKeyOpenOneAttachmentTitle", "_MUIStringKeyQuickLookMultipleAttachmentsTitle",
	"_MUIStringKeyQuickLookOneAttachmentTitle", "_MUIStringKeySaveButton", "_MUIStringKeySaveMultipleAttachmentsTitle",
	"_MUIStringKeySaveOneAttachmentTitle", "_MUIStringKeyShare", "_MUIStringKeyViewAttachmentAsIconTitle", "_MUIStringKeyViewAttachmentInPlaceTitle",
	"_MUISuggestionsPasteboardType", "_MUITimeSensitiveImageNameForCategoryType", "_MUIUserFontChangedNotification",
	"_MUIWebDocumentContextKeyLocalizedStrings", "_MUIWebDocumentPasteboardType", "_MessageViewAppearanceChangedNotification",
	"_OBJC_CLASS_$_MUIAboutCategoriesViewController", "_OBJC_CLASS_$_MUIAddressField", "_OBJC_CLASS_$_MUIAddressTokenAttachmentCell",
	"_OBJC_CLASS_$_MUIAppleIntelligenceOnboardingViewController", "_OBJC_CLASS_$_MUIAppleIntelligenceOnboardingWindowController",
	"_OBJC_CLASS_$_MUIAttachmentInfo", "_OBJC_CLASS_$_MUIAvatarViewController", "_OBJC_CLASS_$_MUICatchUpFeedbackController",
	"_OBJC_CLASS_$_MUICategoryMailboxCountHelper", "_OBJC_CLASS_$_MUICollectionCellView", "_OBJC_CLASS_$_MUICollectionView",
	"_OBJC_CLASS_$_MUIContactSuggestion", "_OBJC_CLASS_$_MUIDocumentSuggestion", "_OBJC_CLASS_$_MUIFlagIconFactory", "_OBJC_CLASS_$_MUIFramework",
	"_OBJC_CLASS_$_MUIGenericSuggestion", "_OBJC_CLASS_$_MUIHighlightedMessagesController", "_OBJC_CLASS_$_MUIHighlightedMessagesViewControllerFactory",
	"_OBJC_CLASS_$_MUILinkSuggestion", "_OBJC_CLASS_$_MUILocalizedAccessibilityStrings", "_OBJC_CLASS_$_MUILocalizedBlackPearlStrings",
	"_OBJC_CLASS_$_MUILocalizedBocceBallStrings", "_OBJC_CLASS_$_MUILocalizedDialogStrings", "_OBJC_CLASS_$_MUILocalizedMessageListStrings",
	"_OBJC_CLASS_$_MUILocationSuggestion", "_OBJC_CLASS_$_MUIMailboxFilter", "_OBJC_CLASS_$_MUIManagedDeviceRestrictions",
	"_OBJC_CLASS_$_MUIManualSummaryController", "_OBJC_CLASS_$_MUIManualSummaryViewManager", "_OBJC_CLASS_$_MUIManualSummaryViewModel",
	"_OBJC_CLASS_$_MUIMenuItem", "_OBJC_CLASS_$_MUIMessageListObjectProxy", "_OBJC_CLASS_$_MUIMessageListTableCellView",
	"_OBJC_CLASS_$_MUIOpenWithApplicationHelper", "_OBJC_CLASS_$_MUIOriginalMessageInfo", "_OBJC_CLASS_$_MUIRecategorizationMenuController",
	"_OBJC_CLASS_$_MUIRecategorizationViewModel", "_OBJC_CLASS_$_MUIRemoteImageCollector", "_OBJC_CLASS_$_MUIResultSuggestion",
	"_OBJC_CLASS_$_MUIRichMessageCellBase", "_OBJC_CLASS_$_MUIRichTableRowView", "_OBJC_CLASS_$_MUISearchAtomSuggestion",
	"_OBJC_CLASS_$_MUISearchInAllMailboxesSuggestion", "_OBJC_CLASS_$_MUISearchInstantAnswersSuggestion", "_OBJC_CLASS_$_MUISearchRankedSuggester",
	"_OBJC_CLASS_$_MUISearchRecentSuggester", "_OBJC_CLASS_$_MUISearchResultsSuggester", "_OBJC_CLASS_$_MUISearchSenderQueryManager",
	"_OBJC_CLASS_$_MUISearchSuggestion", "_OBJC_CLASS_$_MUISearchSuggestionCategory", "_OBJC_CLASS_$_MUISearchSuggestionPhraseManager",
	"_OBJC_CLASS_$_MUISearchSuggestionsGenerator", "_OBJC_CLASS_$_MUISuggestionToken", "_OBJC_CLASS_$_MUITokenAddress",
	"_OBJC_CLASS_$_MUIWKWebViewConfigurationManager", "_OBJC_CLASS_$_MUIWebAttachment", "_OBJC_CLASS_$_MUIWebDocument", "_OBJC_CLASS_$_MUIWebDocumentView",
	"_OBJC_CLASS_$_MUIiCloudMailCleanupService", "_OBJC_CLASS_$_MessageListCellLayoutValuesHelper", "_OBJC_CLASS_$_RichMessageCellView",
	"_OBJC_CLASS_$_RichMessageChildCellView", "_OBJC_CLASS_$_ToCCIndicator", "_OBJC_METACLASS_$_MUIAboutCategoriesViewController",
	"_OBJC_METACLASS_$_MUIAddressField", "_OBJC_METACLASS_$_MUIAddressTokenAttachmentCell",
	"_OBJC_METACLASS_$_MUIAppleIntelligenceOnboardingViewController", "_OBJC_METACLASS_$_MUIAppleIntelligenceOnboardingWindowController",
	"_OBJC_METACLASS_$_MUIAttachmentInfo", "_OBJC_METACLASS_$_MUIAvatarViewController", "_OBJC_METACLASS_$_MUICatchUpFeedbackController",
	"_OBJC_METACLASS_$_MUICategoryMailboxCountHelper", "_OBJC_METACLASS_$_MUICollectionCellView", "_OBJC_METACLASS_$_MUICollectionView",
	"_OBJC_METACLASS_$_MUIContactSuggestion", "_OBJC_METACLASS_$_MUIDocumentSuggestion", "_OBJC_METACLASS_$_MUIFlagIconFactory",
	"_OBJC_METACLASS_$_MUIFramework", "_OBJC_METACLASS_$_MUIGenericSuggestion", "_OBJC_METACLASS_$_MUIHighlightedMessagesController",
	"_OBJC_METACLASS_$_MUIHighlightedMessagesViewControllerFactory", "_OBJC_METACLASS_$_MUILinkSuggestion",
	"_OBJC_METACLASS_$_MUILocalizedAccessibilityStrings", "_OBJC_METACLASS_$_MUILocalizedBlackPearlStrings",
	"_OBJC_METACLASS_$_MUILocalizedBocceBallStrings", "_OBJC_METACLASS_$_MUILocalizedDialogStrings", "_OBJC_METACLASS_$_MUILocalizedMessageListStrings",
	"_OBJC_METACLASS_$_MUILocationSuggestion", "_OBJC_METACLASS_$_MUIMailboxFilter", "_OBJC_METACLASS_$_MUIManagedDeviceRestrictions",
	"_OBJC_METACLASS_$_MUIManualSummaryController", "_OBJC_METACLASS_$_MUIManualSummaryViewManager", "_OBJC_METACLASS_$_MUIManualSummaryViewModel",
	"_OBJC_METACLASS_$_MUIMenuItem", "_OBJC_METACLASS_$_MUIMessageListObjectProxy", "_OBJC_METACLASS_$_MUIMessageListTableCellView",
	"_OBJC_METACLASS_$_MUIOpenWithApplicationHelper", "_OBJC_METACLASS_$_MUIOriginalMessageInfo", "_OBJC_METACLASS_$_MUIRecategorizationMenuController",
	"_OBJC_METACLASS_$_MUIRecategorizationViewModel", "_OBJC_METACLASS_$_MUIRemoteImageCollector", "_OBJC_METACLASS_$_MUIResultSuggestion",
	"_OBJC_METACLASS_$_MUIRichMessageCellBase", "_OBJC_METACLASS_$_MUIRichTableRowView", "_OBJC_METACLASS_$_MUISearchAtomSuggestion",
	"_OBJC_METACLASS_$_MUISearchInAllMailboxesSuggestion", "_OBJC_METACLASS_$_MUISearchInstantAnswersSuggestion",
	"_OBJC_METACLASS_$_MUISearchRankedSuggester", "_OBJC_METACLASS_$_MUISearchRecentSuggester", "_OBJC_METACLASS_$_MUISearchResultsSuggester",
	"_OBJC_METACLASS_$_MUISearchSenderQueryManager", "_OBJC_METACLASS_$_MUISearchSuggestion", "_OBJC_METACLASS_$_MUISearchSuggestionCategory",
	"_OBJC_METACLASS_$_MUISearchSuggestionPhraseManager", "_OBJC_METACLASS_$_MUISearchSuggestionsGenerator", "_OBJC_METACLASS_$_MUISuggestionToken",
	"_OBJC_METACLASS_$_MUITokenAddress", "_OBJC_METACLASS_$_MUIWKWebViewConfigurationManager", "_OBJC_METACLASS_$_MUIWebAttachment",
	"_OBJC_METACLASS_$_MUIWebDocument", "_OBJC_METACLASS_$_MUIWebDocumentView", "_OBJC_METACLASS_$_MUIiCloudMailCleanupService",
	"_OBJC_METACLASS_$_MessageListCellLayoutValuesHelper", "_OBJC_METACLASS_$_RichMessageCellView", "_OBJC_METACLASS_$_RichMessageChildCellView",
	"_OBJC_METACLASS_$_ToCCIndicator", "_sStringKeyAXFlaggedWithName",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"DefaultsKeyViewMessagesWithDarkBackgrounds", "ViewMessagesWithDarkBackgrounds"}, {"MFImageGlyphAccountInfoUnread", "circlebadge.fill"},
	{"MFImageGlyphAccountInfoUnreadHeader", "circlebadge.fill"}, {"MFImageGlyphAddLink", "link.badge.plus"},
	{"MFImageGlyphAddressHistoryPerson", "person.crop.circle"}, {"MFImageGlyphCloseXMark", "xmark"},
	{"MFImageGlyphCommonAlert", "exclamationmark.triangle.fill"}, {"MFImageGlyphCommonAscendingSort", "chevron.up"},
	{"MFImageGlyphCommonBlockedSender", "nosign"}, {"MFImageGlyphCommonDescendingSort", "chevron.down"},
	{"MFImageGlyphCommonOffline", "bolt.horizontal.circle.fill"}, {"MFImageGlyphCommonScrollArrowDown", "arrowtriangle.down.fill"},
	{"MFImageGlyphCommonScrollArrowUp", "arrowtriangle.up.fill"}, {"MFImageGlyphComposeAttachmentsPlaceholder", "arrow.down.circle"},
	{"MFImageGlyphComposeEncryptionOff", "lock.open.fill"}, {"MFImageGlyphComposeEncryptionOn", "lock.fill"},
	{"MFImageGlyphComposeExcludeAttachments", "rectangle.dashed.and.paperclip"}, {"MFImageGlyphComposeIncludeAttachments", "rectangle.and.paperclip"},
	{"MFImageGlyphComposeMailDrop", "icloud.and.arrow.down"}, {"MFImageGlyphComposePlainText", "text.document"},
	{"MFImageGlyphComposeReply", "arrowshape.turn.up.backward"}, {"MFImageGlyphComposeReplyAll", "arrowshape.turn.up.backward.2"},
	{"MFImageGlyphComposeRichText", "richtext.page"}, {"MFImageGlyphComposeSignature", "checkmark.circle.fill"},
	{"MFImageGlyphComposeSignatureOff", "xmark.seal.fill"}, {"MFImageGlyphComposeSignatureOn", "checkmark.seal.fill"},
	{"MFImageGlyphDecreaseQuoteLevel", "decrease.quotelevel"}, {"MFImageGlyphFavoritesDropDown", "chevron.down"},
	{"MFImageGlyphFavoritesToolbarMore", "chevron.forward.2"}, {"MFImageGlyphFilter", "line.3.horizontal.decrease"},
	{"MFImageGlyphFilterFollowUpMailbox", "envelope.open.badge.clock"}, {"MFImageGlyphFilterToggleSystemImage", "line.3.horizontal.decrease.circle"},
	{"MFImageGlyphFilterTouchedByCleanupMailbox", "tray.badge.sparkles"}, {"MFImageGlyphFilteringAttachments", "paperclip"},
	{"MFImageGlyphFilteringDisabled", "line.horizontal.3.decrease.circle"}, {"MFImageGlyphFilteringEnabled", "line.horizontal.3.decrease.circle.fill"},
	{"MFImageGlyphFilteringFlagged", "flag"}, {"MFImageGlyphFilteringMailbox", "tray"}, {"MFImageGlyphFilteringUnread", "envelope.badge"},
	{"MFImageGlyphFilteringVIP", "star"}, {"MFImageGlyphFocusCircle", "moon.circle.fill"}, {"MFImageGlyphHME", "envelope.badge.shield.half.filled"},
	{"MFImageGlyphIncreaseQuoteLevel", "increase.quotelevel"}, {"MFImageGlyphInsertDrawing", "pencil.tip.crop.circle"},
	{"MFImageGlyphInstantAnswersArrowForward", "arrow.forward"}, {"MFImageGlyphInstantAnswersFlightIcon", "airplane.circle.fill"},
	{"MFImageGlyphInstantAnswersHotelIcon", "bed.double.circle.fill"}, {"MFImageGlyphLink", "link"}, {"MFImageGlyphLoadBlockedContent", "link.icloud"},
	{"MFImageGlyphMessageDisplayAttachment", "paperclip"}, {"MFImageGlyphMessageDisplayEncrypted", "lock.fill"},
	{"MFImageGlyphMessageDisplayEncryptionError", "lock.fill"}, {"MFImageGlyphMessageDisplayFlag", "flag.fill"},
	{"MFImageGlyphMessageDisplayFoundInMailbox", "folder.fill"}, {"MFImageGlyphMessageDisplayFoundInSent", "paperplane.fill"},
	{"MFImageGlyphMessageDisplayInfo", "info.circle"}, {"MFImageGlyphMessageDisplayMailboxHeader", "folder"},
	{"MFImageGlyphMessageDisplaySignatureError", "xmark.seal"}, {"MFImageGlyphMessageDisplaySigned", "checkmark.seal.fill"},
	{"MFImageGlyphMessageDisplayUnread", "circlebadge.fill"}, {"MFImageGlyphMessageDisplayVIPFilled", "star.fill"},
	{"MFImageGlyphMessageDisplayVIPOutline", "star"}, {"MFImageGlyphMessageDisplayVerified", "checkmark.circle.fill"},
	{"MFImageGlyphMessageListAttachment", "paperclip"}, {"MFImageGlyphMessageListBlocked", "nosign"}, {"MFImageGlyphMessageListFlag", "flag"},
	{"MFImageGlyphMessageListFlagFilled", "flag.fill"}, {"MFImageGlyphMessageListFollowUp", "envelope.open.badge.clock"},
	{"MFImageGlyphMessageListHideMyEmailWarningSign", "exclamationmark.circle.fill"}, {"MFImageGlyphMessageListHighPriority", "exclamationmark.2"},
	{"MFImageGlyphMessageListMuteFilled", "bell.slash.fill"}, {"MFImageGlyphMessageListMuteOutline", "bell.slash"},
	{"MFImageGlyphMessageListSwipeAddReadLater", "clock.fill"}, {"MFImageGlyphMessageListSwipeArchive", "archivebox.fill"},
	{"MFImageGlyphMessageListSwipeDelete", "trash.fill"}, {"MFImageGlyphMessageListSwipeRead", "envelope.open.fill"},
	{"MFImageGlyphMessageListSwipeRemoveFollowUp", "bell.slash.fill"}, {"MFImageGlyphMessageListSwipeRemoveReadLater", "clock.badge.xmark.fill"},
	{"MFImageGlyphMessageListSwipeUnread", "envelope.badge.fill"}, {"MFImageGlyphMessageListSwipeUpdateReadLater", "clock.badge.checkmark.fill"},
	{"MFImageGlyphMessageListThread", "arrow.up.arrow.down"}, {"MFImageGlyphMessageListUnread", "circlebadge.fill"},
	{"MFImageGlyphMessageListUnreadOutline", "circlebadge"}, {"MFImageGlyphMessageListVIPFilled", "star.fill"},
	{"MFImageGlyphMessageListVIPOutline", "star"}, {"MFImageGlyphMessageViewerJunk", "xmark.bin"}, {"MFImageGlyphMessageViewerMute", "bell.slash"},
	{"MFImageGlyphMessageViewerNotJunk", "arrow.up.bin"}, {"MFImageGlyphMessageViewerUnmute", "bell"},
	{"MFImageGlyphPasteAndMatchStyle", "document.on.clipboard"}, {"MFImageGlyphQuickReplySend", "paperplane"}, {"MFImageGlyphQuoteLevel", "quotelevel"},
	{"MFImageGlyphReadLater", "clock"}, {"MFImageGlyphSearchDefaultLink", "safari"}, {"MFImageGlyphSearchDefaultLocation", "mappin.circle.fill"},
	{"MFImageGlyphSendLater", "arrow.up.circle.badge.clock"}, {"MFImageGlyphShowWritingTools", "apple.writing.tools"},
	{"MFImageGlyphSidebarAddMailbox", "folder.badge.plus"}, {"MFImageGlyphSidebarAllInboxes", "tray.2"}, {"MFImageGlyphSidebarAllMailboxes", "tray.2"},
	{"MFImageGlyphSidebarArchive", "archivebox"}, {"MFImageGlyphSidebarBusinesses", "cart"}, {"MFImageGlyphSidebarDrafts", "doc"},
	{"MFImageGlyphSidebarError", "exclamationmark.triangle"}, {"MFImageGlyphSidebarFlagFilled", "flag.fill"}, {"MFImageGlyphSidebarFlagged", "flag"},
	{"MFImageGlyphSidebarFolder", "folder"}, {"MFImageGlyphSidebarFollowUp", "envelope.open.badge.clock"}, {"MFImageGlyphSidebarInbox", "tray"},
	{"MFImageGlyphSidebarJunk", "xmark.bin"}, {"MFImageGlyphSidebarOutbox", "tray.and.arrow.up"}, {"MFImageGlyphSidebarReadLater", "clock"},
	{"MFImageGlyphSidebarSendLater", "calendar"}, {"MFImageGlyphSidebarSent", "paperplane"}, {"MFImageGlyphSidebarSmartMailbox", "gearshape"},
	{"MFImageGlyphSidebarTrash", "trash"}, {"MFImageGlyphSidebarVIPs", "star"}, {"MFImageGlyphToolbarInsertAttachment", "paperclip"},
	{"MFImageGlyphToolbarInsertOriginalAttachment", "rectangle.and.paperclip"}, {"MFImageGlyphToolbarInsertPhoto", "photo.on.rectangle"},
	{"MFImageGlyphToolbarViewOptions", "ellipsis"}, {"MFImageGlyphToolbarViewOptionsCircle", "ellipsis.circle"},
	{"MFImageGlyphTouchBarArchive", "archivebox"}, {"MFImageGlyphTouchBarCompose", "square.and.pencil"}, {"MFImageGlyphTouchBarDrafts", "doc"},
	{"MFImageGlyphTouchBarFlagClear", "flag.slash.fill"}, {"MFImageGlyphTouchBarForward", "arrowshape.turn.up.forward"},
	{"MFImageGlyphTouchBarGenericMailbox", "folder"}, {"MFImageGlyphTouchBarGoBack", "chevron.backward"}, {"MFImageGlyphTouchBarInbox", "tray"},
	{"MFImageGlyphTouchBarJunk", "xmark.bin"}, {"MFImageGlyphTouchBarMarkAsRead", "envelope.open"}, {"MFImageGlyphTouchBarMarkAsUnread", "envelope.badge"},
	{"MFImageGlyphTouchBarMarkup", "pencil.tip.crop.circle"}, {"MFImageGlyphTouchBarMoveChevron", "chevron.forward"},
	{"MFImageGlyphTouchBarMoveTo", "folder"}, {"MFImageGlyphTouchBarRelatedMessages", "mail.stack"},
	{"MFImageGlyphTouchBarReply", "arrowshape.turn.up.backward"}, {"MFImageGlyphTouchBarReplyAll", "arrowshape.turn.up.backward.2"},
	{"MFImageGlyphTouchBarSend", "paperplane.fill"}, {"MFImageGlyphTouchBarSent", "paperplane"}, {"MFImageGlyphTouchBarSidebar", "sidebar.leading"},
	{"MFImageGlyphTouchBarTrash", "trash"}, {"MUIAddressPasteboardType", "MUIAddressPasteboardType"}, {"MUIComposeGroupIdentifier", "compose"},
	{"MUIContextMenuAbsoluteLinkURLKey", "SelectionContextDictionaryKeyAbsoluteLinkURL"},
	{"MUIContextMenuAttachmentIdentifierKey", "AttachmentIdentifier"}, {"MUIContextMenuSelectedAttachmentIdentifiersKey", "SelectedAttachmentIdentifiers"},
	{"MUIContextMenuSelectionIsRichLinkKey", "SelectionIsRichLink"}, {"MUIContextMenuSelectionIsWebAddressKey", "SelectionIsWebAddress"},
	{"MUICustomImageGlyphNameEditLink", "link.badge.ellipsis"}, {"MUICustomImageGlyphNameRemoveLink", "link.badge.minus"},
	{"MUICustomImageGlyphNameRemoveStyle", "paintbrush.badge.minus"}, {"MUICustomImageGlyphNameUnsubscribe", "envelope.badge.minus"},
	{"MUIKeyPathAddresses", "addresses"}, {"MUIManagedDeviceRestrictionApplicationAccessDomain", "com.apple.applicationaccess"},
	{"MUIMessageListObjectProxyGeneratedNoSenderNotification", "MUIMessageListObjectProxyGeneratedNoSenderNotification"},
	{"MUIMessageListObjectProxyKeyPathAttachmentString", "attachmentsString"}, {"MUIMessageListObjectProxyKeyPathFirstFlagName", "firstFlagName"},
	{"MUIMessageListTableCellViewLayoutString", "Agjy"}, {"MUIRichMessageCellBaseKeyPathDateLabelTextEncapsulation", "dateLabelTextEncapsulation"},
	{"MUIRichMessageCellBaseKeyPathDateTimeString", "dateTimeString"}, {"MUIRichMessageCellBaseKeyPathFirstFlagImage", "firstFlagImage"},
	{"MUIStringKeyOpenMultipleAttachmentTitle", "OpenMultipleAttachmentTitle"}, {"MUIStringKeyOpenOneAttachmentTitle", "OpenOneAttachmentTitle"},
	{"MUIStringKeyQuickLookMultipleAttachmentsTitle", "QuickLookMultipleAttachmentsTitle"},
	{"MUIStringKeyQuickLookOneAttachmentTitle", "QuickLookOneAttachmentTitle"}, {"MUIStringKeySaveButton", "SaveButton"},
	{"MUIStringKeySaveMultipleAttachmentsTitle", "SaveMultipleAttachmentsTitle"}, {"MUIStringKeySaveOneAttachmentTitle", "SaveOneAttachmentTitle"},
	{"MUIStringKeyShare", "ShareMenuItem"}, {"MUIStringKeyViewAttachmentAsIconTitle", "ViewAttachmentAsIconTitle"},
	{"MUIStringKeyViewAttachmentInPlaceTitle", "ViewAttachmentInPlaceTitle"},
	{"MUISuggestionsPasteboardType", "com.apple.mail.mailUI.SuggestionsPasteboardType"},
	{"MUIUserFontChangedNotification", "MUIUserFontChangedNotification"}, {"MUIWebDocumentContextKeyLocalizedStrings", "localizedStrings"},
	{"MUIWebDocumentPasteboardType", "MUIWebDocumentPasteboardType"}, {"MessageViewAppearanceChangedNotification", "MessageViewAppearanceChanged"},
	{"sStringKeyAXFlaggedWithName", "AXFlaggedWithName%1$@"},
};

static const char *const kFunctions[] = {
	"EMCategoryTypeForBucket", "MUIAccessibilityIdentifierForBucket", "MUIBucketAllowsPriorityMessageDisplay", "MUIBucketFromEMCategoryType",
	"MUILocalizedOnboardingStringPrimaryInformation", "MUILocalizedStringFromBucket", "MUIOnboardingTipFromBucket",
	"MUIOnboardingTipKeyForTip", "MUIPlatformTextColorForBucket", "MUISolariumFeatureEnabled", "MUIStringFromBucket",
	"MUITimeSensitiveImageNameForCategoryType",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 63,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int dup2_eintr(int a, int b) { int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc; }
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

/* The Swift names that the Mail app imports; present when the framework is built with Swift. */
static const char *const kSwiftNames[] = {
	"$s10AppIntents0A11IntentErrorV6MailUIE07invalidE15MessageEntityIDACvgZ",
	"$s10AppIntents0A11IntentErrorV6MailUIE14undoSendFailedACvgZ",
	"$s10AppIntents0A11IntentErrorV6MailUIE15noMessagesFoundACvgZ",
	"$s10AppIntents0A11IntentErrorV6MailUIE16noActiveAccountsACvgZ",
	"$s10AppIntents0A11IntentErrorV6MailUIE17cannotUnsubscribeACvgZ",
	"$s10AppIntents0A11IntentErrorV6MailUIE19activeDraftNotFoundACvgZ",
	"$s10AppIntents0A11IntentErrorV6MailUIE21incompleteAttachmentsACvgZ",
	"$s2os6LoggerV6MailUIE12mailUILogger3forACxm_tlFZ",
	"$s6MailUI0A22MessageQueryComparatorO12senderEqualsyACSSSg_SStcACmFWC",
	"$s6MailUI0A22MessageQueryComparatorO15withinDateRangeyAC10Foundation0G0V_AGtcACmFWC",
	"$s6MailUI0A22MessageQueryComparatorO6isReadyACSbcACmFWC",
	"$s6MailUI0A22MessageQueryComparatorO7subjectyACSSSgcACmFWC",
	"$s6MailUI0A22MessageQueryComparatorOMa",
	"$s6MailUI0A22MessageQueryComparatorOMn",
	"$s6MailUI10QuickReplyO24additionalWebViewPadding12CoreGraphics7CGFloatVvgZ",
	"$s6MailUI10SearchItemO10suggestionyA2C7GenericVcACmFWC",
	"$s6MailUI10SearchItemO12allMailboxesyA2C7GenericVcACmFWC",
	"$s6MailUI10SearchItemO24accessibilityDescriptionSSvg",
	"$s6MailUI10SearchItemO4LinkV04richE2IDSSvg",
	"$s6MailUI10SearchItemO4LinkV10suggestionAESgSo17MUILinkSuggestionC_tcfC",
	"$s6MailUI10SearchItemO4LinkV3url10Foundation3URLVvg",
	"$s6MailUI10SearchItemO4LinkV5titleSSvg",
	"$s6MailUI10SearchItemO4LinkV7sendersSaySo14ECEmailAddressCGSgvg",
	"$s6MailUI10SearchItemO4LinkV9messageIDSSvg",
	"$s6MailUI10SearchItemO4LinkVMa",
	"$s6MailUI10SearchItemO4LinkVMn",
	"$s6MailUI10SearchItemO4linkyA2C4LinkVcACmFWC",
	"$s6MailUI10SearchItemO6recentyA2C7GenericVcACmFWC",
	"$s6MailUI10SearchItemO7ContactV10suggestionAESgSo20MUIContactSuggestionC_tcfC",
	"$s6MailUI10SearchItemO7ContactV14emailAddressesSaySSGvg",
	"$s6MailUI10SearchItemO7ContactV4nameSSvg",
	"$s6MailUI10SearchItemO7ContactVMa",
	"$s6MailUI10SearchItemO7ContactVMn",
	"$s6MailUI10SearchItemO7GenericV10suggestionAESgSo20MUIGenericSuggestionC_tcfC",
	"$s6MailUI10SearchItemO7GenericV14imageTintColorSo7NSColorCSgvg",
	"$s6MailUI10SearchItemO7GenericV15attributedTitleSo18NSAttributedStringCvg",
	"$s6MailUI10SearchItemO7GenericV5countSivg",
	"$s6MailUI10SearchItemO7GenericV5imageSo7NSImageCvg",
	"$s6MailUI10SearchItemO7GenericV5titleSSvg",
	"$s6MailUI10SearchItemO7GenericV8isRecentSbvg",
	"$s6MailUI10SearchItemO7GenericVMa",
	"$s6MailUI10SearchItemO7GenericVMn",
	"$s6MailUI10SearchItemO7contactyA2C7ContactVcACmFWC",
	"$s6MailUI10SearchItemO8DocumentV10suggestionAESgSo21MUIDocumentSuggestionC_tcfC",
	"$s6MailUI10SearchItemO8DocumentV4dateSSSgvg",
	"$s6MailUI10SearchItemO8DocumentV4nameSSSgvg",
	"$s6MailUI10SearchItemO8DocumentV7fileURL10Foundation0G0Vvg",
	"$s6MailUI10SearchItemO8DocumentV7sendersSaySo14ECEmailAddressCGSgvg",
	"$s6MailUI10SearchItemO8DocumentVMa",
	"$s6MailUI10SearchItemO8DocumentVMn",
	"$s6MailUI10SearchItemO8LocationV10suggestionAESgSo21MUILocationSuggestionC_tcfC",
	"$s6MailUI10SearchItemO8LocationV7addressSSSgvg",
	"$s6MailUI10SearchItemO8LocationV7sendersSaySo14ECEmailAddressCGSgvg",
	"$s6MailUI10SearchItemO8LocationVMa",
	"$s6MailUI10SearchItemO8LocationVMn",
	"$s6MailUI10SearchItemO8documentyA2C8DocumentVcACmFWC",
	"$s6MailUI10SearchItemO8locationyA2C8LocationVcACmFWC",
	"$s6MailUI10SearchItemOMa",
	"$s6MailUI10SearchItemOMn",
	"$s6MailUI10SearchItemOSHAAMc",
	"$s6MailUI14CSQueryBuilderC12queryContextSo011CSUserQueryF0CvgZ",
	"$s6MailUI14CSQueryBuilderC14addIDPredicateyACXDSSFTj",
	"$s6MailUI14CSQueryBuilderC17addEmailPredicateACXDyFTj",
	"$s6MailUI14CSQueryBuilderC17addInboxPredicateACXDyFTj",
	"$s6MailUI14CSQueryBuilderC18addAuthorPredicateyACXDSSFTj",
	"$s6MailUI14CSQueryBuilderC23addAppEntityIDPredicateyACXDSSFTj",
	"$s6MailUI14CSQueryBuilderC25searchIndexerQueryContextSo06CSUsergH0CvgZ",
	"$s6MailUI14CSQueryBuilderC26addConversationIDPredicateyACXDSSFTj",
	"$s6MailUI14CSQueryBuilderC5buildSSyFTj",
	"$s6MailUI14CSQueryBuilderC7buildOrSSyFTj",
	"$s6MailUI14CSQueryBuilderCACycfc",
	"$s6MailUI14CSQueryBuilderCMa",
	"$s6MailUI18GroupedSearchItemsV11beginUpdateyyF",
	"$s6MailUI18GroupedSearchItemsV11suggestions2inSaySo19MUISearchSuggestionCGSo0hI8CategoryC_tF",
	"$s6MailUI18GroupedSearchItemsV12SectionCacheV06sortedF5Kinds8makeItemAESayAC0F0V4KindO_So27MUISearchSuggestionCategoryCtG_AA0dK0OSgSo0mN0CctcfC",
	"$s6MailUI18GroupedSearchItemsV12SectionCacheV14cachedSectionsSayAC0F0VGyF",
	"$s6MailUI18GroupedSearchItemsV12SectionCacheV5itemsACvM",
	"$s6MailUI18GroupedSearchItemsV12SectionCacheV5itemsACvg",
	"$s6MailUI18GroupedSearchItemsV12SectionCacheVMa",
	"$s6MailUI18GroupedSearchItemsV12SectionCacheVMn",
	"$s6MailUI18GroupedSearchItemsV15replaceSections4withySaySo19MUISearchSuggestionCG_tF",
	"$s6MailUI18GroupedSearchItemsV29endUpdateAndRemoveOldSectionsyyF",
	"$s6MailUI18GroupedSearchItemsV30containsAllMailboxesSuggestionSbyF",
	"$s6MailUI18GroupedSearchItemsV30removeShowAllMailboxesSectionsyyF",
	"$s6MailUI18GroupedSearchItemsV6logger2os6LoggerVvgZ",
	"$s6MailUI18GroupedSearchItemsV6removeyySo19MUISearchSuggestionCF",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindO11suggestionsyA2GmFWC",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindO12allMailboxesyA2GmFWC",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindO14recentSearchesyA2GmFWC",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindO5linksyA2GmFWC",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindO5titleSSSgvg",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindO7topHitsyA2GmFWC",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindO8contactsyA2GmFWC",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindO9documentsyA2GmFWC",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindO9locationsyA2GmFWC",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindOMa",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindOMn",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindOSHAAMc",
	"$s6MailUI18GroupedSearchItemsV7SectionV4KindOSQAAMc",
	"$s6MailUI18GroupedSearchItemsV7SectionV4kindAE4KindOvg",
	"$s6MailUI18GroupedSearchItemsV7SectionV5itemsSayAA0D4ItemOGvg",
	"$s6MailUI18GroupedSearchItemsV7SectionVMa",
	"$s6MailUI18GroupedSearchItemsV9removeAllyyF",
	"$s6MailUI18GroupedSearchItemsVMa",
	"$s6MailUI18GroupedSearchItemsVyAA0D4ItemOSgSo19MUISearchSuggestionCcig",
	"$s6MailUI18GroupedSearchItemsVySo19MUISearchSuggestionCSgAA0D4ItemOcig",
	"$s6MailUI23MUILastSeenBucketHelperC010updateLastD5Dates_12forMailboxes6bucketySo6EFPairCySo6NSDateCAJG_SaySo9EMMailboxCGSo9MUIBucketVtF",
	"$s6MailUI23MUILastSeenBucketHelperC04lastD5Dates3forSo6EFPairCySo6NSDateCAIGSo9MUIBucketV_tF",
	"$s6MailUI23MUILastSeenBucketHelperC07setlastD5Dates_3forySo6EFPairCySo6NSDateCAIGSg_So9MUIBucketVtF",
	"$s6MailUI23MUILastSeenBucketHelperC10clearStateyyF",
	"$s6MailUI23MUILastSeenBucketHelperC13ConfigurationV17messageRepository07mailboxI00J15CategoryStorage16predicateUpdater011unseenCountN0AESo09EMMessageI0C_So09EMMailboxI0CSo0rk5CloudL0CSo11NSPredicateCSgARcySi_So9MUIBucketVtctcfC",
	"$s6MailUI23MUILastSeenBucketHelperC13ConfigurationVMa",
	"$s6MailUI23MUILastSeenBucketHelperC6update9mailboxesySaySo9EMMailboxCG_tF",
	"$s6MailUI23MUILastSeenBucketHelperC9mailboxes13configurationACSaySo9EMMailboxCG_AC13ConfigurationVtcfc",
	"$s6MailUI23MUILastSeenBucketHelperCMa",
	"$s6MailUI23MUILastSeenBucketHelperCMn",
	"$s6MailUI25CatchUpFeedbackControllerC023provideAutomaticSummaryE04type7message010sourceViewF0ySo08MUICatchdE4TypeV_So16MFLibraryMessageCSo06NSViewF0CtYaFZTjTu",
	"$s6MailUI25CatchUpFeedbackControllerCMa",
	"$s6MailUI25LocationSnapshotGeneratorO03getC11FromAddress7addressSo11CLPlacemarkCSgSS_tYaFZ",
	"$s6MailUI25LocationSnapshotGeneratorO03getC11FromAddress7addressSo11CLPlacemarkCSgSS_tYaFZTu",
	"$s6MailUI25LocationSnapshotGeneratorO17generateThumbnail9placemark7addressSo7NSImageCSgSo11CLPlacemarkC_SStYaFZ",
	"$s6MailUI25LocationSnapshotGeneratorO17generateThumbnail9placemark7addressSo7NSImageCSgSo11CLPlacemarkC_SStYaFZTu",
	"$s6MailUI25MUIOpenMailboxQuicklyItemMp",
	"$s6MailUI25MUIOpenMailboxQuicklyItemP4icon05SwiftB05ImageVvgTq",
	"$s6MailUI25MUIOpenMailboxQuicklyItemP9tintColor05SwiftB00H0VvgTq",
	"$s6MailUI25MUIOpenMailboxQuicklyItemPSQTb",
	"$s6MailUI25MUIOpenMailboxQuicklyItemPs12IdentifiableTb",
	"$s6MailUI25MUIOpenMailboxQuicklyViewV8delegateACyxGSo0cdE8Delegate_p_tcfC",
	"$s6MailUI25MUIOpenMailboxQuicklyViewVMn",
	"$s6MailUI25RichLinkMetadataGeneratorC08retreiveE03for9messageID7handlerySS_SSySo06LPLinkE0CSgctF",
	"$s6MailUI25RichLinkMetadataGeneratorC17messageRepositoryACSo09EMMessageH0CSg_tcfc",
	"$s6MailUI25RichLinkMetadataGeneratorCMa",
	"$s6MailUI25RichLinkMetadataGeneratorCMn",
	"$s6MailUI26DocumentThumbnailGeneratorC08generateD03url5scaleSo7NSImageCSg10Foundation3URLV_12CoreGraphics7CGFloatVtYaFZ",
	"$s6MailUI26DocumentThumbnailGeneratorC08generateD03url5scaleSo7NSImageCSg10Foundation3URLV_12CoreGraphics7CGFloatVtYaFZTu",
	"$s6MailUI26DocumentThumbnailGeneratorCMa",
	"$s6MailUI29BucketsViewControllerDelegateMp",
	"$s6MailUI29BucketsViewControllerDelegateP07bucketsdE0_15didSelectBucket15unseenPredicateyAA0cdE8Protocol_p_So9MUIBucketVSo11NSPredicateCSgtFTj",
	"$s6MailUI29BucketsViewControllerDelegateP07bucketsdE0_15didSelectBucket15unseenPredicateyAA0cdE8Protocol_p_So9MUIBucketVSo11NSPredicateCSgtFTq",
	"$s6MailUI29BucketsViewControllerDelegateP07bucketsdE0_17didDeselectBucketyAA0cdE8Protocol_p_So9MUIBucketVtFTj",
	"$s6MailUI29BucketsViewControllerDelegateP07bucketsdE0_17didDeselectBucketyAA0cdE8Protocol_p_So9MUIBucketVtFTq",
	"$s6MailUI29BucketsViewControllerDelegateP07bucketsdE0_27performCategoryChangeActionyAA0cdE8Protocol_p_So09EMMessageijK0CtFTj",
	"$s6MailUI29BucketsViewControllerDelegateP07bucketsdE0_27performCategoryChangeActionyAA0cdE8Protocol_p_So09EMMessageijK0CtFTq",
	"$s6MailUI29BucketsViewControllerDelegateP07bucketsdE0_34updatedPredicateForFocusedAccountsSo11NSPredicateCAA0cdE8Protocol_p_AGtFTj",
	"$s6MailUI29BucketsViewControllerDelegateP07bucketsdE0_34updatedPredicateForFocusedAccountsSo11NSPredicateCAA0cdE8Protocol_p_AGtFTq",
	"$s6MailUI29BucketsViewControllerProtocolMp",
	"$s6MailUI35SectionTitleSupplementaryView_macOSC010updateWithD05titleySS_tF",
	"$s6MailUI35SectionTitleSupplementaryView_macOSC15reuseIdentifierSo019NSUserInterfaceItemJ0avgZ",
	"$s6MailUI35SectionTitleSupplementaryView_macOSC21reuseIdentifierStringSSvgZ",
	"$s6MailUI35SectionTitleSupplementaryView_macOSCMa",
	"$s6MailUI39SearchCollectionViewLayoutFactory_macOSO6layout10forSection0J11EnvironmentSo012NSCollectionfL0CSgAA07GroupedC5ItemsV0L0V4KindO_So0nfM0_ptFZ",
	"$sSS6MailUIE19redactedQueryStringSSvg",
	"$sSS6MailUIE23partiallyRedactedStringSSvg",
	"$sSS6MailUIE24partiallyRedactedAddressSSSgvg",
	"$sSS6MailUIE6height5width4font12CoreGraphics7CGFloatVAG_So6NSFontCtF",
	"$sSa6MailUIAA0A22MessageQueryComparatorORszlE04mailcD0SSvg",
	"$sSa6MailUISSRszlE13asIntentFilesSay10AppIntents0D4FileVGvg",
	"$sSo16MUIOnboardingTipV6MailUIE10titleColorSo7NSColorCSgvg",
	"$sSo16MUIOnboardingTipV6MailUIE13subtitleColorSo7NSColorCSgvg",
	"$sSo16MUIOnboardingTipV6MailUIE15backgroundColorSo7NSColorCSgvg",
	"$sSo16MUIOnboardingTipV6MailUIE17showActionButtonsSbvg",
	"$sSo16MUIOnboardingTipV6MailUIE18primaryActionTitleSSSgvg",
	"$sSo16MUIOnboardingTipV6MailUIE20secondaryActionTitleSSSgvg",
	"$sSo16MUIOnboardingTipV6MailUIE23accessibilityIdentifierSSvg",
	"$sSo16MUIOnboardingTipV6MailUIE26badgeCountInformationLabel017withPrimaryUnreadF005otherkF0SSSi_SitF",
	"$sSo16MUIOnboardingTipV6MailUIE5titleSSSgvg",
	"$sSo16MUIOnboardingTipV6MailUIE7messageSSSgvg",
	"$sSo22MUICatchUpFeedbackTypeV6MailUIE5imageSo7NSImageCSgvg",
	"$sSo22MUICatchUpFeedbackTypeV6MailUIE5titleSSvg",
	"$sSo9MUIBucketV6MailUIE11unseenImageSo7NSImageCSgvg",
	"$sSo9MUIBucketV6MailUIE13selectedImageSo7NSImageCSgvg",
	"$sSo9MUIBucketV6MailUIE14localizedTitleSSvg",
	"$sSo9MUIBucketV6MailUIE15backgroundColorSo7NSColorCSgvg",
	"$sSo9MUIBucketV6MailUIE15foregroundColorSo7NSColorCSgvg",
	"$sSq6MailUI10Foundation16AttributedStringVRszlE02toE0SSSgvg",
	"$sSq6MailUI10Foundation16AttributedStringVRszlE04htmlE0SSSgvg",
	"$sSq6MailUISSRszlE12isNilOrEmptySbvg",
	"$sSq6MailUISSRszlE22capitalizedIfDesirable6localeSSSg10Foundation6LocaleV_tF",
};
enum { kSwiftCount = (int)(sizeof(kSwiftNames) / sizeof(kSwiftNames[0])) };
static uint32_t swift_n; // Swift libraries that the framework links

static int is_swift_dep(const char *nm)
{
	static const char *const tails[] = {"/AppIntents", "/CoreFoundation", "/CoreGraphics", "/CoreLocation", "/CoreSpotlight", "/EmailCore", "/EmailDaemon", "/EmailFoundation", "/SwiftUI"};
	static const char *const overlays[] = {"Core", "_Concurrency", "Foundation", "ObjectiveC", "UniformTypeIdentifiers", "os", "CoreLocation", "AppKit"};
	for (size_t i = 0; i < sizeof(overlays) / sizeof(overlays[0]); ++i) {
		char path[64];
		snprintf(path, sizeof(path), "/usr/lib/swift/libswift%s.dylib", overlays[i]);
		if (strcmp(nm, path) == 0) { ++swift_n; return 1; }
	}
	for (size_t i = 0; i < sizeof(tails) / sizeof(tails[0]); ++i)
		if (strstr(nm, ".framework/") && ends_with(nm, tails[i])) return 1;
	return 0;
}

static int is_swift_name(const char *nm)
{
	return (strncmp(nm, "_$s", 3) == 0 && strstr(nm, "6MailUI")) || strncmp(nm, "_OBJC_CLASS_$__TtC6MailUI", 25) == 0 ||
	       strncmp(nm, "_OBJC_METACLASS_$__TtC6MailUI", 29) == 0;
}

// 1 when the image is a colored (not template) image whose most opaque pixel, drawn at the scale, has the color.
static int is_flag_in_color(NSImage *image, NSColor *color, CGFloat scale)
{
	if (![image isKindOfClass:[NSImage class]] || [image isTemplate]) return 0;
	NSSize size = NSMakeSize([image size].width * scale, [image size].height * scale);
	NSBitmapImageRep *rep = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:size.width
		pixelsHigh:size.height bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
		colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:32] autorelease];
	[NSGraphicsContext saveGraphicsState];
	[NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:rep]];
	[image drawInRect:NSMakeRect(0, 0, size.width, size.height)];
	[NSGraphicsContext restoreGraphicsState];
	NSUInteger best[4] = {0, 0, 0, 0};
	for (NSInteger y = 0; y < [rep pixelsHigh]; y++)
		for (NSInteger x = 0; x < [rep pixelsWide]; x++) {
			NSUInteger pixel[4] = {0, 0, 0, 0};
			[rep getPixel:pixel atX:x y:y];
			if (pixel[3] > best[3]) memcpy(best, pixel, sizeof(best));
		}
	NSColor *rgb = [color colorUsingColorSpaceName:NSDeviceRGBColorSpace];
	CGFloat wanted[3] = {[rgb redComponent], [rgb greenComponent], [rgb blueComponent]};
	if (best[3] < 128) return 0;
	for (int i = 0; i < 3; i++)
		if (fabs(best[i] / (double)best[3] - wanted[i]) > 0.1) return 0;
	return 1;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ext = 0, nextdef = 0, swift_dep = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else if (is_swift_dep(nm)) ++swift_dep;
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else if (strstr(nm, "/AppKit.framework/") && ends_with(nm, "/AppKit")) has_ext |= 1u << 0;
				else if (strstr(nm, "/MailSupport.framework/") && ends_with(nm, "/MailSupport")) has_ext |= 1u << 1;
				else if (strstr(nm, "/OnBoardingKit.framework/") && ends_with(nm, "/OnBoardingKit")) has_ext |= 1u << 2;
				else if (strstr(nm, "/WebKit.framework/") && ends_with(nm, "/WebKit")) has_ext |= 1u << 3;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 7 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 0xFu || sym_n != 1 || dysym_n != 1 || (swift_dep && !swift_n) || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ext, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0; uint32_t swiftCount = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (swift_n && is_swift_name(nm)) { ++swiftCount; continue; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount || nextdef != (uint32_t)count + swiftCount) { fprintf(stderr, "FAIL export count=%d+%u of %u\n", count, swiftCount, nextdef); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

static int check_nsstring(void *h, const void *fbase, const char *sym, const char *expected_utf8)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	NSString *val = *(NSString * const *)p, *exp = [NSString stringWithUTF8String:expected_utf8];
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!val || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:exp] ||
	    dladdr((const void *)val, &di) == 0 || di.dli_fbase != fbase) { fprintf(stderr, "FAIL nsstring %s\n", sym); return 1; }
	return 0;
}

static int count_substr(const char *hay, const char *needle) {
	int n = 0; size_t nl = strlen(needle);
	for (const char *p = hay; nl > 0 && (p = strstr(p, needle)) != NULL; p += nl) ++n;
	return n;
}

static int check_fwd_pipe(id target, SEL sel, int is_direct, const char *cname)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0, after1 = 0, after2 = 0, rfail = 0;
	void *ret1 = (void *)(uintptr_t)0x1, *ret2 = (void *)(uintptr_t)0x1;
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { fprintf(stderr, "FAIL sig %s\n", cname); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { fprintf(stderr, "FAIL inv %s\n", cname); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd); if (pfd[0] >= 0) close(pfd[0]); if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", cname); return 1;
	}
	close(pfd[1]);
	@try {
		[inv setReturnValue:&ret1]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after1 = errno; [inv getReturnValue:&ret1]; }
		else { ret1 = (void *)[target performSelector:sel]; after1 = errno; }
		[inv setReturnValue:&ret2]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after2 = errno; [inv getReturnValue:&ret2]; }
		else { ret2 = (void *)[target performSelector:sel]; after2 = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr); clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char cap[4096] = {0}, chunk[4096]; size_t total = 0;
	if (rrc >= 0) {
		for (;;) {
			ssize_t n = read(pfd[0], chunk, sizeof(chunk));
			if (n < 0) { if (errno == EINTR) continue; rfail = 1; break; }
			if (n == 0) break;
			if (total < sizeof(cap) - 1) {
				size_t take = (size_t)n < (sizeof(cap) - 1) - total ? (size_t)n : (sizeof(cap) - 1) - total;
				memcpy(cap + total, chunk, take); total += take; cap[total] = '\0';
			}
		}
	}
	close(pfd[0]);
	char tag[256]; snprintf(tag, sizeof(tag), "Stub called: %s in %s\n", sel_getName(sel), cname);
	int hits = count_substr(cap, tag);
	if (rrc < 0 || rfail || threw || ret1 != NULL || ret2 != NULL ||
	    (is_direct && (after1 != EACCES || after2 != EACCES)) || hits != 2) {
		fprintf(stderr, "FAIL pipe %s dir=%d hits=%d threw=%d ret=%p/%p errno=%d/%d\n", tag, is_direct, hits, threw, ret1, ret2, after1, after2);
		return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int sfd = -1, threw = 0, after = 0;
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { close(sfd); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { close(sfd); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1; [inv setReturnValue:&ret];
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO), rerr = errno;
	close(sfd);
	if (rrc < 0) { printf("FAIL closed %s restore errno=%d\n", label, rerr); fflush(stdout); return 1; }
	if (threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL closed %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"MUIAboutCategoriesViewController", "NSViewController"},
	{"MUIAddressField", "NSControl"},
	{"MUIAddressTokenAttachmentCell", "NSTokenAttachmentCell"},
	{"MUIAppleIntelligenceOnboardingViewController", "OBTemplateContainerViewController"},
	{"MUIAppleIntelligenceOnboardingWindowController", "NSWindowController"},
	{"MUIAttachmentInfo", "MSAttachmentInfo"},
	{"MUICollectionCellView", "NSView"},
	{"MUICollectionView", "NSView"},
	{"MUIContactSuggestion", "MUISearchAtomSuggestion"},
	{"MUIDocumentSuggestion", "MUIResultSuggestion"},
	{"MUIGenericSuggestion", "MUISearchAtomSuggestion"},
	{"MUILinkSuggestion", "MUIResultSuggestion"},
	{"MUILocationSuggestion", "MUIResultSuggestion"},
	{"MUIMenuItem", "NSMenuItem"},
	{"MUIMessageListTableCellView", "NSTableCellView"},
	{"MUIResultSuggestion", "MUISearchSuggestion"},
	{"MUIRichMessageCellBase", "MUIMessageListTableCellView"},
	{"MUIRichTableRowView", "NSTableRowView"},
	{"MUISearchAtomSuggestion", "MUISearchSuggestion"},
	{"MUISearchInstantAnswersSuggestion", "MUISearchSuggestion"},
	{"MUIWebDocumentView", "NSView"},
	{"RichMessageCellView", "MUIRichMessageCellBase"},
	{"RichMessageChildCellView", "MUIRichMessageCellBase"},
	{"ToCCIndicator", "NSTextField"},
};

static int skipped; // classes without an instance
static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"muiPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"muiPipeClsIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"muiClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"muiClosedClsIndSel"), 0, name);
	id inst = nil;
	@try { inst = [[cls alloc] init]; } @catch (NSException *e) {
		if ([[e name] isEqual:@"NSWindowServerCommunicationException"]) { printf("SKIP instance of %s: no window server\n", name); ++skipped; return f; }
		fprintf(stderr, "%s init: %s\n", name, [[e name] UTF8String]);
	}
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe(inst, NSSelectorFromString(@"muiPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"muiPipeInstIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"muiClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"muiClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

static int check_mail_start(void)
{
	int f = 0;
	Class results = NSClassFromString(@"MUISearchResultsSuggester"), recent = NSClassFromString(@"MUISearchRecentSuggester");
	Class ranked = NSClassFromString(@"MUISearchRankedSuggester"), cell = NSClassFromString(@"RichMessageChildCellView");
	if (![results respondsToSelector:@selector(linksSuggesterWithBundleID:messageRepository:senderQueryManager:)] ||
	    ![results respondsToSelector:@selector(documentsSuggesterWithBundleID:messageRepository:senderQueryManager:)] ||
	    ![recent respondsToSelector:@selector(suggesterWithPersistentDirectory:)] ||
	    ![ranked respondsToSelector:@selector(suggesterWithBundleID:)] ||
	    ![cell respondsToSelector:@selector(_calculateRowHeightUsingTextField:)] ||
	    ![NSColor instancesRespondToSelector:@selector(cssColorStringForAppearance:)]) {
		fprintf(stderr, "FAIL no start methods\n"); return 1;
	}
	if (![[results linksSuggesterWithBundleID:@"b" messageRepository:nil senderQueryManager:nil] isKindOfClass:results] ||
	    ![[results documentsSuggesterWithBundleID:@"b" messageRepository:nil senderQueryManager:nil] isKindOfClass:results] ||
	    ![[recent suggesterWithPersistentDirectory:nil] isKindOfClass:recent] ||
	    ![[ranked suggesterWithBundleID:@"b"] isKindOfClass:ranked] || [cell _calculateRowHeightUsingTextField:nil] != 0 ||
	    !([cell _calculateRowHeightUsingTextField:[NSTextField labelWithString:@"Row"]] > 0)) {
		fprintf(stderr, "FAIL suggesters\n"); ++f;
	}
	NSColor *color = [NSColor colorWithName:@"darlingTestColor" dynamicProvider:^NSColor *(NSAppearance *appearance) {
		BOOL dark = [[appearance name] isEqualToString:NSAppearanceNameDarkAqua];
		return [NSColor colorWithSRGBRed:dark ? 1 : 0 green:0 blue:0 alpha:1];
	}];
	if (![[color cssColorStringForAppearance:[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua]] isEqual:@"rgb(255, 0, 0)"] ||
	    ![[color cssColorStringForAppearance:[NSAppearance appearanceNamed:NSAppearanceNameAqua]] isEqual:@"rgb(0, 0, 0)"]) {
		fprintf(stderr, "FAIL cssColorStringForAppearance:\n"); ++f;
	}
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; swift_n && i < kSwiftCount; ++i) { // without the name: empty property descriptors share an address
			Dl_info di; const void *p = dlsym(h, kSwiftNames[i]);
			if (!p || dladdr(p, &di) == 0 || di.dli_fbase != hdr) { fprintf(stderr, "FAIL owner %s\n", kSwiftNames[i]); ++f; }
		}
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		CGRect (*rect)(NSDictionary *) = (CGRect (*)(NSDictionary *))dlsym(h, "MUICGRectFromNSDictionary");
		if (!rect || !CGRectEqualToRect(rect(nil), CGRectZero)) { fprintf(stderr, "FAIL rectangle\n"); ++f; }
		NSCell *cell = [[NSClassFromString(@"MUIAddressTokenAttachmentCell") alloc] init];
		if ([[cell methodSignatureForSelector:@selector(cellSize)] methodReturnLength] != sizeof(NSSize)) { fprintf(stderr, "FAIL inherited signature\n"); ++f; }
		[cell release];
		NSView *list = [[NSClassFromString(@"MUICollectionView") alloc] initWithFrame:NSZeroRect];
		if (![(id)list _tryToEncapsulateSubtreeLayout]) { fprintf(stderr, "FAIL layout of MUICollectionView\n"); ++f; }
		[list release];
		NSImage *flag = [NSClassFromString(@"MUIFlagIconFactory") iconForFlag:1];
		if (![flag isKindOfClass:[NSImage class]] || ![flag isTemplate]) { fprintf(stderr, "FAIL icon of a flag\n"); ++f; }
		id icons = [[[NSClassFromString(@"MUIFlagIconFactory") alloc] init] autorelease];
		NSArray *keys = [NSArray arrayWithObjects:@"gray", @"purple", @"blue", @"green", @"yellow", @"orange", @"red", nil];
		NSArray *colors = [NSArray arrayWithObjects:[NSColor systemGrayColor], [NSColor systemPurpleColor],
			[NSColor systemBlueColor], [NSColor systemGreenColor], [NSColor systemYellowColor],
			[NSColor systemOrangeColor], [NSColor systemRedColor], nil];
		for (NSUInteger i = 0; i < [keys count]; i++) {
			@try {
				NSImage *icon = [icons valueForKey:[keys objectAtIndex:i]];
				if (!is_flag_in_color(icon, [colors objectAtIndex:i], 1) || !is_flag_in_color(icon, [colors objectAtIndex:i], 2)
						|| icon != [icons valueForKey:[keys objectAtIndex:i]]) {
					fprintf(stderr, "FAIL flag icon %s\n", [[keys objectAtIndex:i] UTF8String]); ++f;
				}
			} @catch (NSException *exception) {
				fprintf(stderr, "FAIL flag icon %s raised\n", [[keys objectAtIndex:i] UTF8String]); ++f;
			}
		}
		// MailUI loads WebKit, so MailSupport finds the class of the web view configuration here.
		Class factory = NSClassFromString(@"MSWebKitWebViewConfigurationFactory"), poolClass = NSClassFromString(@"WKProcessPool");
		id first = [factory performSelector:NSSelectorFromString(@"commonWebViewConfiguration")];
		id second = [factory performSelector:NSSelectorFromString(@"commonWebViewConfiguration")];
		if (![first isKindOfClass:NSClassFromString(@"WKWebViewConfiguration")] || !second || first == second) { fprintf(stderr, "FAIL web view configuration\n"); ++f; }
		id pool = [poolClass performSelector:NSSelectorFromString(@"mui_processPool")];
		if (![pool isKindOfClass:poolClass] || pool != [poolClass performSelector:NSSelectorFromString(@"mui_processPool")]) { fprintf(stderr, "FAIL process pool\n"); ++f; }
		id prefix = [poolClass performSelector:NSSelectorFromString(@"mui_remoteContentProxySchemePrefix")];
		if (![prefix isKindOfClass:[NSString class]] || [prefix length] == 0) { fprintf(stderr, "FAIL scheme prefix\n"); ++f; }
		MUIWKWebViewConfigurationManager *cfg1 = nil, *cfg2 = nil;
		@autoreleasepool {
			cfg1 = [MUIWKWebViewConfigurationManager sharedInstance];
			cfg2 = [MUIWKWebViewConfigurationManager sharedInstance];
		}
		if (![MUIWKWebViewConfigurationManager respondsToSelector:@selector(sharedInstance)] ||
		    ![MUIWKWebViewConfigurationManager respondsToSelector:@selector(appendCommonStyles:)] ||
		    !cfg1 || cfg1 != cfg2 || ![cfg1 isKindOfClass:[MUIWKWebViewConfigurationManager class]]) {
			fprintf(stderr, "FAIL MUIWKWebViewConfigurationManager\n"); ++f;
		}
		[MUIWKWebViewConfigurationManager appendCommonStyles:nil];
		[MUIWKWebViewConfigurationManager appendCommonStyles:[NSMutableString string]];
		if (![MUIiCloudMailCleanupService respondsToSelector:@selector(isFeatureAvailable)] ||
		    [MUIiCloudMailCleanupService isFeatureAvailable]) {
			fprintf(stderr, "FAIL MUIiCloudMailCleanupService isFeatureAvailable\n"); ++f;
		}
		if (![[MUIRichTableRowView reusableIdentifier] isEqualToString:@"MUIRichTableRowView"] ||
		    ![[RichMessageCellView reusableIdentifier] isEqualToString:@"RichMessageCellView"] ||
		    ![[RichMessageChildCellView reusableIdentifier] isEqualToString:@"RichMessageChildCellView"]) {
			fprintf(stderr, "FAIL reusableIdentifier\n"); ++f;
		}
		NSArray<NSColor *> *quotes = [NSColor quotingColorList];
		if (![quotes isKindOfClass:[NSArray class]] || [quotes isKindOfClass:[NSMutableArray class]] || [quotes count] != 3) {
			fprintf(stderr, "FAIL quotingColorList count/immutability\n"); ++f;
		} else {
			for (id qc in quotes) {
				if (![qc isKindOfClass:[NSColor class]]) {
					fprintf(stderr, "FAIL quotingColorList element class\n"); ++f; continue;
				}
				NSString *css = [(NSColor *)qc cssColorString];
				if (![css isKindOfClass:[NSString class]] || ![css hasPrefix:@"rgb("] || ![css hasSuffix:@")"]) {
					fprintf(stderr, "FAIL quotingColorList cssColorString: %s\n", [css UTF8String]); ++f;
				}
			}
		}
		NSString *opaqueCss = [[NSColor colorWithSRGBRed:1.0 green:0.0 blue:0.5 alpha:1.0] cssColorString];
		NSString *alphaCss = [[NSColor colorWithSRGBRed:0.0 green:1.0 blue:0.0 alpha:0.5] cssColorString];
		NSString *whiteCss = [[NSColor colorWithCalibratedWhite:1.0 alpha:1.0] cssColorString];
		NSString *negZeroCss = [[NSColor colorWithSRGBRed:-0.5 green:1.5 blue:NAN alpha:-0.0] cssColorString];
		NSString *tinyAlphaCss = [[NSColor colorWithSRGBRed:0.0 green:0.0 blue:0.0 alpha:1e-5] cssColorString];
		NSString *milliAlphaCss = [[NSColor colorWithSRGBRed:0.0 green:0.0 blue:0.0 alpha:0.001] cssColorString];
		NSString *nearOneCss = [[NSColor colorWithSRGBRed:0.0 green:0.0 blue:0.0 alpha:0.9999] cssColorString];
		NSImage *patImg = [[[NSImage alloc] initWithSize:NSMakeSize(2, 2)] autorelease];
		NSString *patCss = [[NSColor colorWithPatternImage:patImg] cssColorString];
		if (![opaqueCss isEqualToString:@"rgb(255, 0, 128)"] ||
		    ![alphaCss isEqualToString:@"rgba(0, 255, 0, 0.5)"] ||
		    ![whiteCss isEqualToString:@"rgb(255, 255, 255)"] ||
		    ![negZeroCss isEqualToString:@"rgba(0, 255, 0, 0)"] ||
		    ![tinyAlphaCss isEqualToString:@"rgba(0, 0, 0, 0)"] ||
		    ![milliAlphaCss isEqualToString:@"rgba(0, 0, 0, 0.001)"] ||
		    ![nearOneCss isEqualToString:@"rgb(0, 0, 0)"] ||
		    ![patCss isEqualToString:@"rgb(0, 0, 0)"]) {
			fprintf(stderr, "FAIL cssColorString values: %s | %s | %s | %s | %s | %s | %s | %s\n",
			        [opaqueCss UTF8String], [alphaCss UTF8String], [whiteCss UTF8String],
			        [negZeroCss UTF8String], [tinyAlphaCss UTF8String], [milliAlphaCss UTF8String],
			        [nearOneCss UTF8String], [patCss UTF8String]); ++f;
		}
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		f += check_mail_start();
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL mailui_test: %d\n", f); return 1; }
		printf("PASS: mailui_test (%d classes without an instance)\n", skipped);
		return 0;
	}
}
