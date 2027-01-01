/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>

#define NS_SUPPORT_EXTERN FOUNDATION_EXPORT

/* Constants */

NS_SUPPORT_EXTERN NSString *const ICACAccountPropertyDidChooseToMigrate;
NS_SUPPORT_EXTERN NSString *const ICErrorAttachmentCountKey;
NS_SUPPORT_EXTERN NSString *const ICErrorFailingObjectIDKey;
NS_SUPPORT_EXTERN NSString *const ICErrorFailureReasonKey;
NS_SUPPORT_EXTERN NSString *const ICFolderCustomNoteSortTypeQuerySortKey;
NS_SUPPORT_EXTERN NSString *const ICLocalAccountDidChooseToMigrateKey;
NS_SUPPORT_EXTERN NSString *const ICLocalAccountDidChooseToMigrateNotification;
NS_SUPPORT_EXTERN NSString *const ICManagedObjectContextUpdaterDidMergeNotification;
NS_SUPPORT_EXTERN NSString *const ICMigrationStateChangeAccountID;
NS_SUPPORT_EXTERN NSString *const ICMigrationStateChangeUserInitiated;
NS_SUPPORT_EXTERN NSString *const ICMigrationStateDidChangeNotification;
NS_SUPPORT_EXTERN NSString *const ICMigrationStateWillChangeNotification;
NS_SUPPORT_EXTERN NSString *const ICNotesAppBundleIdentifier;
NS_SUPPORT_EXTERN NSString *const ICSettingsNoteDateHeadersTypeKey;
NS_SUPPORT_EXTERN NSString *const ICSettingsNoteListSortTypeKey;
NS_SUPPORT_EXTERN NSString *const ICSettingsQueryDateHeadersTypeKey;
NS_SUPPORT_EXTERN NSString *const ICSharingServiceNameShareToNote;
NS_SUPPORT_EXTERN NSString *const ICSharingServiceNameShareToNoteDebug;
NS_SUPPORT_EXTERN NSString *const kICDefaultsKeyDidChooseToMigrateLocalAccount;
NS_SUPPORT_EXTERN NSString *const kICDefaultsKeyDidMigrateLocalAccount;
NS_SUPPORT_EXTERN NSString *const kICDisableGASRAvailabilityCheck;
NS_SUPPORT_EXTERN NSString *const kICDisableViewProviderCache;
NS_SUPPORT_EXTERN NSString *const kICEnableFCSReportAConcern;
NS_SUPPORT_EXTERN NSString *const kICEnableForcediCloudMigrationDefaultsKey;
NS_SUPPORT_EXTERN NSString *const kICEnableLinkConversion;
NS_SUPPORT_EXTERN NSString *const kICEnableMathDebugHighlighting;
NS_SUPPORT_EXTERN NSString *const kICEnablePaperDocumentMarkup;
NS_SUPPORT_EXTERN NSString *const kICEnableSmartTagsDefaultsKey;
NS_SUPPORT_EXTERN NSString *const kICInternalSettingsDisableMentionNotifications;
NS_SUPPORT_EXTERN NSString *const kICInternalSettingsDisableSingleLineA;
NS_SUPPORT_EXTERN NSString *const kICInternalSettingsLogStateOnLaunchDefaultsKey;
NS_SUPPORT_EXTERN NSString *const kICInternalSettingsResetMigrationStateDefaultKey;
NS_SUPPORT_EXTERN NSString *const kICInternalSettingsShowICloudIMAPAccountDefaultKey;
NS_SUPPORT_EXTERN NSString *const kICInternalSettingsShowLocalHTMLNotesDefaultKey;
NS_SUPPORT_EXTERN NSString *const kICReindexOnLaunchKey;
NS_SUPPORT_EXTERN NSString *const kICSearchIndexingVersionKey;
NS_SUPPORT_EXTERN NSString *const kICSpotlightClientStateDataKey;
NS_SUPPORT_EXTERN NSString *const kReachabilityChangedNotification;
NS_SUPPORT_EXTERN const NSUInteger ICAttachmentNameMaxLength;

/* Casts: nil when the object does not match. The two arguments may be in either order. */

NS_SUPPORT_EXTERN id ICDynamicCast(id first, id second);
NS_SUPPORT_EXTERN id ICCheckedDynamicCast(id first, id second);
NS_SUPPORT_EXTERN id ICProtocolCast(id first, id second);
NS_SUPPORT_EXTERN id ICCheckedProtocolCast(id first, id second);
NS_SUPPORT_EXTERN id ICClassAndProtocolCast(id first, id second, ...);

/* Key paths and threads */

NS_SUPPORT_EXTERN NSString *ICKeyPathFromSelector(SEL selector);
NS_SUPPORT_EXTERN NSString *ICKeyPathFromSelectors(SEL first, ...) NS_REQUIRES_NIL_TERMINATION;
NS_SUPPORT_EXTERN void dispatchMainAfterDelay(NSTimeInterval delay, dispatch_block_t block);
NS_SUPPORT_EXTERN void performBlockOnMainThread(dispatch_block_t block);
NS_SUPPORT_EXTERN void performBlockOnMainThreadAndWait(dispatch_block_t block);

