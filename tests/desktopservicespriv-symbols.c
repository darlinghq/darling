// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// A program that imports these names must be able to load: DesktopServicesPriv.framework exports every symbol
// and class below. Generated from the SDK stub library; the functions are presence stubs and are not called.
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static const char *const symbols[] = {
    "CopyNodeRef", "DSArchiveServiceErrorDomain", "DSArchiveServiceStreamingXPCInterface",
    "DSArchiveServiceXPCInterface", "DSDebugBreak_", "DSDebugStateString",
    "DSMoveAsideSyncedDocumentsAndDesktopToHome", "DSMoveSyncDirectoriesToHome",
    "DSMoveSyncedHomeSubDirectoriesBackToSyncRoot", "DSPopDebugStateString",
    "DSPropertyTypeToPropertyReferenceDataType", "DSPushDebugStateString",
    "DSRemoveSharedSpotlightAttributesForINode", "DSSetDefaultPermissionOnHomeSubdirectories",
    "DSSetSuppressMainThreadOpenPropertyStoreAssert", "DSSizeICloudCopyMergeStatistics",
    "DS_CStringICloudFaultName", "DS_CopyFaultDictionary", "DS_CopyICloudMergeDirectories",
    "DS_CreateFaultFile", "DS_DateIsBusyFolderDate", "DS_DeleteItem", "DS_DeleteItemDeep",
    "DS_DeleteItemsDeep", "DS_FaultFileNameForFile", "DS_IsICloudFaultFile", "DS_IsICloudFaultName",
    "DS_Unit_Test", "DS_Unit_Tests", "DeleteNode", "DisposeNode", "DisposeNodeIterator",
    "DisposeVolumeIterator", "FinderPreflightFPOperation", "FlushCatalogs", "GetAEDescAsNode", "GetBootNode",
    "GetFSRefAsNode", "GetNodeAsAEDesc", "GetNodeAsFSRef", "GetNodeAsPathName", "GetNodeAsURL",
    "GetNodeDataAsClipping", "GetNodeDataAsURL", "GetNodeParent", "GetNodePropertyAsInt16",
    "GetNodePropertyAsInt32", "GetNodePropertyAsInt64", "GetNodePropertyAsOSType", "GetNodePropertyAsPoint",
    "GetPathNameAsNode", "GetRootNode", "GetURLAsNode", "GetVolumeNode", "NewVolumeIterator",
    "NodeAbortResumableCopy", "NodeAddNewTagsToSidebar", "NodeAddServerToSidebar", "NodeAliasSetTarget",
    "NodeAsFSRef", "NodeAssertFired", "NodeCancelOperation", "NodeCancelQuery", "NodeContextClose",
    "NodeContextFlush", "NodeContextOpen", "NodeCopyAMPDevice", "NodeCopyAMPDeviceCollection",
    "NodeCopyAliasHandle", "NodeCopyAsPathName", "NodeCopyAsURL", "NodeCopyBRContainer",
    "NodeCopyBRLibrariesContainer", "NodeCopyBookmarkData", "NodeCopyChildFromName", "NodeCopyClippingData",
    "NodeCopyDataSeparatedICloudFPProviderDomain", "NodeCopyDecorationLabels", "NodeCopyEnumeratorError",
    "NodeCopyFPItem", "NodeCopyFPProviderDomain", "NodeCopyFromAlias", "NodeCopyFromBookmarkData",
    "NodeCopyFromPathName", "NodeCopyFromURL", "NodeCopyICloudFPProviderDomain", "NodeCopyLocationData",
    "NodeCopyMDAttribute", "NodeCopyMDAttributeForHit", "NodeCopyMDAttributes", "NodeCopyMDAttributesAsArray",
    "NodeCopyMDItemRef", "NodeCopyMDQueryRef", "NodeCopyMergeRecord", "NodeCopyMergeRecordForOperationRecord",
    "NodeCopyNodeFromVirtualURLString", "NodeCopyNodeRef", "NodeCopyOriginalPath", "NodeCopyParentNode",
    "NodeCopyPathName", "NodeCopyPermissionInfo", "NodeCopyPhysicalParentNode",
    "NodeCopyPropertiesAsCFStrings", "NodeCopyPropertiesAsInt32s", "NodeCopyPropertyAsCFArray",
    "NodeCopyPropertyAsCFDictionary", "NodeCopyPropertyAsCFSecurity", "NodeCopyPropertyAsCFString",
    "NodeCopyPropertyAsNSObject", "NodeCopyPropertyForNodesAsCFStrings",
    "NodeCopyProviderDomainRootNodeForNode", "NodeCopyReplicaNodes", "NodeCopyRequest",
    "NodeCopyResumableCopySourcePath", "NodeCopySFNodeRef", "NodeCopySpecialFolder",
    "NodeCopyTagNodeWithName", "NodeCopyTagsAndAttributes", "NodeCopyUserOrGroupIDToName",
    "NodeCopyUserOrGroupUUIDToName", "NodeCopyVirtualNodeFromURL", "NodeCopyVirtualNodeFromURLWithOptions",
    "NodeCopyVirtualURLStringForNode", "NodeCopyVolume", "NodeCreateNewAlias", "NodeCreateNewClipping",
    "NodeCreateNewFile", "NodeCreateNewFolder", "NodeCreateNewLocation", "NodeCreateNewNodeQuery",
    "NodeCreateNewQueryNode", "NodeCreateNewReplicaNode", "NodeCreateNewRequest",
    "NodeCreateNewVirtualChildAtIndex", "NodeCreateNewVirtualChildAtIndexWithProperties",
    "NodeCreateNewVirtualNode", "NodeCreateNewVirtualQueryNode", "NodeCreateSemanticNodeQuery",
    "NodeCreateTagNameCollationKey", "NodeDSCreateOperation", "NodeDSCreateOperation_v2",
    "NodeDiagnosticLogging", "NodeDisconnectShare", "NodeDispatchEvent", "NodeDisposeEventQueue",
    "NodeDisposeIterator", "NodeDisposeNodeQueryRef", "NodeDisposeNodeRef", "NodeDisposeNotifier",
    "NodeDisposeOperation", "NodeDisposeRequest", "NodeEventBlockUntilNextEventNew",
    "NodeEventCopyFSPermissionInfo", "NodeEventCopyHandlerDebugString", "NodeEventCopyNode",
    "NodeEventCopyRegistrationParent", "NodeEventCopyResolvedParent", "NodeEventDisposeEventQueue",
    "NodeEventGetBookmarkData", "NodeEventGetChild", "NodeEventGetClippingData", "NodeEventGetContextInfo",
    "NodeEventGetKind", "NodeEventGetLocationData", "NodeEventGetMDAttributeValues", "NodeEventGetModifiers",
    "NodeEventGetMonitor", "NodeEventGetNextEvent", "NodeEventGetOperationIterator", "NodeEventGetParent",
    "NodeEventGetProperty", "NodeEventGetStatus", "NodeEventGetString", "NodeEventGetSuboperation",
    "NodeEventNewEventQueue", "NodeEventPostReply", "NodeEventSendPropertyChangedEvent", "NodeFindFolder",
    "NodeFindVirtualChild", "NodeFollowAlias", "NodeGetDisplayAttributes", "NodeGetEndpoint",
    "NodeGetFIProviderDomain", "NodeGetMediaTypes", "NodeGetNameSyntaxHint", "NodeGetOriginal",
    "NodeGetPermissions", "NodeGetPropertiesAsCFAbsoluteTimes", "NodeGetPropertyAsBool",
    "NodeGetPropertyAsCFAbsoluteTime", "NodeGetPropertyAsData", "NodeGetPropertyAsIconRef",
    "NodeGetPropertyAsInt16", "NodeGetPropertyAsInt32", "NodeGetPropertyAsInt64", "NodeGetPropertyAsOSType",
    "NodeGetPropertyForNodesAsCFAbsoluteTimes", "NodeGetPropertyForNodesAsInt32s", "NodeGetStatus",
    "NodeGetVRefNum", "NodeHasCustomIcon", "NodeInlineProgressCancel", "NodeIs", "NodeIsAlias",
    "NodeIsApplication", "NodeIsClipping", "NodeIsComputer", "NodeIsContainer",
    "NodeIsDiagnosticLoggingEnabled", "NodeIsDiagnosticLoggingSupported", "NodeIsFontFile",
    "NodeIsFullyFormed", "NodeIsLocation", "NodeIsOnReadOnlySystemVolume", "NodeIsOnSSD", "NodeIsPackage",
    "NodeIsQuery", "NodeIsQueryHit", "NodeIsQueryHitsContainer", "NodeIsSavedQuery", "NodeIsSymLink",
    "NodeIsVirtual", "NodeIsVisible", "NodeIsVolume", "NodeIsiDisk", "NodeIteratorFirst",
    "NodeIteratorFullyPopulated", "NodeIteratorNext", "NodeIteratorSize", "NodeMapNameToUserOrGroupID",
    "NodeMapNameToUserOrGroupIDNew", "NodeMapNameToUserOrGroupUUID", "NodeNewChangeHandlerOnQueue",
    "NodeNewChangeNotifierOnQueue", "NodeNewEventQueue", "NodeNewEventQueueWithTickleBlock",
    "NodeNewIterator", "NodeNewPropertyList", "NodeNewTagNodeWithName", "NodeOnSamePhysicalDevice",
    "NodeOpenScreenShare", "NodeOpenServer", "NodeOperateWithAuthorizationData", "NodeOperationIsPaused",
    "NodePauseOperation", "NodePropertyListCopyAsCFArray", "NodePropertyListCopyAsCFData",
    "NodePropertyListCopyAsCFNumber", "NodePropertyListCopyAsCFString", "NodePropertyListCreateCopy",
    "NodePropertyListGetAsBool", "NodePropertyListGetAsBoolean", "NodePropertyListGetAsByte",
    "NodePropertyListGetAsCFAbsoluteTime", "NodePropertyListGetAsData", "NodePropertyListGetAsIconRef",
    "NodePropertyListGetAsInt16", "NodePropertyListGetAsInt32", "NodePropertyListGetAsInt64",
    "NodePropertyListGetAsOSType", "NodePropertyListGetAsString", "NodePropertyListRelease",
    "NodePropertyListRemoveValue", "NodePropertyListRetain", "NodePropertyListSetAsBool",
    "NodePropertyListSetAsBoolean", "NodePropertyListSetAsByte", "NodePropertyListSetAsCFAbsoluteTime",
    "NodePropertyListSetAsCFArray", "NodePropertyListSetAsCFData", "NodePropertyListSetAsCFNumber",
    "NodePropertyListSetAsCFString", "NodePropertyListSetAsData", "NodePropertyListSetAsIconRef",
    "NodePropertyListSetAsInt16", "NodePropertyListSetAsInt32", "NodePropertyListSetAsInt64",
    "NodePropertyListSetAsOSType", "NodePropertyListSetAsString", "NodeQueryGetComparator",
    "NodeQueryGetQueryString", "NodeQueryGetScopeDirectories", "NodeQueryGetScopeOptions",
    "NodeQueryGetSortContext", "NodeQueryGetSortingAttrs", "NodeRegisterChangeNotification",
    "NodeRemoveServerFromSidebar", "NodeRemoveTrashItemsOlderThanDate", "NodeRemoveVirtualNode",
    "NodeRequestGetTask", "NodeRequestPermissionsOperation", "NodeRequestSuboperationWithStringAndNode",
    "NodeRequestSuboperationWithStringAndURL", "NodeRequestTagStampingOperation", "NodeResolveReplicaNode",
    "NodeRestartObserving", "NodeResumeOperation", "NodeSetAliasTarget", "NodeSetNewQuery",
    "NodeSetPermissionInfo", "NodeSetPropertyAsBool", "NodeSetPropertyAsCFAbsoluteTime",
    "NodeSetPropertyAsCFArray", "NodeSetPropertyAsCFString", "NodeSetPropertyAsData",
    "NodeSetPropertyAsIconRef", "NodeSetPropertyAsInt16", "NodeSetPropertyAsInt32", "NodeSetPropertyAsInt64",
    "NodeSetPropertyAsNSObject", "NodeSetPropertyAsOSType", "NodeSetTagsAndAttributes",
    "NodeSetVirtualChildIndex", "NodeSetVirtualNodeIndex", "NodeSetVirtualQuery",
    "NodeStartPopulationIfNeeded", "NodeSync", "NodeSynchronize", "NodeTagNameCompare", "NodeTaskCancel",
    "NodeTaskGetNode", "NodeTaskGetProperty", "NodeTaskGetStatus", "NodeTaskGetType",
    "NodeUnregisterChangeNotification", "NodeUserIsOwner", "NodeValidate", "NodeVirtualChildLocked",
    "NodeVolumeEject", "NodeVolumeUnmount", "NodesOnSameVolume", "RemoveNodePropertyValue",
    "SetNetworkBrowserMode", "SetNodePropertyAsIconRef", "SetNodePropertyAsInt32", "SetNodePropertyAsOSType",
    "VolumeCopyTrashPath", "VolumeCopyVolumeGroupIdentifier", "VolumeEject", "VolumeGetRole",
    "VolumeHasNoVolumeSizes", "VolumeIs", "VolumeIsEjectable", "VolumeIsLocal", "VolumeIsReadOnly",
    "VolumeIsUnmountable", "VolumeIteratorFirst", "VolumeIteratorNext", "VolumeSupportsACLs", "VolumeUnmount",
    "_CopyCommentForName", "_CopyDateAddedForName", "_CopyPropertyStoreWithURL", "_CreatePropertyStoreAtURL",
    "_DS_CFURLGetPropertyForKey", "_DS_CFURLSetPropertyForKey", "_DS_testBackupAppendBit",
    "_DS_testBackupImmutableBit", "_DesktopServicesAPIVersion", "_DesktopServicesErrorName",
    "_EnumerateProperties", "_NodeApplyPermissionsRecursively", "_NodeClearDSStoreMappings",
    "_NodeContextOpenExtended", "_NodeContextSetOptions", "_NodeCopyAttributesValues",
    "_NodeCopyPerfDataForPath", "_NodeCopyTagDictionariesFromTagNames",
    "_NodeCopyTagNamesFromTagDictionaries", "_NodeCopyValuesForSortRecordArray",
    "_NodeCreateNewVirtualQueryNode", "_NodeCreateNewVirtualQueryNodePlus", "_NodeDSFeatures",
    "_NodeDisableQueryResults", "_NodeEnableQueryResults", "_NodeGetCustomNode", "_NodeGetSpatialDataBulk",
    "_NodeGetUnbadgedIconRef", "_NodeIconIsFetched", "_NodeMTMMigrate", "_NodeMapDSStore", "_NodeMarkAsUsed",
    "_NodeOperation", "_NodeOperationV2", "_NodeOperationV3", "_NodeOperationV4", "_NodeOperationV5",
    "_NodeResetTagList", "_NodeSetCustomNode", "_NodeSetCustomNodesCallBacks", "_NodeSetDSFeatures",
    "_NodeSetInstantOffCallback", "_NodeSetMetaDataForBackup", "_NodeSetNumberOfUnpinnedTagsDisplayed",
    "_NodeSetPopulationPrefs", "_NodeSetSpatialDataBulk", "_NodeSetSpatialDataBulkWithOptions",
    "_NodeSetTagDatabase", "_NodeSetVirtualQueryPlus", "_NodeSizing", "_NodeSizingV2",
    "_NodeUseModDateAsDefaultOpenDate", "_NodeVerifyCopyChecksum", "_ReleasePropertyStore",
    "_SetPropertyListForName", "kFIOperationErrorNodeKey", "kFSItemsCompletedProgressKey",
    "kFSItemsTotalProgressKey", "kFinderTagColorKey", "kFinderTagIsPinnedKey", "kFinderTagIsVisibleKey",
    "kFinderTagNameKey", "kNodeAttributesArrayKey", "kNodeDownloadCompletedSizeKey",
    "kNodeDownloadProgressPercentageDoneKey", "kNodeDownloadProgressTotalSizeKey",
    "kNodeInlineProgressAirdropOperation", "kNodeInlineProgressCancellableKey",
    "kNodeInlineProgressCompletedSizeKey", "kNodeInlineProgressCopyOperation", "kNodeInlineProgressImageKey",
    "kNodeInlineProgressOperationTypeKey", "kNodeInlineProgressPausableKey",
    "kNodeInlineProgressPercentageDoneKey", "kNodeInlineProgressStateKey",
    "kNodeInlineProgressSubOperationTypeKey", "kNodeInlineProgressTimeEstimateKey",
    "kNodeInlineProgressTotalSizeKey", "kNodeInlineProgressUbiquityDownloadSubOperation",
    "kNodeInlineProgressUbiquityOperation", "kNodeInlineProgressUbiquityUploadSubOperation",
    "kNodeInlineProgressUserDownloadKey", "kNodeUploadCompletedSizeKey",
    "kNodeUploadProgressPercentageDoneKey", "kNodeUploadProgressTotalSizeKey", "kOperationStageProgressKey",
    NULL
};

