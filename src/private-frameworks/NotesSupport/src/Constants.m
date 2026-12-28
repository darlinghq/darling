/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesSupport/NotesSupport.h>

/* The real values are not public: each string is its own name. */
#define NAMED_STRING(name) NSString *const name = @#name

NAMED_STRING(ICACAccountPropertyDidChooseToMigrate);
NAMED_STRING(ICErrorAttachmentCountKey);
NAMED_STRING(ICErrorFailingObjectIDKey);
NAMED_STRING(ICErrorFailureReasonKey);
NAMED_STRING(ICFolderCustomNoteSortTypeQuerySortKey);
NAMED_STRING(ICLocalAccountDidChooseToMigrateKey);
NAMED_STRING(ICLocalAccountDidChooseToMigrateNotification);
NAMED_STRING(ICManagedObjectContextUpdaterDidMergeNotification);
NAMED_STRING(ICMigrationStateChangeAccountID);
NAMED_STRING(ICMigrationStateChangeUserInitiated);
NAMED_STRING(ICMigrationStateDidChangeNotification);
NAMED_STRING(ICMigrationStateWillChangeNotification);
NSString *const ICNotesAppBundleIdentifier = @"com.apple.Notes";
NAMED_STRING(ICSettingsNoteDateHeadersTypeKey);
NAMED_STRING(ICSettingsNoteListSortTypeKey);
NAMED_STRING(ICSettingsQueryDateHeadersTypeKey);
NAMED_STRING(ICSharingServiceNameShareToNote);
NAMED_STRING(ICSharingServiceNameShareToNoteDebug);
NAMED_STRING(kICDefaultsKeyDidChooseToMigrateLocalAccount);
NAMED_STRING(kICDefaultsKeyDidMigrateLocalAccount);
NAMED_STRING(kICDisableGASRAvailabilityCheck);
NAMED_STRING(kICDisableViewProviderCache);
NAMED_STRING(kICEnableFCSReportAConcern);
NAMED_STRING(kICEnableForcediCloudMigrationDefaultsKey);
NAMED_STRING(kICEnableLinkConversion);
NAMED_STRING(kICEnableMathDebugHighlighting);
NAMED_STRING(kICEnablePaperDocumentMarkup);
NAMED_STRING(kICEnableSmartTagsDefaultsKey);
NAMED_STRING(kICInternalSettingsDisableMentionNotifications);
NAMED_STRING(kICInternalSettingsDisableSingleLineA);
NAMED_STRING(kICInternalSettingsLogStateOnLaunchDefaultsKey);
NAMED_STRING(kICInternalSettingsResetMigrationStateDefaultKey);
NAMED_STRING(kICInternalSettingsShowICloudIMAPAccountDefaultKey);
NAMED_STRING(kICInternalSettingsShowLocalHTMLNotesDefaultKey);
NAMED_STRING(kICReindexOnLaunchKey);
NAMED_STRING(kICSearchIndexingVersionKey);
NAMED_STRING(kICSpotlightClientStateDataKey);
NAMED_STRING(kReachabilityChangedNotification);

const NSUInteger ICAttachmentNameMaxLength = 255;
