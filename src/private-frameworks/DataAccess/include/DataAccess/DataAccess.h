/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef DATAACCESS_H
#define DATAACCESS_H

#import <Foundation/Foundation.h>
#import <DataAccessExpress/DataAccessExpress.h>

#ifndef DATAACCESS_EXPORT
#define DATAACCESS_EXPORT __attribute__((visibility("default")))
#endif

DATAACCESS_EXPORT @interface DAAccount : NSObject @end
DATAACCESS_EXPORT @interface DAAccountChangeHandler : NSObject @end
DATAACCESS_EXPORT @interface DAAccountChangeUpdaterAccountStoreWrapper : NSObject @end
DATAACCESS_EXPORT @interface DAAccountClassNames : NSObject @end
DATAACCESS_EXPORT @interface DAAccountLoader : NSObject @end
DATAACCESS_EXPORT @interface DAAccountMonitor : NSObject @end
DATAACCESS_EXPORT @interface DAAccountUpgrader : NSObject @end
DATAACCESS_EXPORT @interface DAAction : NSObject @end
DATAACCESS_EXPORT @interface DAActivity : NSObject @end
DATAACCESS_EXPORT @interface DAAggDReporter : NSObject @end
DATAACCESS_EXPORT @interface DAAnalyticsReporter : NSObject @end
DATAACCESS_EXPORT @interface DABabysitter : NSObject @end
DATAACCESS_EXPORT @interface DACalDBHelper : NSObject @end
DATAACCESS_EXPORT @interface DADataHandler : NSObject @end
DATAACCESS_EXPORT @interface DAFolder : NSObject @end
DATAACCESS_EXPORT @interface DAKeychain : NSObject @end
DATAACCESS_EXPORT @interface DALocalDBGateKeeper : NSObject @end
DATAACCESS_EXPORT @interface DALocalDBHelper : NSObject @end
DATAACCESS_EXPORT @interface DALocalDBWatcher : NSObject @end
DATAACCESS_EXPORT @interface DALocalDBWatcherCalConcernedParty : NSObject @end
DATAACCESS_EXPORT @interface DALocalDBWatcherDBInfo : NSObject @end
DATAACCESS_EXPORT @interface DAMailMessage : NSObject @end
DATAACCESS_EXPORT @interface DAMailboxFetchSearchResultRequest : NSObject @end
DATAACCESS_EXPORT @interface DAMailboxRequest : NSObject @end
DATAACCESS_EXPORT @interface DAMessageFetchAttachmentRequest : NSObject @end
DATAACCESS_EXPORT @interface DAMessageMoveRequest : NSObject @end
DATAACCESS_EXPORT @interface DAMoveResponse : NSObject @end
DATAACCESS_EXPORT @interface DAPowerAssertionManager : NSObject @end
DATAACCESS_EXPORT @interface DAPriorityManager : NSObject @end
DATAACCESS_EXPORT @interface DAPriorityRequest : NSObject @end
DATAACCESS_EXPORT @interface DAResolveRecipientsRequest : NSObject @end
DATAACCESS_EXPORT @interface DAResolvedRecipient : NSObject @end
DATAACCESS_EXPORT @interface DARunLoopRegistry : NSObject @end
DATAACCESS_EXPORT @interface DAStoreSyncStatusUpdater : NSObject @end
DATAACCESS_EXPORT @interface DATaskManager : NSObject @end
DATAACCESS_EXPORT @interface DATrafficLogger : NSObject @end
DATAACCESS_EXPORT @interface DATransaction : NSObject @end
DATAACCESS_EXPORT @interface DATransactionMonitor : NSObject @end
DATAACCESS_EXPORT @interface DATrustHandler : NSObject @end
DATAACCESS_EXPORT @interface DAUserNotificationInfo : NSObject @end
DATAACCESS_EXPORT @interface DAUserNotificationUtilities : NSObject @end
DATAACCESS_EXPORT @interface DAWaiterWrapper : NSObject @end
DATAACCESS_EXPORT @interface DAiCalendarLogger : NSObject @end
DATAACCESS_EXPORT @interface EventsFolderItemsSyncContext : NSObject @end
DATAACCESS_EXPORT @interface ASAccountActor : DADisableableObject @end
DATAACCESS_EXPORT @interface DADraftMessageRequest : DAMailboxRequest @end
DATAACCESS_EXPORT @interface DAEditPropertyAction : DAAction @end
DATAACCESS_EXPORT @interface DAMailboxDeleteMessageRequest : DAMailboxRequest @end
DATAACCESS_EXPORT @interface DAMailboxFetchMessageRequest : DAMailboxRequest @end
DATAACCESS_EXPORT @interface DAMailboxGetUpdatesRequest : DAMailboxRequest @end
DATAACCESS_EXPORT @interface DAMailboxSetFlagsRequest : DAMailboxRequest @end
DATAACCESS_EXPORT @interface DAMoveAction : DAAction @end
DATAACCESS_EXPORT @interface DAResponse : DAAction @end

#endif