static const char *const classes[] = {
    "DSArchiveService", "DSArchivedItemDescriptor", "FIAllTagsNode", "FIAnalytics", "FIAnalyticsRecord",
    "FIArchiveOperation", "FIChildrenIterator", "FICompoundNode", "FICopyOperation", "FICustomNode",
    "FIDSNode", "FIDeleteOperation", "FIFolderSize", "FIMoveOperation", "FIMutableNodePropertyList",
    "FINewFolderOperation", "FINode", "FINodeIteratorWithExtraChildren", "FINodeObserver",
    "FINodePropertyList", "FIOperation", "FIOperationError", "FIOperationRecord", "FIOperationReply",
    "FIProviderDomain", "FIProxyNode", "FIRenameOperation", "FIUnarchiveOperation",
    NULL
};

int main(void)
{
    void *library = dlopen("/System/Library/PrivateFrameworks/DesktopServicesPriv.framework/DesktopServicesPriv", RTLD_NOW);
    int failures = 0;

    if (!library) {
        fprintf(stderr, "FAIL: %s\n", dlerror());
        return 1;
    }
    for (size_t i = 0; symbols[i]; i++) {
        if (!dlsym(library, symbols[i])) {
            fprintf(stderr, "FAIL: %s is not exported\n", symbols[i]);
            failures++;
        }
    }
    for (size_t i = 0; classes[i]; i++) {
        char name[256];

        snprintf(name, sizeof(name), "OBJC_CLASS_$_%s", classes[i]);
        if (!dlsym(library, name)) {
            fprintf(stderr, "FAIL: class %s is not exported\n", classes[i]);
            failures++;
        }
    }
    if (failures) {
        return 1;
    }
    puts("PASS");
    return 0;
}
