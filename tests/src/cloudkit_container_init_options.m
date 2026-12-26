// CFLAGS: -fobjc-arc -framework Foundation -framework CloudKit
#import <Foundation/Foundation.h>
#import <CloudKit/CloudKit.h>
#include <stdio.h>

@interface CKContainerOptions (TestSPI)
@property (nonatomic, assign) BOOL useZoneWidePCS;
@property (nonatomic, assign) BOOL maintainRecordUploadOrder;
@property (nonatomic, assign) BOOL fetchChangesForMergeableValues;
@end

@interface CKContainerID (TestSPI)
- (instancetype)initWithContainerIdentifier:(NSString *)containerIdentifier environment:(NSInteger)environment;
@property (nonatomic, readonly, copy) NSString *containerIdentifier;
@property (nonatomic, readonly, assign) NSInteger environment;
@end

@interface CKContainer (TestSPI)
- (instancetype)initWithContainerID:(CKContainerID *)containerID options:(CKContainerOptions *)options;
@property (nonatomic, readonly, strong) CKContainerID *containerID;
@property (nonatomic, readonly, strong) CKContainerOptions *options;
@end

static int failures;

static void expect(const char *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

static BOOL catchesCKException(void (^block)(void))
{
    @try {
        block();
    } @catch (NSException *exc) {
        return [exc.name isEqualToString:@"CKException"];
    }
    return NO;
}

static BOOL checkSelectors(id target, NSArray<NSString *> *names)
{
    for (NSString *name in names) {
        if (![target respondsToSelector:NSSelectorFromString(name)])
            return NO;
    }
    return YES;
}

int main(void)
{
    @autoreleasepool {
        // CKContainerOptions defaults, setters, and independent copy
        CKContainerOptions *opts = [[CKContainerOptions alloc] init];
        BOOL hasOptsAPI = checkSelectors(opts, @[
            @"useZoneWidePCS", @"setUseZoneWidePCS:",
            @"maintainRecordUploadOrder", @"setMaintainRecordUploadOrder:",
            @"fetchChangesForMergeableValues", @"setFetchChangesForMergeableValues:",
        ]);
        expect("options implements required selectors", hasOptsAPI);
        if (hasOptsAPI) {
            expect("options default useZoneWidePCS NO", !opts.useZoneWidePCS);
            expect("options default maintainRecordUploadOrder NO", !opts.maintainRecordUploadOrder);
            expect("options default fetchChangesForMergeableValues NO", !opts.fetchChangesForMergeableValues);

            opts.useZoneWidePCS = YES;
            opts.maintainRecordUploadOrder = YES;
            opts.fetchChangesForMergeableValues = YES;
            expect("options setters round-trip",
                   opts.useZoneWidePCS && opts.maintainRecordUploadOrder && opts.fetchChangesForMergeableValues);

            CKContainerOptions *optsCopy = [opts copy];
            optsCopy.useZoneWidePCS = NO;
            expect("options copy is independent", opts.useZoneWidePCS && !optsCopy.useZoneWidePCS &&
                   optsCopy.maintainRecordUploadOrder && optsCopy.fetchChangesForMergeableValues);
        }

        // CKContainerID init, copy, equality/hash, secure coding, validation
        BOOL hasIDInit = [CKContainerID instancesRespondToSelector:
            NSSelectorFromString(@"initWithContainerIdentifier:environment:")];
        expect("containerID implements initWithContainerIdentifier:environment:", hasIDInit);
        CKContainerID *cid = nil;
        if (hasIDInit) {
            cid = [[CKContainerID alloc] initWithContainerIdentifier:@"iCloud.org.darlinghq.test" environment:2];
            CKContainerID *cidSame = [[CKContainerID alloc] initWithContainerIdentifier:@"iCloud.org.darlinghq.test" environment:2];
            CKContainerID *cidOtherEnv = [[CKContainerID alloc] initWithContainerIdentifier:@"iCloud.org.darlinghq.test" environment:1];
            CKContainerID *cidOtherName = [[CKContainerID alloc] initWithContainerIdentifier:@"iCloud.org.darlinghq.other" environment:2];
            expect("containerID fields match",
                   [cid.containerIdentifier isEqualToString:@"iCloud.org.darlinghq.test"] && cid.environment == 2);
            expect("containerID copy equals original", [[cid copy] isEqual:cid]);
            expect("containerID equal objects match hash", [cid isEqual:cidSame] && cid.hash == cidSame.hash);
            expect("containerID different env not equal", ![cid isEqual:cidOtherEnv]);
            expect("containerID different identifier not equal", ![cid isEqual:cidOtherName]);
            expect("containerID not equal to nil or string", ![cid isEqual:nil] && ![cid isEqual:@"iCloud.org.darlinghq.test"]);

            NSError *err = nil;
            NSData *archived = [NSKeyedArchiver archivedDataWithRootObject:cid requiringSecureCoding:YES error:&err];
            expect("containerID archive succeeds", archived != nil && err == nil);
            err = nil;
            CKContainerID *unarchived = [NSKeyedUnarchiver unarchivedObjectOfClass:[CKContainerID class] fromData:archived error:&err];
            expect("containerID unarchive round-trips",
                   unarchived != nil && err == nil && [unarchived isEqual:cid]);

            expect("containerID nil identifier raises CKException", catchesCKException(^{
                (void)[[CKContainerID alloc] initWithContainerIdentifier:nil environment:1];
            }));
            expect("containerID empty identifier raises CKException", catchesCKException(^{
                (void)[[CKContainerID alloc] initWithContainerIdentifier:@"" environment:1];
            }));
        }

        // CKContainer initWithContainerID:options:
        BOOL hasContainerInit = [CKContainer instancesRespondToSelector:
            NSSelectorFromString(@"initWithContainerID:options:")];
        expect("container implements initWithContainerID:options:", hasContainerInit);
        if (hasContainerInit && cid != nil && hasOptsAPI) {
            CKContainer *container = [[CKContainer alloc] initWithContainerID:cid options:opts];
            opts.maintainRecordUploadOrder = NO;
            expect("container initWithContainerID:options: non-nil", container != nil);
            expect("container identifier matches", [container.containerIdentifier isEqualToString:@"iCloud.org.darlinghq.test"]);
            expect("container containerID matches", [container.containerID isEqual:cid]);
            expect("container copied options",
                   container.options.useZoneWidePCS && container.options.maintainRecordUploadOrder &&
                   container.options.fetchChangesForMergeableValues);
            expect("container databases non-nil and match scope",
                   container.publicCloudDatabase != nil &&
                   container.privateCloudDatabase != nil &&
                   container.sharedCloudDatabase != nil &&
                   [container databaseWithDatabaseScope:CKDatabaseScopePublic] == container.publicCloudDatabase &&
                   [container databaseWithDatabaseScope:CKDatabaseScopePrivate] == container.privateCloudDatabase &&
                   [container databaseWithDatabaseScope:CKDatabaseScopeShared] == container.sharedCloudDatabase);

            CKContainer *defaultOptsContainer = [[CKContainer alloc] initWithContainerID:cid options:nil];
            expect("container with nil options creates default options",
                   defaultOptsContainer != nil && defaultOptsContainer.options != nil &&
                   !defaultOptsContainer.options.useZoneWidePCS &&
                   !defaultOptsContainer.options.maintainRecordUploadOrder &&
                   !defaultOptsContainer.options.fetchChangesForMergeableValues);

            expect("container with nil containerID raises CKException", catchesCKException(^{
                (void)[[CKContainer alloc] initWithContainerID:nil options:nil];
            }));
            expect("container with uninitialized containerID raises CKException", catchesCKException(^{
                (void)[[CKContainer alloc] initWithContainerID:[[CKContainerID alloc] init] options:nil];
            }));

            CKContainer *shared = [CKContainer containerWithIdentifier:@"iCloud.org.darlinghq.shared"];
            expect("containerWithIdentifier sets containerID and options",
                   shared != nil &&
                   [shared.containerID.containerIdentifier isEqualToString:@"iCloud.org.darlinghq.shared"] &&
                   shared.containerID.environment == 1 &&
                   shared.options != nil);
        }

        // A database holds its container weakly: its operations still end with an error
        // when the caller has let the container go.
        if (hasContainerInit && cid != nil) {
            CKDatabase *database = nil;
            __weak CKContainer *gone = nil;
            @autoreleasepool {
                CKContainer *temporary = [[CKContainer alloc] initWithContainerID:cid options:nil];
                gone = temporary;
                database = temporary.privateCloudDatabase;
            }
            expect("database does not retain its container", database != nil && gone == nil);

            dispatch_semaphore_t done = dispatch_semaphore_create(0);
            __block NSError *fetchError = nil;
            CKRecordID *recordID = [[CKRecordID alloc] initWithRecordName:@"orphan"];
            [database fetchRecordWithID:recordID completionHandler:^(CKRecord *record, NSError *error) {
                fetchError = error;
                dispatch_semaphore_signal(done);
            }];
            expect("fetch without a container calls its handler",
                   dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
            expect("fetch without a container reports an error",
                   [fetchError.domain isEqualToString:CKErrorDomain] && fetchError.code == CKErrorNotAuthenticated);

            __block NSError *operationError = nil;
            CKFetchRecordsOperation *operation = [[CKFetchRecordsOperation alloc] initWithRecordIDs:@[recordID]];
            operation.fetchRecordsCompletionBlock = ^(NSDictionary *records, NSError *error) {
                operationError = error;
                dispatch_semaphore_signal(done);
            };
            [database addOperation:operation];
            expect("operation without a container calls its handler",
                   dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
            expect("operation without a container reports an error",
                   operation.configuration.container == nil && operationError.code == CKErrorNotAuthenticated);
        }
    }
    printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures != 0;
}
