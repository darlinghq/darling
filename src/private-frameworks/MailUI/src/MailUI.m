/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MailUI/MailUI.h>
#import <WebKit/WKProcessPool.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#import <dispatch/dispatch.h>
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
MAILUI_EXPORT NSString * const MFImageGlyphQuickReplySend = @"paperplane";
MAILUI_EXPORT NSString * const MFImageGlyphQuoteLevel = @"quotelevel";
MAILUI_EXPORT NSString * const MFImageGlyphReadLater = @"clock";
MAILUI_EXPORT NSString * const MFImageGlyphSearchDefaultLink = @"safari";
MAILUI_EXPORT NSString * const MFImageGlyphSearchDefaultLocation = @"mappin.circle.fill";
MAILUI_EXPORT NSString * const MFImageGlyphSendLater = @"arrow.up.circle.badge.clock";
MAILUI_EXPORT NSString * const MFImageGlyphShowWritingTools = @"apple.writing.tools";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarAddMailbox = @"folder.badge.plus";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarAllInboxes = @"tray.2";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarAllMailboxes = @"tray.2";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarArchive = @"archivebox";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarBusinesses = @"cart";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarDrafts = @"doc";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarError = @"exclamationmark.triangle";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarFlagFilled = @"flag.fill";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarFlagged = @"flag";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarFolder = @"folder";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarFollowUp = @"envelope.open.badge.clock";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarInbox = @"tray";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarJunk = @"xmark.bin";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarOutbox = @"tray.and.arrow.up";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarReadLater = @"clock";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarSendLater = @"calendar";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarSent = @"paperplane";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarSmartMailbox = @"gearshape";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarTrash = @"trash";
MAILUI_EXPORT NSString * const MFImageGlyphSidebarVIPs = @"star";
MAILUI_EXPORT NSString * const MFImageGlyphToolbarInsertAttachment = @"paperclip";
MAILUI_EXPORT NSString * const MFImageGlyphToolbarInsertOriginalAttachment = @"rectangle.and.paperclip";
MAILUI_EXPORT NSString * const MFImageGlyphToolbarInsertPhoto = @"photo.on.rectangle";
MAILUI_EXPORT NSString * const MFImageGlyphToolbarViewOptions = @"ellipsis";
MAILUI_EXPORT NSString * const MFImageGlyphToolbarViewOptionsCircle = @"ellipsis.circle";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarArchive = @"archivebox";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarCompose = @"square.and.pencil";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarDrafts = @"doc";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarFlagClear = @"flag.slash.fill";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarForward = @"arrowshape.turn.up.forward";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarGenericMailbox = @"folder";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarGoBack = @"chevron.backward";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarInbox = @"tray";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarJunk = @"xmark.bin";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarMarkAsRead = @"envelope.open";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarMarkAsUnread = @"envelope.badge";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarMarkup = @"pencil.tip.crop.circle";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarMoveChevron = @"chevron.forward";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarMoveTo = @"folder";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarRelatedMessages = @"mail.stack";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarReply = @"arrowshape.turn.up.backward";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarReplyAll = @"arrowshape.turn.up.backward.2";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarSend = @"paperplane.fill";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarSent = @"paperplane";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarSidebar = @"sidebar.leading";
MAILUI_EXPORT NSString * const MFImageGlyphTouchBarTrash = @"trash";
MAILUI_EXPORT NSString * const MUIAddressPasteboardType = @"MUIAddressPasteboardType";
MAILUI_EXPORT NSString * const MUIComposeGroupIdentifier = @"compose";
MAILUI_EXPORT NSString * const MUIContextMenuAbsoluteLinkURLKey = @"SelectionContextDictionaryKeyAbsoluteLinkURL";
MAILUI_EXPORT NSString * const MUIContextMenuAttachmentIdentifierKey = @"AttachmentIdentifier";
MAILUI_EXPORT NSString * const MUIContextMenuSelectedAttachmentIdentifiersKey = @"SelectedAttachmentIdentifiers";
MAILUI_EXPORT NSString * const MUIContextMenuSelectionIsRichLinkKey = @"SelectionIsRichLink";
MAILUI_EXPORT NSString * const MUIContextMenuSelectionIsWebAddressKey = @"SelectionIsWebAddress";
MAILUI_EXPORT NSString * const MUICustomImageGlyphNameEditLink = @"link.badge.ellipsis";
MAILUI_EXPORT NSString * const MUICustomImageGlyphNameRemoveLink = @"link.badge.minus";
MAILUI_EXPORT NSString * const MUICustomImageGlyphNameRemoveStyle = @"paintbrush.badge.minus";
MAILUI_EXPORT NSString * const MUICustomImageGlyphNameUnsubscribe = @"envelope.badge.minus";
MAILUI_EXPORT NSString * const MUIKeyPathAddresses = @"addresses";
MAILUI_EXPORT NSString * const MUIManagedDeviceRestrictionApplicationAccessDomain = @"com.apple.applicationaccess";
MAILUI_EXPORT NSString * const MUIMessageListObjectProxyGeneratedNoSenderNotification = @"MUIMessageListObjectProxyGeneratedNoSenderNotification";
MAILUI_EXPORT NSString * const MUIMessageListObjectProxyKeyPathAttachmentString = @"attachmentsString";
MAILUI_EXPORT NSString * const MUIMessageListObjectProxyKeyPathFirstFlagName = @"firstFlagName";
MAILUI_EXPORT NSString * const MUIMessageListTableCellViewLayoutString = @"Agjy";
MAILUI_EXPORT NSString * const MUIRichMessageCellBaseKeyPathDateLabelTextEncapsulation = @"dateLabelTextEncapsulation";
MAILUI_EXPORT NSString * const MUIRichMessageCellBaseKeyPathDateTimeString = @"dateTimeString";
MAILUI_EXPORT NSString * const MUIRichMessageCellBaseKeyPathFirstFlagImage = @"firstFlagImage";
MAILUI_EXPORT NSString * const MUIStringKeyOpenMultipleAttachmentTitle = @"OpenMultipleAttachmentTitle";
MAILUI_EXPORT NSString * const MUIStringKeyOpenOneAttachmentTitle = @"OpenOneAttachmentTitle";
MAILUI_EXPORT NSString * const MUIStringKeyQuickLookMultipleAttachmentsTitle = @"QuickLookMultipleAttachmentsTitle";
MAILUI_EXPORT NSString * const MUIStringKeyQuickLookOneAttachmentTitle = @"QuickLookOneAttachmentTitle";
MAILUI_EXPORT NSString * const MUIStringKeySaveButton = @"SaveButton";
MAILUI_EXPORT NSString * const MUIStringKeySaveMultipleAttachmentsTitle = @"SaveMultipleAttachmentsTitle";
MAILUI_EXPORT NSString * const MUIStringKeySaveOneAttachmentTitle = @"SaveOneAttachmentTitle";
MAILUI_EXPORT NSString * const MUIStringKeyShare = @"ShareMenuItem";
MAILUI_EXPORT NSString * const MUIStringKeyViewAttachmentAsIconTitle = @"ViewAttachmentAsIconTitle";
MAILUI_EXPORT NSString * const MUIStringKeyViewAttachmentInPlaceTitle = @"ViewAttachmentInPlaceTitle";
MAILUI_EXPORT NSString * const MUISuggestionsPasteboardType = @"com.apple.mail.mailUI.SuggestionsPasteboardType";
MAILUI_EXPORT NSString * const MUIUserFontChangedNotification = @"MUIUserFontChangedNotification";
MAILUI_EXPORT NSString * const MUIWebDocumentContextKeyLocalizedStrings = @"localizedStrings";
MAILUI_EXPORT NSString * const MUIWebDocumentPasteboardType = @"MUIWebDocumentPasteboardType";
MAILUI_EXPORT NSString * const MessageViewAppearanceChangedNotification = @"MessageViewAppearanceChanged";
MAILUI_EXPORT NSString * const sStringKeyAXFlaggedWithName = @"AXFlaggedWithName%1$@";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define MAILUI_STUB_FN(fn) MAILUI_EXPORT void *fn(void) { return NULL; }
MAILUI_STUB_FN(EMCategoryTypeForBucket)
MAILUI_STUB_FN(MUIAccessibilityIdentifierForBucket)
MAILUI_STUB_FN(MUIBucketAllowsPriorityMessageDisplay)
MAILUI_STUB_FN(MUIBucketFromEMCategoryType)
MAILUI_STUB_FN(MUILocalizedOnboardingStringPrimaryInformation)
MAILUI_STUB_FN(MUILocalizedStringFromBucket)
MAILUI_STUB_FN(MUIOnboardingTipFromBucket)
MAILUI_STUB_FN(MUIOnboardingTipKeyForTip)
MAILUI_STUB_FN(MUIPlatformTextColorForBucket)
MAILUI_STUB_FN(MUISolariumFeatureEnabled)
MAILUI_STUB_FN(MUIStringFromBucket)
MAILUI_STUB_FN(MUITimeSensitiveImageNameForCategoryType)
#undef MAILUI_STUB_FN

