/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef WORKFLOWKIT_H
#define WORKFLOWKIT_H

#import <Foundation/Foundation.h>

#ifndef WORKFLOWKIT_EXPORT
#define WORKFLOWKIT_EXPORT __attribute__((visibility("default")))
#endif

NS_ASSUME_NONNULL_BEGIN

typedef NSString * WFContentCategory NS_TYPED_EXTENSIBLE_ENUM;

WORKFLOWKIT_EXPORT extern NSString * const WFAllowDeletingLargeAmountsOfDataKey;
WORKFLOWKIT_EXPORT extern NSString * const WFAllowDeletingWithoutConfirmationKey;
WORKFLOWKIT_EXPORT extern NSString * const WFAllowSharingLargeAmountsOfDataKey;
WORKFLOWKIT_EXPORT extern NSString * const WFChooseFromMenuListItemsKey;
WORKFLOWKIT_EXPORT extern NSString * const WFCloudKitSyncEnabledKey;
WORKFLOWKIT_EXPORT extern NSString * const WFLeakDetectionEnabledKey;
WORKFLOWKIT_EXPORT extern NSString * const WFRecentDocumentsKey;
WORKFLOWKIT_EXPORT extern NSString * const WFRemoteQuarantineErrorDomain;
WORKFLOWKIT_EXPORT extern NSString * const WFScriptingActionEnabledKey;
WORKFLOWKIT_EXPORT extern NSString * const WFShareShortcutEventSharingModeFileKnownContacts;
WORKFLOWKIT_EXPORT extern NSString * const WFShareShortcutEventSharingModeFilePublic;
WORKFLOWKIT_EXPORT extern NSString * const WFShareShortcutEventSharingModeiCloudLink;
WORKFLOWKIT_EXPORT extern NSString * const WFShortcutPackageFileFileExtension;
WORKFLOWKIT_EXPORT extern NSString * const WFShortcutsAutomationsMergeEnabledKey;
WORKFLOWKIT_EXPORT extern NSString * const WFShortcutsPrivateSharingEnabledKey;
WORKFLOWKIT_EXPORT extern NSString * const WFStopShortcutNotification;
WORKFLOWKIT_EXPORT extern NSString * const WFSyncUnavailableMessageKey;
WORKFLOWKIT_EXPORT extern NSString * const WFUserDefaultsCloudKitDevEnvironmentKey;
WORKFLOWKIT_EXPORT extern NSString * const WFUserDefaultsGalleryEnvironmentKey;
WORKFLOWKIT_EXPORT extern NSString * const WFUserDefaultsGalleryOverrideBuildKey;
WORKFLOWKIT_EXPORT extern NSString * const WFUserDefaultsGalleryOverrideBuildVersionKey;
WORKFLOWKIT_EXPORT extern NSString * const WFUserDefaultsGallerySandboxKey;
WORKFLOWKIT_EXPORT extern NSString * const WFWorkflowFileType;
WORKFLOWKIT_EXPORT extern NSString * const WFWorkflowReferenceType;

WORKFLOWKIT_EXPORT void WFEnsureDaemonIsRunningForSyncIfNeeded(void);
WORKFLOWKIT_EXPORT NSURL * _Nullable WFGallerySharingURLForIdentifier(NSString * _Nullable identifier);
/* GUESS: exact parameter signatures unknown; safe no-op entry points. */
WORKFLOWKIT_EXPORT void WFPresentInitializationErrorIfNecessary(void);
WORKFLOWKIT_EXPORT void WFPresentResumeSyncConfirmationAlertWithUserInterfaceIfNeeded(void);

WORKFLOWKIT_EXPORT @interface WFAction : NSObject
@property (nonatomic, copy, nullable) NSString *identifier;
@property (nonatomic, copy, nullable) NSString *localizedName;
@end

WORKFLOWKIT_EXPORT @interface WFControlFlowAction : WFAction
@end

WORKFLOWKIT_EXPORT @interface WFChooseFromMenuAction : WFControlFlowAction
@end

WORKFLOWKIT_EXPORT @interface WFActionRegistry : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFAddShortcutEvent : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFArrayParameterState : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFChooseFromMenuArrayParameterState : WFArrayParameterState
@end

WORKFLOWKIT_EXPORT @interface WFBundledActionProvider : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFCloudKitSyncSession : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFConfiguredTrigger : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFConfiguredTriggerRecord : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFDatabase : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFFileStorageUtilities : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFFilesystemTrigger : WFConfiguredTrigger
@end

WORKFLOWKIT_EXPORT @interface WFGallerySessionManager : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFHomeManager : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFInitialization : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFInterchangeManager : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFMacHelper : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFParameterValueRegistry : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFPropertyListParameterValue : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFSecuredPreferences : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFShareShortcutEvent : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFShortcutExporter : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFP2PSignedShortcutFileExporter : WFShortcutExporter
@end

WORKFLOWKIT_EXPORT @interface WFiCloudShortcutFileExporter : WFShortcutExporter
@end

WORKFLOWKIT_EXPORT @interface WFShortcutExtractor : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFTriggerManager : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFTriggerMetricsEmitter : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFVariableString : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFWorkflow : NSObject
@property (nonatomic, copy, nullable) NSString *name;
@end

WORKFLOWKIT_EXPORT @interface WFWorkflowControllerState : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFWorkflowCreationOptions : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFWorkflowFile : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFWorkflowFileDescriptor : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFWorkflowPrepareForSharingOptions : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFWorkflowRecord : NSObject
@end

WORKFLOWKIT_EXPORT @interface WFWorkflowReference : NSObject
@property (nonatomic, copy, nullable) NSString *identifier;
@property (nonatomic, copy, nullable) NSString *name;
@end

NS_ASSUME_NONNULL_END

#endif /* WORKFLOWKIT_H */
