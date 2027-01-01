// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef BOOKDATASTORE_BOOKDATASTORE_H
#define BOOKDATASTORE_BOOKDATASTORE_H

#import <Foundation/Foundation.h>
#import <os/log.h>

NS_ASSUME_NONNULL_BEGIN

// GUESS: ObjC protocol and class interfaces inferred from dynamic import tables.
@protocol BDSOSTransactionProviding <NSObject>
@optional
- (id _Nullable)createTransactionWithName:(const char *)name;
@end

@interface BCCloudData : NSObject
@end

@interface BCMutableCloudData : NSObject
@end

@interface BCCloudDataSource : NSObject
+ (instancetype)sharedDataSource;
@end

@interface BCAnnotationsProtoBook : NSObject
@end

@interface BCAssetReview : BCCloudData
@end

@interface BCCloudAssetManager : NSObject
@end

@interface BCCloudChangeTokenController : NSObject
@end

@interface BCCloudCollectionsManager : NSObject
@end

@interface BCCloudDataManager : NSObject
@end

@interface BCCloudDataSyncManager : NSObject
@end

@interface BCCloudKitController : NSObject
@end

@interface BCCloudKitDatabaseController : NSObject
@end

@interface BCCollectionMember : BCCloudData
@end

@interface BCMutableAssetDetail : BCMutableCloudData
@end

@interface BCMutableAssetReview : BCMutableCloudData
@end

@interface BCMutableCloudSyncVersions : NSObject
@end

@interface BCMutableCollectionDetail : BCMutableCloudData
@end

@interface BCMutableCollectionMember : BCMutableCloudData
@end

@interface BCMutableReadingNowDetail : BCMutableCloudData
@end

@interface BCMutableStoreItem : BCMutableCloudData
@end

@interface BDSApplication : NSObject
@end

@interface BDSCloudGlobalMetadataManager : NSObject
@end

@interface BDSCRDTModelSyncVersionInfo : NSObject
@end

@interface BDSICloudIdentityTokenTracker : NSObject
@end

@interface BDSJaliscoDAAPClient : NSObject
@end

@interface BDSLiverpoolStatusMonitor : NSObject
@end

@interface BDSMutableSecureEngagementData : BCMutableCloudData
@end

@interface BDSOSTransactionProvider : NSObject <BDSOSTransactionProviding>
@end

@interface BDSReadingDataMigrationManagerClient : NSObject
@end

@interface BDSReadingGoalsServiceClient : NSObject
@end

@interface BDSReadingHistoryMigrationInfo : NSObject
@end

@interface BDSReadingHistoryServiceClient : NSObject
@end

@interface BDSReadingHistoryUpdateInfo : NSObject
@end

@interface BDSSaltVersionIdentifierManager : NSObject
@end

@interface BDSSecureEngagementData : BCCloudData
@end

@interface BDSSecureManager : NSObject
@end

@interface BDSServiceCenter : NSObject
@end

@interface BDSServiceNotificationCenter : NSObject
@end

@interface BDSServiceProxy : NSObject
@end

extern NSString * const BCCloudAssetAnnotationManagerChanged;
extern NSString * const BCCloudAssetDetailManagerChanged;
extern NSString * const BCCloudAssetReviewManagerChanged;
extern NSString * const BCCloudCollectionDetailManagerChanged;
extern NSString * const BCCloudCollectionMemberManagerChanged;
extern NSString * const BCCloudReadingNowDetailManagerChanged;
extern NSString * const BCCloudSecureUserDataManagerChanged;
extern NSString * const BCCloudStoreAssetManagerChanged;
extern NSString * const BDSCloudAssetTypeSideloadedLocal;
extern NSString * const BDSCloudAssetTypeSideloadedUbiquity;
extern NSString * const BDSCloudAssetTypeStoreAudiobook;
extern NSString * const BDSCloudAssetTypeStoreEbook;
extern NSString * const BDSCloudGlobalMetadataManagerFetchedRecordsChanged;
extern NSString * const BDSPriceTrackerNotificationCategoryIdentifier;
extern NSString * const BDSPriceTrackerNotificationDeepLinkURLKey;
extern NSString * const BDSSecureEngagementManagerChanged;
extern NSString * const kBCCloudKitZoneReadingStatistics;

extern BOOL BCAnnotationsProtoBookReadFrom(id _Nullable selfObj, id _Nullable reader);
extern os_log_t BDSCloudKitAudiobookLog(void);
extern os_log_t BDSCloudKitLog(void);
extern BOOL BDSXPCNotificationsEnabled(void);

NS_ASSUME_NONNULL_END

#endif