// A function that returns NULL would leave the four values of the rectangle undefined.
CGRect MUICGRectFromNSDictionary(NSDictionary *dictionary)
{
	(void)dictionary;
	return CGRectZero;
}

static inline void MailUIForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

// The class is asked, not super: NSTokenAttachmentCell gives a void signature for every selector until
// darlinghq/darling-cocotron#2490 is merged.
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

// The field keeps what Mail puts in and shows nothing of it. GUESS: the value is an array, empty at first.
static char kMUIAddressesKey;

@implementation MUIAddressField (Addresses)
- (NSArray *)addresses
{
	NSArray *addresses = objc_getAssociatedObject(self, &kMUIAddressesKey);
	return addresses ? addresses : [NSArray array];
}
- (void)setAddresses:(NSArray *)addresses { objc_setAssociatedObject(self, &kMUIAddressesKey, addresses, OBJC_ASSOCIATION_COPY); }
- (BOOL)isEmpty { return [[self addresses] count] == 0; }
@end

@implementation MUICollectionView (Layout)
// GUESS: with NO, Mail raises an exception while it makes its first window. See PROVENANCE.md.
- (BOOL)_tryToEncapsulateSubtreeLayout { return YES; }
@end

// AppKit of Darling (NSImage+TemplateDrawing.h): the coverage of a template image, filled with a color.
@interface NSImage (MailUITemplateDrawing)
- (void)_drawTemplateInRect:(NSRect)rect color:(NSColor *)color fraction:(CGFloat)fraction;
@end

