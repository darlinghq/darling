/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesShared/NotesSharedConstants.h>

NSString *const DeviceLocalAccountID = @"DeviceLocalAccountID";
NSString *const ICAccountDidChangePassphraseNotification = @"ICAccountDidChangePassphraseNotification";
NSString *const ICAccountWillBeDeletedNotification = @"ICAccountWillBeDeletedNotification";
NSString *const ICAccountWillChangePassphraseNotification = @"ICAccountWillChangePassphraseNotification";
NSString *const ICAccountsDidChangeNotification = @"ICAccountsDidChangeNotification";
NSString *const ICAttachmentDidLoadNotification = @"ICAttachmentDidLoadNotification";
NSString *const ICAttachmentDidUpdateMarkupDataNotification = @"ICAttachmentDidUpdateMarkupDataNotification";
NSString *const ICAttachmentPreviewImagesDidUpdateNotification = @"ICAttachmentPreviewImagesDidUpdateNotification";
NSString *const ICAttachmentUTTypeGallery = @"ICAttachmentUTTypeGallery";
NSString *const ICAttachmentUTTypeInlineDrawing = @"ICAttachmentUTTypeInlineDrawing";
NSString *const ICAttachmentUTTypeInlineDrawingV1 = @"ICAttachmentUTTypeInlineDrawingV1";
NSString *const ICAttachmentUTTypePaperDocumentPDF = @"ICAttachmentUTTypePaperDocumentPDF";
NSString *const ICAttachmentUTTypePaperDocumentScan = @"ICAttachmentUTTypePaperDocumentScan";
NSString *const ICAttachmentUTTypeSystemPaper = @"ICAttachmentUTTypeSystemPaper";
NSString *const ICAttachmentUTTypeTable = @"ICAttachmentUTTypeTable";
NSString *const ICAttachmentWasDeletedNotification = @"ICAttachmentWasDeletedNotification";
NSString *const ICAttachmentWasUndeletedNotification = @"ICAttachmentWasUndeletedNotification";
NSString *const ICAuthenticationStateDidAuthenticateNotification = @"ICAuthenticationStateDidAuthenticateNotification";
NSString *const ICAuthenticationStateDidDeauthenticateNotification = @"ICAuthenticationStateDidDeauthenticateNotification";
NSString *const ICCloudContextHasPendingOperationsDidChangeNotification = @"ICCloudContextHasPendingOperationsDidChangeNotification";
NSString *const ICCloudRecordTypeAccountData = @"ICCloudRecordTypeAccountData";
NSString *const ICCloudSyncingObjectRecordKeyCryptoIterationCount = @"ICCloudSyncingObjectRecordKeyCryptoIterationCount";
NSString *const ICCloudSyncingObjectRecordKeyCryptoSalt = @"ICCloudSyncingObjectRecordKeyCryptoSalt";
NSString *const ICNoteContextDidMergeChangesFromContextDidSaveNotification = @"ICNoteContextDidMergeChangesFromContextDidSaveNotification";
NSString *const ICNoteDidPerformMergeNotification = @"ICNoteDidPerformMergeNotification";
NSString *const ICNoteEntityName = @"ICNote";
NSString *const ICNotePasteboardUTI = @"ICNotePasteboardUTI";
NSString *const ICNoteWillBeDeletedNotification = @"ICNoteWillBeDeletedNotification";
NSString *const ICNoteWillBeUndeletedNotification = @"ICNoteWillBeUndeletedNotification";
NSString *const ICNoteWillMoveFromRecentlyDeletedFolderNotification = @"ICNoteWillMoveFromRecentlyDeletedFolderNotification";
NSString *const ICNoteWillMoveToRecentlyDeletedFolderNotification = @"ICNoteWillMoveToRecentlyDeletedFolderNotification";
NSString *const ICNotesAppURLScheme = @"ICNotesAppURLScheme";
NSString *const ICNotesCloudContextDidFetchShareNotification = @"ICNotesCloudContextDidFetchShareNotification";
NSString *const ICNotesCloudContextDidFetchShareNotificationAccountIDKey = @"ICNotesCloudContextDidFetchShareNotificationAccountIDKey";
NSString *const ICNotesCloudContextDidFetchShareNotificationShareKey = @"ICNotesCloudContextDidFetchShareNotificationShareKey";
NSString *const ICNotesContextRefreshNotification = @"ICNotesContextRefreshNotification";
NSString *const ICSimulateQuotaExceededOnTrashRecoveryKey = @"ICSimulateQuotaExceededOnTrashRecoveryKey";
NSString *const ICTTAttributeNameEmphasis = @"ICTTAttributeNameEmphasis";
NSString *const ICTTAttributeNameFont = @"ICTTAttributeNameFont";
NSString *const ICTTAttributeNameFontHints = @"ICTTAttributeNameFontHints";
NSString *const ICTTAttributeNameForegroundColor = @"ICTTAttributeNameForegroundColor";
NSString *const ICTTAttributeNameGeneratedByWritingTools = @"ICTTAttributeNameGeneratedByWritingTools";
NSString *const ICTTAttributeNameParagraphStyle = @"ICTTAttributeNameParagraphStyle";
NSString *const ICTTAttributeNameReplicaID = @"ICTTAttributeNameReplicaID";
NSString *const ICTTAttributeNameStrikethrough = @"ICTTAttributeNameStrikethrough";
NSString *const ICTTAttributeNameSuperscript = @"ICTTAttributeNameSuperscript";
NSString *const ICTTAttributeNameTimestamp = @"ICTTAttributeNameTimestamp";
NSString *const ICTTAttributeNameUnderline = @"ICTTAttributeNameUnderline";
NSString *const ICTTMergeableUndoStringDidAddUndoNotification = @"ICTTMergeableUndoStringDidAddUndoNotification";
NSString *const ICTTNSAttachmentAttributeName = @"NSAttachment";
NSString *const ICTTNSLinkAttributeName = @"NSLink";
NSString *const ICTTNSWritingDirectionAttributeName = @"NSWritingDirection";
NSString *const ICTableAttachmentProviderDidMergeTable = @"ICTableAttachmentProviderDidMergeTable";
NSString *const ICUserNotificationRegistrationCompleted = @"ICUserNotificationRegistrationCompleted";
NSString *const kICAirDropDocumentExtension = @"kICAirDropDocumentExtension";
NSString *const kICCloudNotificationsNotesPayloadInlineAttachmentUUIDKey = @"kICCloudNotificationsNotesPayloadInlineAttachmentUUIDKey";
NSString *const kICCloudNotificationsNotesPayloadKey = @"kICCloudNotificationsNotesPayloadKey";
NSString *const kICCloudNotificationsNotesPayloadNoteUUIDKey = @"kICCloudNotificationsNotesPayloadNoteUUIDKey";
NSString *const kICCurrentAccountKeyIdentifierV2 = @"kICCurrentAccountKeyIdentifierV2";
NSString *const kICNotificationNoteIdentifierKey = @"kICNotificationNoteIdentifierKey";

const NSUInteger ICDateFilterRelativeRangeSelectionTypeValidCount = 0;
const NSUInteger ICFilterTypeCount = 0;
const NSUInteger ICFolderNameMaxLength = 255;

#define NOT_IMPLEMENTED(name) \
	void *name(void) \
	{ \
		static dispatch_once_t once; \
		dispatch_once(&once, ^{ \
			NSLog(@"NotesShared: %s is not implemented", #name); \
		}); \
		return NULL; \
	}

NOT_IMPLEMENTED(ICCipherNameForCipherVersion)
NOT_IMPLEMENTED(ICColorForEmphasisColorType)
NOT_IMPLEMENTED(ICEmphasisColorTypeForTag)
NOT_IMPLEMENTED(ICIsNotesURLScheme)
NOT_IMPLEMENTED(ICNewLegacyContext)
NOT_IMPLEMENTED(NSStringForEmphasisColorType)
NOT_IMPLEMENTED(NotesAppIsValidURL)
NOT_IMPLEMENTED(NotesAppPredicateForNoteMentionedInURL)
NOT_IMPLEMENTED(NotesAppURLForNoteIdentifierOrTokenContentIdentifier)
NOT_IMPLEMENTED(ic_currentEmphasisColorTypeDefault)
