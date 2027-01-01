project(CloudKit)

remove_sdk_framework(CloudKit)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "867.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CloudKit
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/CloudKit"
)

# Separate slices: the Swift object exists for the 64-bit ones only.
add_separated_framework(CloudKit
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/CloudKit.m
        src/CKErrorConstants.m
        src/CKFlowControl.m
        src/CKRecordZoneID.m
        src/CKRepairAssetsOperation.m
        src/CKRepairAssetsOperationInfo.m
        src/CKDPRecordFieldValueEncryptedValue.m
        src/CKUserNotificationUtilities.m
        src/CKUploadRequestPersistentStore.m
        src/CKMarkAssetBrokenOperation.m
        src/CKMarkAssetBrokenOperationInfo.m
        src/CKLogFacilityWrapper.m
        src/CKModifyRecordZonesOperation.m
        src/CKModifyRecordZonesOperationInfo.m
        src/CKDiscoverAllContactsOperation.m
        src/CKContainerSetupInfo.m
        src/CKContainerOptions.m
        src/CKAccountInfo.m
        src/CKContainerXPCProxy.m
        src/CKContainer.m
        src/CKSyncEngineBatch.m
        src/CKArchiveRecordsOperation.m
        src/CKArchiveRecordsOperationInfo.m
        src/CKQuery.m
        src/CKNotificationListener.m
        src/CKSubscriptionInfo.m
        src/CKRepairZonePCSOperationInfo.m
        src/CKRepairZonePCSOperation.m
        src/CKDPRecordReference.m
        src/CKException.m
        src/CKSQLitePool.m
        src/CKAutoBugCaptureMetadata.m
        src/CKDCancelToken.m
        src/CKFetchRecordZonesOperation.m
        src/CKFetchRecordZonesOperationInfo.m
        src/CKScheduler.m
        src/CKDiscoverAllUserIdentitiesOperation.m
        src/CKZonePCSDiagnosticInformation.m
        src/CKPCSDiagnosticInformation.m
        src/CKFetchShareMetadataOperation.m
        src/CKFetchShareMetadataOperationInfo.m
        src/CKSyncingClientInfo.m
        src/CKSyncRequestOperation.m
        src/CKModifyWebSharingOperation.m
        src/CKModifyWebSharingOperationInfo.m
        src/CKContainerID.m
        src/CKLegacyPredicateValidator.m
        src/CKSQLite.m
        src/CKSQLiteError.m
        src/CKAccountOverrideInfo.m
        src/CKUserIdentity.m
        src/CKSyncEngine.m
        src/CKFetchDatabaseChangesOperation.m
        src/CKFetchDatabaseChangesOperationInfo.m
        src/CKFetchDatabaseChangesOperationResult.m
        src/CKOperationFlowControlInfo.m
        src/CKOperationFlowControlManager.m
        src/CKPackageDB.m
        src/CKPackageSection.m
        src/CKDPRecordZoneIdentifier.m
        src/CKApplicationPermissionGroup.m
        src/CKUploadRequestManager.m
        src/CKUploadRequestManagerInternals.m
        src/CKUploadRequestManagerResponseActionThrottlerMetadata.m
        src/CKUploadRequestManagerResponseActionThrottler.m
        src/CKMarkNotificationsReadOperation.m
        src/CKMarkNotificationsReadOperationInfo.m
        src/CKFetchArchivedRecordsOperation.m
        src/CKFetchArchivedRecordsOptions.m
        src/CKFetchArchivedRecordsOperationInfo.m
        src/CKDPStreamingAssetFooter.m
        src/CKRecordValue.m
        src/CKMergeableDelta.m
        src/CKMergeableRecordValue.m
        src/CKRecordValueStore.m
        src/CKEncryptedRecordValueStore.m
        src/CKRecord.m
        src/CKContactsSupport.m
        src/CKFileOpenInfo.m
        src/CKFileOpenResult.m
        src/CKFileMetadata.m
        src/CKAssetTransferOptions.m
        src/CKAssetReuploadExpectedProperties.m
        src/CKAssetCopyInfo.m
        src/CKAssetRereferenceInfo.m
        src/CKAssetReference.m
        src/CKAsset.m
        src/CKSchedulerActivity.m
        src/CKDiscretionaryOptions.m
        src/CKDPRecordIdentifier.m
        src/CKUserIdentityLookupInfo.m
        src/CKDeviceToDeviceShareInvitationToken.m
        src/CKShare.m
        src/CKAllowedSharingOptions.m
        src/CKSystemSharingUIObserver.m
        src/CKBehaviorOptions.m
        src/CKPlaceholderOperation.m
        src/CKOperation.m
        src/CKOperationConfiguration.m
        src/CKOperationInfo.m
        src/CKOperationResult.m
        src/CKOperationMMCSRequestOptions.m
        src/CKDatabaseOperation.m
        src/CKDatabaseOperationInfo.m
        src/CKObjCClass.m
        src/CKAssetRepairScheduler.m
        src/CKRequestAssetOperation.m
        src/CKQueryOperation.m
        src/CKQueryOperationInfo.m
        src/CKQueryOperationResult.m
        src/CKQueryCursor.m
        src/CKUploadRequestManagerStateMachine.m
        src/CKShareParticipant.m
        src/CKDiscoveredUserInfo.m
        src/CKRecordGraphNode.m
        src/CKRecordGraph.m
        src/CKFetchNotificationChangesOperation.m
        src/CKFetchNotificationChangesOperationInfo.m
        src/CKFetchNotificationChangesOperationResult.m
        src/CKFetchWebAuthTokenOperation.m
        src/CKFetchWebAuthTokenOperationResult.m
        src/CKFetchWebAuthTokenOperationInfo.m
        src/CKFetchRecordVersionsOperation.m
        src/CKFetchRecordVersionsOperationInfo.m
        src/CKInitiateParticipantVettingOperation.m
        src/CKInitiateParticipantVettingOperationInfo.m
        src/CKStreamingAssetAppendContext.m
        src/CKDPDate.m
        src/CKAggregateZonePCSOperation.m
        src/CKAggregateZonePCSOperationInfo.m
        src/CKMetric.m
        src/CKOperationMetrics.m
        src/CKPackageItem.m
        src/CKFetchRecordChangesOperation.m
        src/CKFetchRecordChangesOperationResult.m
        src/CKNotificationID.m
        src/CKNotification.m
        src/CKQueryNotification.m
        src/CKRecordZoneNotification.m
        src/CKDatabaseNotification.m
        src/CKDatabase.m
        src/CKAcceptSharesOperation.m
        src/CKAcceptSharesOperationInfo.m
        src/CKReference.m
        src/CKFetchShareParticipantKeyOperation.m
        src/CKFetchShareParticipantKeyOperationInfo.m
        src/CKAPSMachServiceConnectionKey.m
        src/CKAPSMachServiceConnectionDelegate.m
        src/CKOperationGroup.m
        src/CKOperationGroupSystemImposedInfoConfiguration.m
        src/CKOperationGroupSystemImposedInfo.m
        src/CKPublicKey.m
        src/CKDPLocationCoordinate.m
        src/CKDPIdentifier.m
        src/CKSyncEngineFetchChangesOperation.m
        src/CKEncryptedData.m
        src/CKEncryptedString.m
        src/CKEncryptedLongLong.m
        src/CKEncryptedDouble.m
        src/CKEncryptedDate.m
        src/CKEncryptedReference.m
        src/CKEncryptedLocation.m
        src/CKEncryptedStringArray.m
        src/CKEncryptedDoubleArray.m
        src/CKEncryptedLongLongArray.m
        src/CKEncryptedDateArray.m
        src/CKEncryptedLocationArray.m
        src/CKEncryptedEmptyArray.m
        src/CKSQLiteStatementEnumerator.m
        src/CKSyncEngineModifyRecordBatchesOperation.m
        src/CKObjCProperty.m
        src/CKQuerySubscription.m
        src/CKRecordZoneSubscription.m
        src/CKDatabaseSubscription.m
        src/CKSubscription.m
        src/CKNotificationInfo.m
        src/CKModifySubscriptionsOperation.m
        src/CKModifySubscriptionsOperationInfo.m
        src/CKFetchRecordZoneChangesOperation.m
        src/CKFetchRecordZoneChangesOptions.m
        src/CKFetchRecordZoneChangesConfiguration.m
        src/CKFetchRecordZoneChangesOperationInfo.m
        src/CKModifyRecordsOperation.m
        src/CKModifyRecordsOperationInfo.m
        src/CKRecordModificationsOperations.m
        src/CKAssetDownloadPreauthorization.m
        src/CKSignatureGenerator.m
        src/CKSQLiteStatement.m
        src/CKAssetRepairOperationUtilities.m
        src/CKUploadRequestConfiguration.m
        src/CKPublishAssetsOperation.m
        src/CKPublishAssetsOperationInfo.m
        src/CKCompleteParticipantVettingOperation.m
        src/CKCompleteParticipantVettingOperationInfo.m
        src/CKFetchSubscriptionsOperation.m
        src/CKFetchSubscriptionsOperationInfo.m
        src/CKLocationSortDescriptor.m
        src/CKFetchRecordsAssetInfo.m
        src/CKFetchRecordsOperation.m
        src/CKFetchRecordsOperationInfo.m
        src/CKPredicateValidatorInstance.m
        src/CKRecursivePredicateValidator.m
        src/CKAnyPredicateValidator.m
        src/CKAllPredicateValidator.m
        src/CKCompoundTypePredicateValidator.m
        src/CKTruePredicateValidator.m
        src/CKCompoundSubpredicateValidator.m
        src/CKFlipFlopPredicateValidator.m
        src/CKComparisonPredicateValidator.m
        src/CKComparisonOperatorValidator.m
        src/CKComparisonModifierValidator.m
        src/CKComparisonOptionsValidator.m
        src/CKConstantValueExpressionValidator.m
        src/CKKeyPathExpressionValidator.m
        src/CKAggregateExpressionValidator.m
        src/CKFunctionExpressionValidator.m
        src/CKEvaluatedObjectExpressionValidator.m
        src/CKKindOfClassValidator.m
        src/CKKindOfCollectionClassValidator.m
        src/CKStringValueValidator.m
        src/CKCustomBlockValidator.m
        src/CKTrueValidator.m
        src/CKNilValidator.m
        src/CKDeclarativePredicateValidator.m
        src/CKRequestInfo.m
        src/CKBlockingAsyncQueue.m
        src/CKCodeFunctionInvokeOperation.m
        src/CKCodeFunctionInvokeOperationInfo.m
        src/CKModifyRecordAccessOperation.m
        src/CKModifyRecordAccessOperationInfo.m
        src/CKShareMetadata.m
        src/CKDiscoverUserInfosOperation.m
        src/CKPackageDBDelegate.m
        src/CKPackage.m
        src/CKArchivedAnchoredPackage.m
        src/CKObjCType.m
        src/CKModifyBadgeOperation.m
        src/CKModifyBadgeOperationInfo.m
        src/CKUploadRequestMetadata.m
        src/CKAssetUploadRequestMetadata.m
        src/CKPackageUploadRequestMetadata.m
        src/CKPredicateValidator.m
        src/CKPrettyError.m
        src/CKInternalError.m
        src/CKSyncEngineMetadata.m
        src/CKSyncEngineRecordModification.m
        src/CKRecordID.m
        src/CKRecordZone.m
        src/CKStreamingAsset.m
        src/CKFetchShareParticipantsOperation.m
        src/CKFetchShareParticipantsOperationInfo.m
        src/CKFetchUserQuotaOperation.m
        src/CKFetchUserQuotaOperationResult.m
        src/CKFetchWhitelistedBundleIDsOperation.m
        src/CKFetchWhitelistedBundleIDsOperationResult.m
        src/CKServerChangeToken.m
        src/CKEventMetric.m
        src/CKEventOperationInfo.m
        src/CKEventOperationGroupInfo.m
        src/CKEventMetricInfo.m
        src/CKOperationCallbackManager.m
        src/CKObject.m
        src/CKDiscoverUserIdentitiesOperation.m
        src/CKDiscoverUserIdentitiesOperationInfo.m
        src/CKStubClasses.m
        src/NSExpression+CloudKit.m

    DEPENDENCIES
        system
        objc
        Foundation
        CoreLocation
)

