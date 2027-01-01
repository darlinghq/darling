// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Objective-C classes and C exports of BookDataStore.framework.
// GUESS throughout where inferred from dynamic import tables.

#import <BookDataStore/BookDataStore.h>

NSString * const BCCloudAssetAnnotationManagerChanged = @"BCCloudAssetAnnotationManagerChanged";
NSString * const BCCloudAssetDetailManagerChanged = @"BCCloudAssetDetailManagerChanged";
NSString * const BCCloudAssetReviewManagerChanged = @"BCCloudAssetReviewManagerChanged";
NSString * const BCCloudCollectionDetailManagerChanged = @"BCCloudCollectionDetailManagerChanged";
NSString * const BCCloudCollectionMemberManagerChanged = @"BCCloudCollectionMemberManagerChanged";
NSString * const BCCloudReadingNowDetailManagerChanged = @"BCCloudReadingNowDetailManagerChanged";
NSString * const BCCloudSecureUserDataManagerChanged = @"BCCloudSecureUserDataManagerChanged";
NSString * const BCCloudStoreAssetManagerChanged = @"BCCloudStoreAssetManagerChanged";
NSString * const BDSCloudAssetTypeSideloadedLocal = @"BDSCloudAssetTypeSideloadedLocal";
NSString * const BDSCloudAssetTypeSideloadedUbiquity = @"BDSCloudAssetTypeSideloadedUbiquity";
NSString * const BDSCloudAssetTypeStoreAudiobook = @"BDSCloudAssetTypeStoreAudiobook";
NSString * const BDSCloudAssetTypeStoreEbook = @"BDSCloudAssetTypeStoreEbook";
NSString * const BDSCloudGlobalMetadataManagerFetchedRecordsChanged = @"BDSCloudGlobalMetadataManagerFetchedRecordsChanged";
NSString * const BDSPriceTrackerNotificationCategoryIdentifier = @"BDSPriceTrackerNotificationCategoryIdentifier";
NSString * const BDSPriceTrackerNotificationDeepLinkURLKey = @"BDSPriceTrackerNotificationDeepLinkURLKey";
NSString * const BDSSecureEngagementManagerChanged = @"BDSSecureEngagementManagerChanged";
NSString * const kBCCloudKitZoneReadingStatistics = @"kBCCloudKitZoneReadingStatistics";

// GUESS: protobuf reader entry point; returns NO when no serialized fields are consumed.
BOOL BCAnnotationsProtoBookReadFrom(id _Nullable selfObj, id _Nullable reader) {
	(void)selfObj;
	(void)reader;
	return NO;
}

os_log_t BDSCloudKitAudiobookLog(void) {
	static os_log_t log = nil;
	static dispatch_once_t onceToken;
	dispatch_once(&onceToken, ^{
		log = os_log_create("com.apple.BookDataStore", "CloudKitAudiobook");
	});
	return log;
}

os_log_t BDSCloudKitLog(void) {
	static os_log_t log = nil;
	static dispatch_once_t onceToken;
	dispatch_once(&onceToken, ^{
		log = os_log_create("com.apple.BookDataStore", "CloudKit");
	});
	return log;
}

// GUESS: returns NO in standalone environments without a backing XPC daemon.
BOOL BDSXPCNotificationsEnabled(void) {
	return NO;
}

@implementation BCCloudData
@end

@implementation BCMutableCloudData
@end

@implementation BCCloudDataSource
+ (instancetype)sharedDataSource {
	static BCCloudDataSource *shared = nil;
	static dispatch_once_t onceToken;
	dispatch_once(&onceToken, ^{
		shared = [[BCCloudDataSource alloc] init];
	});
	return shared;
}
@end

@implementation BCAnnotationsProtoBook
@end

@implementation BCAssetReview
@end

@implementation BCCloudAssetManager
@end

@implementation BCCloudChangeTokenController
@end

@implementation BCCloudCollectionsManager
@end

@implementation BCCloudDataManager
@end

@implementation BCCloudDataSyncManager
@end

@implementation BCCloudKitController
@end

@implementation BCCloudKitDatabaseController
@end

@implementation BCCollectionMember
@end

@implementation BCMutableAssetDetail
@end

@implementation BCMutableAssetReview
@end

@implementation BCMutableCloudSyncVersions
@end

@implementation BCMutableCollectionDetail
@end

@implementation BCMutableCollectionMember
@end

@implementation BCMutableReadingNowDetail
@end

@implementation BCMutableStoreItem
@end

@implementation BDSApplication
@end

@implementation BDSCloudGlobalMetadataManager
@end

@implementation BDSCRDTModelSyncVersionInfo
@end

@implementation BDSICloudIdentityTokenTracker
@end

@implementation BDSJaliscoDAAPClient
@end

@implementation BDSLiverpoolStatusMonitor
@end

@implementation BDSMutableSecureEngagementData
@end

@implementation BDSOSTransactionProvider
- (id _Nullable)createTransactionWithName:(const char *)name {
	(void)name;
	return [[NSObject alloc] init];
}
@end

@implementation BDSReadingDataMigrationManagerClient
@end

@implementation BDSReadingGoalsServiceClient
@end

@implementation BDSReadingHistoryMigrationInfo
@end

@implementation BDSReadingHistoryServiceClient
@end

@implementation BDSReadingHistoryUpdateInfo
@end

@implementation BDSSaltVersionIdentifierManager
@end

@implementation BDSSecureEngagementData
@end

@implementation BDSSecureManager
@end

@implementation BDSServiceCenter
@end

@implementation BDSServiceNotificationCenter
@end

@implementation BDSServiceProxy
@end
