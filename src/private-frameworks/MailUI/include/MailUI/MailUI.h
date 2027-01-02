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

MAILUI_EXPORT extern NSString * const DefaultsKeyViewMessagesWithDarkBackgrounds;
MAILUI_EXPORT extern NSString * const MFImageGlyphAccountInfoUnread;
MAILUI_EXPORT extern NSString * const MFImageGlyphAccountInfoUnreadHeader;
MAILUI_EXPORT extern NSString * const MFImageGlyphAddLink;
MAILUI_EXPORT extern NSString * const MFImageGlyphAddressHistoryPerson;
MAILUI_EXPORT extern NSString * const MFImageGlyphCloseXMark;
MAILUI_EXPORT extern NSString * const MFImageGlyphCommonAlert;
MAILUI_EXPORT extern NSString * const MFImageGlyphCommonAscendingSort;
MAILUI_EXPORT extern NSString * const MFImageGlyphCommonBlockedSender;
MAILUI_EXPORT extern NSString * const MFImageGlyphCommonDescendingSort;
MAILUI_EXPORT extern NSString * const MFImageGlyphCommonOffline;
MAILUI_EXPORT extern NSString * const MFImageGlyphCommonScrollArrowDown;
MAILUI_EXPORT extern NSString * const MFImageGlyphCommonScrollArrowUp;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposeAttachmentsPlaceholder;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposeEncryptionOff;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposeEncryptionOn;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposeExcludeAttachments;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposeIncludeAttachments;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposeMailDrop;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposePlainText;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposeReply;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposeReplyAll;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposeRichText;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposeSignature;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposeSignatureOff;
MAILUI_EXPORT extern NSString * const MFImageGlyphComposeSignatureOn;
MAILUI_EXPORT extern NSString * const MFImageGlyphDecreaseQuoteLevel;
MAILUI_EXPORT extern NSString * const MFImageGlyphFavoritesDropDown;
MAILUI_EXPORT extern NSString * const MFImageGlyphFavoritesToolbarMore;
MAILUI_EXPORT extern NSString * const MFImageGlyphFilter;
MAILUI_EXPORT extern NSString * const MFImageGlyphFilterFollowUpMailbox;
MAILUI_EXPORT extern NSString * const MFImageGlyphFilterToggleSystemImage;
MAILUI_EXPORT extern NSString * const MFImageGlyphFilterTouchedByCleanupMailbox;
MAILUI_EXPORT extern NSString * const MFImageGlyphFilteringAttachments;
MAILUI_EXPORT extern NSString * const MFImageGlyphFilteringDisabled;
MAILUI_EXPORT extern NSString * const MFImageGlyphFilteringEnabled;
MAILUI_EXPORT extern NSString * const MFImageGlyphFilteringFlagged;
MAILUI_EXPORT extern NSString * const MFImageGlyphFilteringMailbox;
MAILUI_EXPORT extern NSString * const MFImageGlyphFilteringUnread;
MAILUI_EXPORT extern NSString * const MFImageGlyphFilteringVIP;
MAILUI_EXPORT extern NSString * const MFImageGlyphFocusCircle;
MAILUI_EXPORT extern NSString * const MFImageGlyphHME;
MAILUI_EXPORT extern NSString * const MFImageGlyphIncreaseQuoteLevel;
MAILUI_EXPORT extern NSString * const MFImageGlyphInsertDrawing;
MAILUI_EXPORT extern NSString * const MFImageGlyphInstantAnswersArrowForward;
MAILUI_EXPORT extern NSString * const MFImageGlyphInstantAnswersFlightIcon;
MAILUI_EXPORT extern NSString * const MFImageGlyphInstantAnswersHotelIcon;
MAILUI_EXPORT extern NSString * const MFImageGlyphLink;
MAILUI_EXPORT extern NSString * const MFImageGlyphLoadBlockedContent;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplayAttachment;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplayEncrypted;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplayEncryptionError;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplayFlag;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplayFoundInMailbox;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplayFoundInSent;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplayInfo;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplayMailboxHeader;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplaySignatureError;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplaySigned;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplayUnread;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplayVIPFilled;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplayVIPOutline;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageDisplayVerified;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListAttachment;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListBlocked;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListFlag;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListFlagFilled;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListFollowUp;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListHideMyEmailWarningSign;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListHighPriority;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListMuteFilled;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListMuteOutline;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListSwipeAddReadLater;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListSwipeArchive;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListSwipeDelete;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListSwipeRead;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListSwipeRemoveFollowUp;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListSwipeRemoveReadLater;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListSwipeUnread;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListSwipeUpdateReadLater;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListThread;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListUnread;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListUnreadOutline;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListVIPFilled;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageListVIPOutline;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageViewerJunk;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageViewerMute;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageViewerNotJunk;
MAILUI_EXPORT extern NSString * const MFImageGlyphMessageViewerUnmute;
MAILUI_EXPORT extern NSString * const MFImageGlyphPasteAndMatchStyle;
MAILUI_EXPORT extern NSString * const MFImageGlyphQuickReplySend;
MAILUI_EXPORT extern NSString * const MFImageGlyphQuoteLevel;
MAILUI_EXPORT extern NSString * const MFImageGlyphReadLater;
MAILUI_EXPORT extern NSString * const MFImageGlyphSearchDefaultLink;
MAILUI_EXPORT extern NSString * const MFImageGlyphSearchDefaultLocation;
MAILUI_EXPORT extern NSString * const MFImageGlyphSendLater;
MAILUI_EXPORT extern NSString * const MFImageGlyphShowWritingTools;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarAddMailbox;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarAllInboxes;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarAllMailboxes;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarArchive;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarBusinesses;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarDrafts;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarError;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarFlagFilled;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarFlagged;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarFolder;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarFollowUp;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarInbox;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarJunk;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarOutbox;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarReadLater;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarSendLater;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarSent;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarSmartMailbox;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarTrash;
MAILUI_EXPORT extern NSString * const MFImageGlyphSidebarVIPs;
MAILUI_EXPORT extern NSString * const MFImageGlyphToolbarInsertAttachment;
MAILUI_EXPORT extern NSString * const MFImageGlyphToolbarInsertOriginalAttachment;
MAILUI_EXPORT extern NSString * const MFImageGlyphToolbarInsertPhoto;
MAILUI_EXPORT extern NSString * const MFImageGlyphToolbarViewOptions;
MAILUI_EXPORT extern NSString * const MFImageGlyphToolbarViewOptionsCircle;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarArchive;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarCompose;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarDrafts;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarFlagClear;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarForward;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarGenericMailbox;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarGoBack;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarInbox;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarJunk;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarMarkAsRead;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarMarkAsUnread;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarMarkup;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarMoveChevron;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarMoveTo;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarRelatedMessages;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarReply;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarReplyAll;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarSend;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarSent;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarSidebar;
MAILUI_EXPORT extern NSString * const MFImageGlyphTouchBarTrash;
MAILUI_EXPORT extern NSString * const MUIAddressPasteboardType;
MAILUI_EXPORT extern NSString * const MUIComposeGroupIdentifier;
MAILUI_EXPORT extern NSString * const MUIContextMenuAbsoluteLinkURLKey;
MAILUI_EXPORT extern NSString * const MUIContextMenuAttachmentIdentifierKey;
MAILUI_EXPORT extern NSString * const MUIContextMenuSelectedAttachmentIdentifiersKey;
MAILUI_EXPORT extern NSString * const MUIContextMenuSelectionIsRichLinkKey;
MAILUI_EXPORT extern NSString * const MUIContextMenuSelectionIsWebAddressKey;
MAILUI_EXPORT extern NSString * const MUICustomImageGlyphNameEditLink;
MAILUI_EXPORT extern NSString * const MUICustomImageGlyphNameRemoveLink;
MAILUI_EXPORT extern NSString * const MUICustomImageGlyphNameRemoveStyle;
MAILUI_EXPORT extern NSString * const MUICustomImageGlyphNameUnsubscribe;
MAILUI_EXPORT extern NSString * const MUIKeyPathAddresses;
MAILUI_EXPORT extern NSString * const MUIManagedDeviceRestrictionApplicationAccessDomain;
MAILUI_EXPORT extern NSString * const MUIMessageListObjectProxyGeneratedNoSenderNotification;
MAILUI_EXPORT extern NSString * const MUIMessageListObjectProxyKeyPathAttachmentString;
MAILUI_EXPORT extern NSString * const MUIMessageListObjectProxyKeyPathFirstFlagName;
MAILUI_EXPORT extern NSString * const MUIMessageListTableCellViewLayoutString;
MAILUI_EXPORT extern NSString * const MUIRichMessageCellBaseKeyPathDateLabelTextEncapsulation;
MAILUI_EXPORT extern NSString * const MUIRichMessageCellBaseKeyPathDateTimeString;
MAILUI_EXPORT extern NSString * const MUIRichMessageCellBaseKeyPathFirstFlagImage;
MAILUI_EXPORT extern NSString * const MUIStringKeyOpenMultipleAttachmentTitle;
MAILUI_EXPORT extern NSString * const MUIStringKeyOpenOneAttachmentTitle;
MAILUI_EXPORT extern NSString * const MUIStringKeyQuickLookMultipleAttachmentsTitle;
MAILUI_EXPORT extern NSString * const MUIStringKeyQuickLookOneAttachmentTitle;
MAILUI_EXPORT extern NSString * const MUIStringKeySaveButton;
MAILUI_EXPORT extern NSString * const MUIStringKeySaveMultipleAttachmentsTitle;
MAILUI_EXPORT extern NSString * const MUIStringKeySaveOneAttachmentTitle;
MAILUI_EXPORT extern NSString * const MUIStringKeyShare;
MAILUI_EXPORT extern NSString * const MUIStringKeyViewAttachmentAsIconTitle;
MAILUI_EXPORT extern NSString * const MUIStringKeyViewAttachmentInPlaceTitle;
MAILUI_EXPORT extern NSString * const MUISuggestionsPasteboardType;
MAILUI_EXPORT extern NSString * const MUIUserFontChangedNotification;
MAILUI_EXPORT extern NSString * const MUIWebDocumentContextKeyLocalizedStrings;
MAILUI_EXPORT extern NSString * const MUIWebDocumentPasteboardType;
MAILUI_EXPORT extern NSString * const MessageViewAppearanceChangedNotification;
MAILUI_EXPORT extern NSString * const sStringKeyAXFlaggedWithName;

