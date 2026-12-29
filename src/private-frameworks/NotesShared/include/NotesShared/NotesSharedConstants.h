/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef NOTESSHAREDCONSTANTS_H
#define NOTESSHAREDCONSTANTS_H

#import <Foundation/Foundation.h>

__attribute__((visibility("default"))) extern NSString *const ICAccountDidChangePassphraseNotification;
__attribute__((visibility("default"))) extern NSString *const ICAccountWillBeDeletedNotification;
__attribute__((visibility("default"))) extern NSString *const ICAccountWillChangePassphraseNotification;
__attribute__((visibility("default"))) extern NSString *const ICAccountsDidChangeNotification;
__attribute__((visibility("default"))) extern NSString *const ICAttachmentDidLoadNotification;
__attribute__((visibility("default"))) extern NSString *const ICAttachmentDidUpdateMarkupDataNotification;
__attribute__((visibility("default"))) extern NSString *const ICAttachmentPreviewImagesDidUpdateNotification;
__attribute__((visibility("default"))) extern NSString *const ICAttachmentUTTypeGallery;
__attribute__((visibility("default"))) extern NSString *const ICAttachmentUTTypeInlineDrawing;
__attribute__((visibility("default"))) extern NSString *const ICAttachmentUTTypeInlineDrawingV1;
__attribute__((visibility("default"))) extern NSString *const ICAttachmentUTTypePaperDocumentPDF;
__attribute__((visibility("default"))) extern NSString *const ICAttachmentUTTypePaperDocumentScan;
__attribute__((visibility("default"))) extern NSString *const ICAttachmentUTTypeSystemPaper;
__attribute__((visibility("default"))) extern NSString *const ICAttachmentUTTypeTable;
__attribute__((visibility("default"))) extern NSString *const ICAttachmentWasDeletedNotification;
__attribute__((visibility("default"))) extern NSString *const ICAttachmentWasUndeletedNotification;
__attribute__((visibility("default"))) extern NSString *const ICAuthenticationStateDidAuthenticateNotification;
__attribute__((visibility("default"))) extern NSString *const ICAuthenticationStateDidDeauthenticateNotification;
__attribute__((visibility("default"))) extern NSString *const ICCloudContextHasPendingOperationsDidChangeNotification;
__attribute__((visibility("default"))) extern NSString *const ICCloudRecordTypeAccountData;
__attribute__((visibility("default"))) extern NSString *const ICCloudSyncingObjectRecordKeyCryptoIterationCount;
__attribute__((visibility("default"))) extern NSString *const ICCloudSyncingObjectRecordKeyCryptoSalt;
__attribute__((visibility("default"))) extern NSString *const ICNoteContextDidMergeChangesFromContextDidSaveNotification;
__attribute__((visibility("default"))) extern NSString *const ICNoteDidPerformMergeNotification;
__attribute__((visibility("default"))) extern NSString *const ICNoteEntityName;
__attribute__((visibility("default"))) extern NSString *const ICNotePasteboardUTI;
__attribute__((visibility("default"))) extern NSString *const ICNoteWillBeDeletedNotification;
__attribute__((visibility("default"))) extern NSString *const ICNoteWillBeUndeletedNotification;
__attribute__((visibility("default"))) extern NSString *const ICNoteWillMoveFromRecentlyDeletedFolderNotification;
__attribute__((visibility("default"))) extern NSString *const ICNoteWillMoveToRecentlyDeletedFolderNotification;
__attribute__((visibility("default"))) extern NSString *const ICNotesAppURLScheme;
__attribute__((visibility("default"))) extern NSString *const ICNotesCloudContextDidFetchShareNotification;
__attribute__((visibility("default"))) extern NSString *const ICNotesCloudContextDidFetchShareNotificationAccountIDKey;
__attribute__((visibility("default"))) extern NSString *const ICNotesCloudContextDidFetchShareNotificationShareKey;
__attribute__((visibility("default"))) extern NSString *const ICNotesContextRefreshNotification;
__attribute__((visibility("default"))) extern NSString *const ICSimulateQuotaExceededOnTrashRecoveryKey;
__attribute__((visibility("default"))) extern NSString *const ICTTAttributeNameEmphasis;
__attribute__((visibility("default"))) extern NSString *const ICTTAttributeNameFont;
__attribute__((visibility("default"))) extern NSString *const ICTTAttributeNameFontHints;
__attribute__((visibility("default"))) extern NSString *const ICTTAttributeNameForegroundColor;
__attribute__((visibility("default"))) extern NSString *const ICTTAttributeNameGeneratedByWritingTools;
__attribute__((visibility("default"))) extern NSString *const ICTTAttributeNameParagraphStyle;
__attribute__((visibility("default"))) extern NSString *const ICTTAttributeNameReplicaID;
__attribute__((visibility("default"))) extern NSString *const ICTTAttributeNameStrikethrough;
__attribute__((visibility("default"))) extern NSString *const ICTTAttributeNameSuperscript;
__attribute__((visibility("default"))) extern NSString *const ICTTAttributeNameTimestamp;
__attribute__((visibility("default"))) extern NSString *const ICTTAttributeNameUnderline;
__attribute__((visibility("default"))) extern NSString *const ICTTMergeableUndoStringDidAddUndoNotification;
__attribute__((visibility("default"))) extern NSString *const ICTTNSAttachmentAttributeName;
__attribute__((visibility("default"))) extern NSString *const ICTTNSLinkAttributeName;
__attribute__((visibility("default"))) extern NSString *const ICTTNSWritingDirectionAttributeName;
__attribute__((visibility("default"))) extern NSString *const ICTableAttachmentProviderDidMergeTable;
__attribute__((visibility("default"))) extern NSString *const ICUserNotificationRegistrationCompleted;
__attribute__((visibility("default"))) extern NSString *const kICAirDropDocumentExtension;
__attribute__((visibility("default"))) extern NSString *const kICCloudNotificationsNotesPayloadInlineAttachmentUUIDKey;
__attribute__((visibility("default"))) extern NSString *const kICCloudNotificationsNotesPayloadKey;
__attribute__((visibility("default"))) extern NSString *const kICCloudNotificationsNotesPayloadNoteUUIDKey;
__attribute__((visibility("default"))) extern NSString *const kICCurrentAccountKeyIdentifierV2;
__attribute__((visibility("default"))) extern NSString *const kICNotificationNoteIdentifierKey;

__attribute__((visibility("default"))) extern const NSUInteger ICDateFilterRelativeRangeSelectionTypeValidCount;
__attribute__((visibility("default"))) extern const NSUInteger ICFilterTypeCount;
__attribute__((visibility("default"))) extern const NSUInteger ICFolderNameMaxLength;

__attribute__((visibility("default"))) extern NSString *const DeviceLocalAccountID;
__attribute__((visibility("default"))) void *ICCipherNameForCipherVersion(void);
__attribute__((visibility("default"))) void *ICColorForEmphasisColorType(void);
__attribute__((visibility("default"))) void *ICEmphasisColorTypeForTag(void);
__attribute__((visibility("default"))) void *ICIsNotesURLScheme(void);
__attribute__((visibility("default"))) void *ICNewLegacyContext(void);
__attribute__((visibility("default"))) void *NSStringForEmphasisColorType(void);
__attribute__((visibility("default"))) void *NotesAppIsValidURL(void);
__attribute__((visibility("default"))) void *NotesAppPredicateForNoteMentionedInURL(void);
__attribute__((visibility("default"))) void *NotesAppURLForNoteIdentifierOrTokenContentIdentifier(void);
__attribute__((visibility("default"))) void *ic_currentEmphasisColorTypeDefault(void);

#endif
