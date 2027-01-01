/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <WorkflowKit/WorkflowKit.h>

NSString * const WFAllowDeletingLargeAmountsOfDataKey = @"WFAllowDeletingLargeAmountsOfData";
NSString * const WFAllowDeletingWithoutConfirmationKey = @"WFAllowDeletingWithoutConfirmation";
NSString * const WFAllowSharingLargeAmountsOfDataKey = @"WFAllowSharingLargeAmountsOfData";
NSString * const WFChooseFromMenuListItemsKey = @"WFChooseFromMenuListItems";
NSString * const WFCloudKitSyncEnabledKey = @"WFCloudKitSyncEnabled";
NSString * const WFLeakDetectionEnabledKey = @"WFLeakDetectionEnabled";
NSString * const WFRecentDocumentsKey = @"WFRecentDocuments";
NSString * const WFRemoteQuarantineErrorDomain = @"WFRemoteQuarantineErrorDomain";
NSString * const WFScriptingActionEnabledKey = @"WFScriptingActionEnabled";
NSString * const WFShareShortcutEventSharingModeFileKnownContacts = @"FileKnownContacts";
NSString * const WFShareShortcutEventSharingModeFilePublic = @"FilePublic";
NSString * const WFShareShortcutEventSharingModeiCloudLink = @"iCloudLink";
NSString * const WFShortcutPackageFileFileExtension = @"shortcut";
NSString * const WFShortcutsAutomationsMergeEnabledKey = @"WFShortcutsAutomationsMergeEnabled";
NSString * const WFShortcutsPrivateSharingEnabledKey = @"WFShortcutsPrivateSharingEnabled";
NSString * const WFStopShortcutNotification = @"WFStopShortcutNotification";
NSString * const WFSyncUnavailableMessageKey = @"WFSyncUnavailableMessage";
NSString * const WFUserDefaultsCloudKitDevEnvironmentKey = @"WFUserDefaultsCloudKitDevEnvironment";
NSString * const WFUserDefaultsGalleryEnvironmentKey = @"WFUserDefaultsGalleryEnvironment";
NSString * const WFUserDefaultsGalleryOverrideBuildKey = @"WFUserDefaultsGalleryOverrideBuild";
NSString * const WFUserDefaultsGalleryOverrideBuildVersionKey = @"WFUserDefaultsGalleryOverrideBuildVersion";
NSString * const WFUserDefaultsGallerySandboxKey = @"WFUserDefaultsGallerySandbox";
NSString * const WFWorkflowFileType = @"com.apple.shortcut";
NSString * const WFWorkflowReferenceType = @"WFWorkflowReference";

void WFEnsureDaemonIsRunningForSyncIfNeeded(void) {
}

NSURL *WFGallerySharingURLForIdentifier(NSString *identifier) {
    if (identifier == nil || ![identifier isKindOfClass:[NSString class]]) {
        return nil;
    }
    NSString *trimmed = [identifier stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    if (trimmed.length == 0 || [trimmed isEqualToString:@"."] || [trimmed isEqualToString:@".."]) {
        return nil;
    }
    static NSCharacterSet *allowed = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        allowed = [[NSCharacterSet characterSetWithCharactersInString:
            @"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~"] retain];
    });
    NSString *encoded = [trimmed stringByAddingPercentEncodingWithAllowedCharacters:allowed];
    if (encoded == nil || encoded.length == 0) {
        return nil;
    }
    return [NSURL URLWithString:[NSString stringWithFormat:@"https://www.icloud.com/shortcuts/%@", encoded]];
}

void WFPresentInitializationErrorIfNecessary(void) {
}

void WFPresentResumeSyncConfirmationAlertWithUserInterfaceIfNeeded(void) {
}

@implementation WFAction
@synthesize identifier = _identifier;
@synthesize localizedName = _localizedName;

- (void)dealloc {
    [_identifier release];
    [_localizedName release];
    [super dealloc];
}
@end

@implementation WFControlFlowAction
@end

@implementation WFChooseFromMenuAction
@end

@implementation WFActionRegistry
@end

@implementation WFAddShortcutEvent
@end

@implementation WFArrayParameterState
@end

@implementation WFChooseFromMenuArrayParameterState
@end

@implementation WFBundledActionProvider
@end

@implementation WFCloudKitSyncSession
@end

@implementation WFConfiguredTrigger
@end

@implementation WFConfiguredTriggerRecord
@end

@implementation WFDatabase {
    NSRecursiveLock *_transactionLock;
}

- (instancetype)init {
    self = [super init];
    if (self != nil) {
        _transactionLock = [[NSRecursiveLock alloc] init];
    }
    return self;
}

- (NSRecursiveLock *)_darlingTransactionLock {
    return _transactionLock;
}

- (void)dealloc {
    [_transactionLock release];
    [super dealloc];
}
@end

@implementation WFFileStorageUtilities
@end

@implementation WFFilesystemTrigger
@end

@implementation WFGallerySessionManager
@end

@implementation WFHomeManager
@end

@implementation WFInitialization
@end

@implementation WFInterchangeManager
@end

@implementation WFMacHelper
@end

@implementation WFParameterValueRegistry
@end

@implementation WFPropertyListParameterValue
@end

@implementation WFSecuredPreferences
@end

@implementation WFShareShortcutEvent
@end

@implementation WFShortcutExporter
@end

@implementation WFP2PSignedShortcutFileExporter
@end

@implementation WFiCloudShortcutFileExporter
@end

@implementation WFShortcutExtractor
@end

@implementation WFTriggerManager
@end

@implementation WFTriggerMetricsEmitter
@end

@implementation WFVariableString
@end

@implementation WFWorkflow
@synthesize name = _name;

- (void)dealloc {
    [_name release];
    [super dealloc];
}
@end

@implementation WFWorkflowControllerState
@end

@implementation WFWorkflowCreationOptions
@end

@implementation WFWorkflowFile
@end

@implementation WFWorkflowFileDescriptor
@end

@implementation WFWorkflowPrepareForSharingOptions
@end

@implementation WFWorkflowRecord
@end

@implementation WFWorkflowReference
@synthesize identifier = _identifier;
@synthesize name = _name;

- (void)dealloc {
    [_identifier release];
    [_name release];
    [super dealloc];
}
@end