/* GUESS: signature by the name. */
MAILUI_EXPORT CGRect MUICGRectFromNSDictionary(NSDictionary *dictionary);

/* GUESS: signatures unknown. */
MAILUI_EXPORT void *EMCategoryTypeForBucket(void);
MAILUI_EXPORT void *MUIAccessibilityIdentifierForBucket(void);
MAILUI_EXPORT void *MUIBucketAllowsPriorityMessageDisplay(void);
MAILUI_EXPORT void *MUIBucketFromEMCategoryType(void);
MAILUI_EXPORT void *MUILocalizedOnboardingStringPrimaryInformation(void);
MAILUI_EXPORT void *MUILocalizedStringFromBucket(void);
MAILUI_EXPORT void *MUIOnboardingTipFromBucket(void);
MAILUI_EXPORT void *MUIOnboardingTipKeyForTip(void);
MAILUI_EXPORT void *MUIPlatformTextColorForBucket(void);
MAILUI_EXPORT void *MUISolariumFeatureEnabled(void);
MAILUI_EXPORT void *MUIStringFromBucket(void);
MAILUI_EXPORT void *MUITimeSensitiveImageNameForCategoryType(void);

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
@interface MUIAddressField (Addresses)
- (NSArray *)addresses;
- (void)setAddresses:(NSArray *)addresses;
- (BOOL)isEmpty;
@end
MAILUI_EXPORT @interface MUIAddressTokenAttachmentCell : NSTokenAttachmentCell @end
MAILUI_EXPORT @interface MUIAppleIntelligenceOnboardingViewController : OBTemplateContainerViewController @end
MAILUI_EXPORT @interface MUIAppleIntelligenceOnboardingWindowController : NSWindowController @end
MAILUI_EXPORT @interface MUIAttachmentInfo : MSAttachmentInfo @end
MAILUI_EXPORT @interface MUICollectionCellView : NSView @end
MAILUI_EXPORT @interface MUICollectionView : NSView @end
@interface MUICollectionView (Layout)
- (BOOL)_tryToEncapsulateSubtreeLayout;
@end
@interface MUIFlagIconFactory (Icon)
+ (NSImage *)iconForFlag:(NSInteger)flag;
- (NSImage *)gray;
- (NSImage *)purple;
- (NSImage *)blue;
- (NSImage *)green;
- (NSImage *)yellow;
- (NSImage *)orange;
- (NSImage *)red;
@end
@interface MUIWKWebViewConfigurationManager (Compose)
+ (instancetype)sharedInstance;
+ (void)appendCommonStyles:(id)styles;
@end
@interface MUIiCloudMailCleanupService (Availability)
+ (BOOL)isFeatureAvailable;
@end
MAILUI_EXPORT @interface MUIMenuItem : NSMenuItem @end
MAILUI_EXPORT @interface MUIMessageListTableCellView : NSTableCellView @end
MAILUI_EXPORT @interface MUIResultSuggestion : MUISearchSuggestion @end
MAILUI_EXPORT @interface MUIRichTableRowView : NSTableRowView @end
@interface MUIRichTableRowView (Reuse)
+ (NSString *)reusableIdentifier;
@end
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
@interface MUIRichMessageCellBase (Reuse)
+ (NSString *)reusableIdentifier;
@end
MAILUI_EXPORT @interface RichMessageCellView : MUIRichMessageCellBase @end
MAILUI_EXPORT @interface RichMessageChildCellView : MUIRichMessageCellBase @end

@interface NSColor (MailUIQuoting)
+ (NSArray<NSColor *> *)quotingColorList;
- (NSString *)cssColorStringForAppearance:(NSAppearance *)appearance;
- (NSString *)cssColorString;
@end

// GUESS: the types of these (see PROVENANCE.md).
@interface MUISearchResultsSuggester (Start)
+ (instancetype)linksSuggesterWithBundleID:(NSString *)bundleID messageRepository:(id)repository senderQueryManager:(id)manager;
+ (instancetype)documentsSuggesterWithBundleID:(NSString *)bundleID messageRepository:(id)repository senderQueryManager:(id)manager;
@end

@interface MUISearchRecentSuggester (Start)
+ (instancetype)suggesterWithPersistentDirectory:(id)directory;
@end

@interface MUISearchRankedSuggester (Start)
+ (instancetype)suggesterWithBundleID:(NSString *)bundleID;
@end

@interface MUIRichMessageCellBase (Start)
+ (CGFloat)_calculateRowHeightUsingTextField:(NSTextField *)textField;
@end

#endif