# The implementations are written for ARC (no retain/release/dealloc anywhere in the target).
target_compile_options(CloudKit_obj PRIVATE -fobjc-arc)

# The Swift methods that macOS has in CloudKit.framework itself. Their sources are not the overlay's, whose Swift module
# has the same name, so the object is built under another name to keep the two module files apart. It is linked into
# libswiftCloudKit all the same: images made for macOS 13 and later look for these symbols in CloudKit, older ones in
# libswiftCloudKit (the SDK's $ld$previous entries), and CloudKit re-exports that library. Without the overlay the
# object goes into the framework.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
    set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
    # CloudKit's headers import CoreLocation, so when its overlay is built the object autolinks libswiftCoreLocation:
    # compiled after it, so that it always does, and linked after it.
    set(cloudkit_swift_modules Foundation)
    if (TARGET swiftCoreLocation)
        list(APPEND cloudkit_swift_modules CoreLocation)
    endif()
    set(cloudkit_swift_flags -enable-library-evolution -module-name CloudKit -import-underlying-module)
    set(cloudkit_has_transferable FALSE)
    if (TARGET swiftCoreTransferable AND TARGET swiftUniformTypeIdentifiers AND COMPONENT_dev_gui_stubs_common AND NOT "fw-UniformTypeIdentifiers" IN_LIST DARLING_SKIP_UNITS)
        set(cloudkit_has_transferable TRUE)
        list(APPEND cloudkit_swift_modules CoreTransferable UniformTypeIdentifiers)
        list(APPEND cloudkit_swift_flags -DDARLING_CLOUDKIT_TRANSFERABLE)
    endif()
    add_darling_swift_object(CloudKitFrameworkAPI
        SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/CKDatabaseAsync.swift"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/CKSharing.swift"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/CKShareTransferRepresentation.swift"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/CKDatabaseChanges.swift"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/CKSyncEngine.swift"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/CKSyncEngine_Event.swift"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/CKSyncEngine_Options.swift"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/CKSyncEngine_State.swift"
        MODULES ${cloudkit_swift_modules}
        FLAGS ${cloudkit_swift_flags})
    if (TARGET swiftCloudKit)
        # The object is made by a command of this directory and linked by a target of another one.
        add_custom_target(CloudKitFrameworkAPI_object DEPENDS ${CloudKitFrameworkAPI_OBJECT})
        # The object is compiled against modules that other directories make, so its target needs theirs: the
        # Makefile generators do not find the rule for a file through another directory on their own.
        foreach(module IN LISTS cloudkit_swift_modules)
            add_dependencies(CloudKitFrameworkAPI_object swift${module})
        endforeach()
        add_dependencies(swiftCloudKit CloudKitFrameworkAPI_object)
        set_source_files_properties(${CloudKitFrameworkAPI_OBJECT} TARGET_DIRECTORY swiftCloudKit
            PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
        target_sources(swiftCloudKit PRIVATE ${CloudKitFrameworkAPI_OBJECT})
        if (cloudkit_has_transferable)
            add_dependencies(swiftCloudKit swiftCoreTransferable swiftUniformTypeIdentifiers)
            target_link_libraries(swiftCloudKit swiftCoreTransferable swiftUniformTypeIdentifiers)
        endif()
    else()
        list(GET DARLING_ARCHS_64BIT 0 first_arch)
        foreach (arch IN LISTS DARLING_ARCHS_64BIT)
            target_sources(CloudKit_${arch} PRIVATE ${CloudKitFrameworkAPI_OBJECT})
            # The slices share the object, and with Makefiles both would compile it at the same time.
            if (NOT arch STREQUAL first_arch)
                add_dependencies(CloudKit_${arch} CloudKit_${first_arch})
            endif()
            set_property(TARGET CloudKit_${arch} APPEND_STRING PROPERTY LINK_FLAGS
                " -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
            target_link_libraries(CloudKit_${arch} PRIVATE
                "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib" swiftFoundation)
            if (TARGET swiftCoreLocation)
                target_link_libraries(CloudKit_${arch} PRIVATE swiftCoreLocation)
            endif()
            if (cloudkit_has_transferable)
                add_dependencies(CloudKit_${arch} swiftCoreTransferable swiftUniformTypeIdentifiers)
                target_link_libraries(CloudKit_${arch} PRIVATE swiftCoreTransferable swiftUniformTypeIdentifiers)
            endif()
        endforeach()
    endif()
endif()

# Applications bind the symbols of the Swift CloudKit overlay to CloudKit.framework, so CloudKit re-exports it. The
# overlay links CloudKit, so the re-export goes through an empty placeholder that carries the overlay's install name.
# The load command is not weak: only add it when this build also builds and installs the overlay.
if (TARGET swiftCloudKit)
    set(DYLIB_INSTALL_NAME "/usr/lib/swift/libswiftCloudKit.dylib")
    set(DARLING_LIB_64BIT_ONLY TRUE)
    add_darling_library(swiftCloudKit_placeholder SHARED swift_overlay_placeholder.c)
    set(DARLING_LIB_64BIT_ONLY FALSE)
    unset(DYLIB_INSTALL_NAME)
    target_link_libraries(swiftCloudKit_placeholder system)
    foreach (arch IN LISTS DARLING_ARCHS_64BIT)
        reexport(CloudKit_${arch} swiftCloudKit_placeholder
            "${CMAKE_CURRENT_BINARY_DIR}/libswiftCloudKit_placeholder.dylib")
    endforeach()
endif()