/* Switches */

NS_SUPPORT_EXTERN BOOL ICDebugModeEnabled(void);
NS_SUPPORT_EXTERN BOOL ICUseCoreDataCoreSpotlightIntegration(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsAlexandriaDemoModeEnabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsAlexandriaEnabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsAppleAccountBrandingEnabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsAudioTranscriptionEnabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsCallRecordingEnabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsCollapsibleSectionsEnabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsEmphasisEnabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsGreyParrotEnabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsLockedNotesV1NeoEnabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsMathEnabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsMentionNotificationsDisabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsPDFsInNotesEnabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsSelectionStateTrackingEnabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsIsTextKit2Enabled(void);
NS_SUPPORT_EXTERN BOOL ICInternalSettingsShouldPreserveImportedCallRecordingData(void);

/* Geometry, with y growing downwards */

NS_SUPPORT_EXTERN CGPoint TSDAddPoints(CGPoint a, CGPoint b);
NS_SUPPORT_EXTERN CGPoint TSDSubtractPoints(CGPoint a, CGPoint b);
NS_SUPPORT_EXTERN CGFloat TSDDistance(CGPoint a, CGPoint b);
NS_SUPPORT_EXTERN CGFloat TSDDistanceToRect(CGPoint point, CGRect rect);
NS_SUPPORT_EXTERN CGPoint TSDCenterOfRect(CGRect rect);
NS_SUPPORT_EXTERN BOOL TSDPointInRectInclusive(CGPoint point, CGRect rect);
NS_SUPPORT_EXTERN CGPoint TSDClampPointInRect(CGPoint point, CGRect rect);
NS_SUPPORT_EXTERN CGRect TSDClampRectToRect(CGRect rect, CGRect bounds);
NS_SUPPORT_EXTERN CGPoint TSDNormalizedPointInRect(CGPoint point, CGRect rect);
NS_SUPPORT_EXTERN CGRect TSDNormalizedSubrectInRect(CGRect subrect, CGRect rect);
NS_SUPPORT_EXTERN const CGRect TSDRectUnit;
NS_SUPPORT_EXTERN CGRect TSDRectWithCenterAndSize(CGPoint center, CGSize size);
NS_SUPPORT_EXTERN CGRect TSDRectWithTopLeftPoint(CGPoint point, CGSize size);
NS_SUPPORT_EXTERN CGRect TSDRectWithTopRightPoint(CGPoint point, CGSize size);
NS_SUPPORT_EXTERN CGSize TSDRoundedSize(CGSize size);
NS_SUPPORT_EXTERN CGFloat TSUClamp(CGFloat value, CGFloat minimum, CGFloat maximum);

/* Types */

typedef NS_ENUM(NSInteger, ICIndexState) {
	ICIndexStateUnknown = 0,
};

@interface ICMutableBool : NSObject
@property (nonatomic) BOOL boolValue;
- (BOOL)value;
- (void)setValue:(BOOL)value;
@end

@interface ICSelectorDelayer : NSObject
- (instancetype)initWithTarget:(id)target selector:(SEL)selector delay:(NSTimeInterval)delay;
- (instancetype)initWithTarget:(id)target
                      selector:(SEL)selector
                         delay:(NSTimeInterval)delay
   waitToFireUntilRequestsStop:(BOOL)waitToFireUntilRequestsStop
              callOnMainThread:(BOOL)callOnMainThread;
/* Sends the selector once, `delay` after the last request, or after the first one
 * if the delayer does not wait for requests to stop. The target is kept alive until then. */
- (void)requestFire;
@end

/* Holds its keys without copying them. */
@interface ICNoCopyDictionary : NSMutableDictionary
@end

/* Only the methods that Notes was seen to call are declared. */

@interface ICAccountUtilities : NSObject
+ (instancetype)sharedInstance;
+ (void)registerStateHandler;
- (NSArray *)allICloudACAccounts;
- (BOOL)primaryICloudAccountEnabled;
- (BOOL)didChooseToMigratePrimaryICloudAccount;
- (id)primaryICloudACAccount;
@end
@interface ICAppGroupDefaults : NSObject
+ (NSUserDefaults *)sharedAppGroupDefaults;
@end
@interface ICArchive : NSObject
+ (NSString *)userDefaultsKey;
+ (NSString *)universalTypeIdentifier;
@end
@interface ICAssert : NSObject
+ (void)handleFailedAssertWithCondition:(const void *)condition
                           functionName:(const void *)functionName
                          simulateCrash:(BOOL)simulateCrash
                              showAlert:(BOOL)showAlert
                                 format:(NSString *)format, ...;
@end
@interface ICBaseSearchIndexerDataSource : NSObject
@end
@interface ICDateHeadersUtilities : NSObject
+ (NSInteger)defaultDateHeadersType;
+ (void)setDefaultDateHeadersType:(NSInteger)type;
@end
@interface ICDeviceSupport : NSObject
+ (BOOL)isRunningUnitTests;
@end
@interface ICFolderCustomNoteSortType : NSObject
+ (NSArray *)sortTypeOrderValues;
+ (NSInteger)tagForSortTypeDirection:(NSInteger)direction;
@end
@interface ICIndexerStateHandler : NSObject
+ (void)registerStateHandler;
@end
@interface ICLaunchConfiguration : NSObject
+ (instancetype)currentConfiguration;
- (NSUInteger)environment;
- (NSString *)cloudAccountArchiveName;
- (NSString *)localAccountArchiveName;
@end
@interface ICModelAvailabilityManager : NSObject
+ (instancetype)sharedInstance;
- (void)fetchAndCacheAsyncAvailabilities:(id)argument;
- (BOOL)supportsCallTranscription;
- (BOOL)supportsPrivateCloudComputeSummary;
@end
@interface ICNoteListSortUtilities : NSObject
+ (void)upgradeLegacySortTypeToNewSortTypeIfNecessary;
+ (NSArray *)sortDescriptorsForCurrentTypeIncludingPinnedNotes:(BOOL)includingPinnedNotes;
+ (NSInteger)currentNoteListSortType;
+ (NSInteger)tagForSortType:(NSInteger)sortType;
@end
@interface ICNoteSnippetUtilities : NSObject
@end
@interface ICPaths : NSObject
@end
@interface ICPersistenceConfiguration : NSObject
- (id)modernViewContext;
- (void)setModernViewContext:(id)context;
- (id)legacyViewContext;
- (void)setLegacyViewContext:(id)context;
- (id)makeModernBackgroundContext;
- (void)setMakeModernBackgroundContext:(id)block;
- (id)makeLegacyBackgroundContext;
- (void)setMakeLegacyBackgroundContext:(id)block;
- (id)modernBackgroundContext;
- (id)legacyBackgroundContext;
@end
@interface ICReachability : NSObject
+ (instancetype)sharedReachabilityForInternetConnection;
- (NSInteger)currentReachabilityStatus;
- (BOOL)startNotifier;
@end
@interface ICSearchIndexer : NSObject
+ (instancetype)sharedIndexer;
- (void)reindexIfNecessaryWithDelegate:(id)delegate;
@end
@interface ICSettingsUtilities : NSObject
+ (void)synchronizeSettingsWithUserDefaultsForKeys:(id)keys;
+ (id)objectForKey:(NSString *)key;
+ (void)setObject:(id)object forKey:(NSString *)key;
+ (void)setBool:(BOOL)value forKey:(NSString *)key;
@end
@interface ICStateHandler : NSObject
+ (void)addStateHandlerWithName:(NSString *)name sysdiagnoseOnly:(BOOL)sysdiagnoseOnly stateBlock:(id)stateBlock;
@end
@interface ICUtilities : NSObject
@end
@interface ICWidget : NSObject
+ (instancetype)sharedWidget;
- (void)setReloadsTimelinesAutomatically:(BOOL)reloads;
@end

@interface NSObject (ICObservation)
- (void)ic_addObserver:(NSObject *)observer forKeyPath:(NSString *)keyPath context:(void *)context;
- (void)ic_addObserver:(NSObject *)observer
            forKeyPath:(NSString *)keyPath
               context:(void *)context
       explicitOptions:(NSKeyValueObservingOptions)options;
- (BOOL)ic_didAddObserverForContext:(void *)context inScope:(const void *)scope;
- (BOOL)ic_shouldIgnoreObserveValue:(NSDictionary *)change ofObject:(id)object forKeyPath:(NSString *)keyPath;
@end

@interface NSArray (ICPassingTest)
+ (instancetype)ic_arrayFromNonNilObject:(id)object;
- (NSArray *)ic_objectsOfClass:(Class)cls;
- (NSArray *)ic_objectsPassingTest:(BOOL (^)(id object, NSUInteger index, BOOL *stop))test;
- (id)ic_objectPassingTest:(BOOL (^)(id object, NSUInteger index, BOOL *stop))test;
- (NSArray *)ic_map:(id (^)(id object))block;
@end

@interface NSAttributedString (ICTrimming)
- (NSAttributedString *)ic_stringByTrimmingLeadingTrailingWhitespace;
@end

@interface NSDate (ICComparison)
- (BOOL)ic_isEarlierThanDate:(NSDate *)other;
@end

@interface NSUndoManager (ICShared)
+ (NSUndoManager *)shared;
@end

@interface NSString (ICUtilities)
- (NSString *)ic_stringByReplacingCharactersInSet:(NSCharacterSet *)set withString:(NSString *)replacement;
- (NSString *)ic_stringByRemovingAttachmentCharacters;
- (NSString *)ic_trimmedString;
@end