static NSImage *MailUIFlagSymbol(void)
{
	return [NSImage imageWithSystemSymbolName:MFImageGlyphFilteringFlagged accessibilityDescription:nil];
}

// The flag symbol filled with the color, drawn at the resolution of wherever it is shown. Owned by the caller.
static NSImage *MailUINewFlagImage(NSColor *color)
{
	NSImage *symbol = MailUIFlagSymbol();
	if (symbol == nil)
		return nil;
	// AppKit here stores the colors of a symbol configuration and does not draw them, so the symbol is painted over.
	return [[NSImage imageWithSize:[symbol size] flipped:NO drawingHandler:^BOOL(NSRect rect) {
		[symbol _drawTemplateInRect:rect color:color fraction:1];
		return YES;
	}] retain];
}

// One image for each color, made when it is first asked for.
#define MAILUI_FLAG(name, systemColor) \
	- (NSImage *)name \
	{ \
		static NSImage *image; \
		static dispatch_once_t once; \
		dispatch_once(&once, ^{ image = MailUINewFlagImage([NSColor systemColor]); }); \
		return image; \
	}

@implementation MUIFlagIconFactory (Icon)
// GUESS: what the number means is not known, so every flag has the same icon. See PROVENANCE.md.
+ (NSImage *)iconForFlag:(NSInteger)flag {
	(void)flag;
	return MailUIFlagSymbol();
}

// The main window binds these keys of an instance. GUESS: each is the flag in the system color of that name.
MAILUI_FLAG(gray, systemGrayColor)
MAILUI_FLAG(purple, systemPurpleColor)
MAILUI_FLAG(blue, systemBlueColor)
MAILUI_FLAG(green, systemGreenColor)
MAILUI_FLAG(yellow, systemYellowColor)
MAILUI_FLAG(orange, systemOrangeColor)
MAILUI_FLAG(red, systemRedColor)
@end

@implementation MUIWKWebViewConfigurationManager (Compose)
+ (instancetype)sharedInstance { return DarlingStubSharedObject(self); }
+ (void)appendCommonStyles:(id)styles { (void)styles; }
@end

@implementation MUIiCloudMailCleanupService (Availability)
+ (BOOL)isFeatureAvailable { return NO; }
@end

@implementation MUIRichTableRowView (Reuse)
+ (NSString *)reusableIdentifier { return NSStringFromClass(self); }
@end

@implementation MUIRichMessageCellBase (Reuse)
+ (NSString *)reusableIdentifier { return NSStringFromClass(self); }
@end

// The names come from messages that Mail sends; the results are inferred from the names.
@interface WKProcessPool (MailUI)
+ (WKProcessPool *)mui_processPool;
+ (NSString *)mui_remoteContentProxySchemePrefix;
@end

@implementation WKProcessPool (MailUI)
// One pool for all web views of Mail, so that they share their processes.
+ (WKProcessPool *)mui_processPool
{
	static WKProcessPool *pool;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ pool = [[WKProcessPool alloc] init]; });
	return pool;
}

// Own text. Mail passes it on to EMRemoteContentURLSchemeHandler, which does nothing yet.
+ (NSString *)mui_remoteContentProxySchemePrefix
{
	return @"mail-remote-content-";
}
@end

// The suggesters suggest nothing.
@implementation MUISearchResultsSuggester (Start)
+ (instancetype)linksSuggesterWithBundleID:(NSString *)bundleID messageRepository:(id)repository senderQueryManager:(id)manager
{
	(void)bundleID;
	(void)repository;
	(void)manager;
	DARLING_NOT_IMPLEMENTED();
	return [[[self alloc] init] autorelease];
}
+ (instancetype)documentsSuggesterWithBundleID:(NSString *)bundleID messageRepository:(id)repository senderQueryManager:(id)manager
{
	(void)bundleID;
	(void)repository;
	(void)manager;
	DARLING_NOT_IMPLEMENTED();
	return [[[self alloc] init] autorelease];
}
@end

@implementation MUISearchRecentSuggester (Start)
+ (instancetype)suggesterWithPersistentDirectory:(id)directory
{
	(void)directory;
	DARLING_NOT_IMPLEMENTED();
	return [[[self alloc] init] autorelease];
}
@end

@implementation MUISearchRankedSuggester (Start)
+ (instancetype)suggesterWithBundleID:(NSString *)bundleID
{
	(void)bundleID;
	DARLING_NOT_IMPLEMENTED();
	return [[[self alloc] init] autorelease];
}
@end

@implementation MUIRichMessageCellBase (Start)
+ (CGFloat)_calculateRowHeightUsingTextField:(NSTextField *)textField
{
	DARLING_NOT_IMPLEMENTED();
	return textField.intrinsicContentSize.height;
}
@end
