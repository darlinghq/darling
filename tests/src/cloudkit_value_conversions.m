// CFLAGS: -fobjc-arc -framework Foundation -framework CloudKit
/* CloudKit's functions that convert values and describe the system, as observed on macOS 26.7.3. */
#import <CloudKit/CloudKit.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/qos.h>
#include <unistd.h>

NSString *CKProductName(void), *CKProductType(void), *CKProductVersion(void), *CKBuildVersion(void);
NSString *CKGetHomeDir(void), *CKGetHomeDirRealPath(void), *CKGetRealPath(NSString *), *CKShortRandomID(void);
NSArray *CKSQLiteJournalSuffixes(void);
BOOL CKShouldUseNewPredicateValidation(void), CKBoolFromCKTernary(NSInteger), CKPIDIsStillAlive(pid_t);
qos_class_t CKQoSClassFromNSQualityOfService(NSQualityOfService);
NSQualityOfService CKNSQualityOfServiceFromQoSClass(qos_class_t), CKCurrentThreadQualityOfService(void), CKCurrentQueueQualityOfService(void);
int CKQualityOfServiceOrdering(NSQualityOfService);
CKOperationGroupTransferSize CKOperationGroupTransferSizeForBytes(uint64_t);
CKErrorCode CKErrorCodeForNSURLErrorCode(NSInteger);
CKDatabaseScope CKDatabaseScopeFromString(NSString *);
int CKContainerEnvironmentFromString(NSString *), CKServerEnvironmentFromString(NSString *);

static int failures;
#define CHECK(condition) do { BOOL ok = (condition); printf("%s line %d: %s\n", ok ? "PASS" : "FAIL", __LINE__, #condition); failures += !ok; } while (0)

static void onQueue(qos_class_t qos, NSQualityOfService expected)
{
	__block NSQualityOfService thread, queue;
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	dispatch_async(dispatch_get_global_queue(qos, 0), ^{
		thread = CKCurrentThreadQualityOfService();
		queue = CKCurrentQueueQualityOfService();
		dispatch_semaphore_signal(done);
	});
	dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
	printf("queue 0x%x: thread %ld, queue %ld\n", qos, (long)thread, (long)queue);
	CHECK(thread == expected && queue == expected);
}

int main(void)
{
	@autoreleasepool {
		NSDictionary *version = [NSDictionary dictionaryWithContentsOfFile:@"/System/Library/CoreServices/SystemVersion.plist"];
		CHECK([CKProductName() isEqual:version[@"ProductName"]]);
		CHECK([CKProductVersion() isEqual:version[@"ProductVersion"]]);
		CHECK([CKBuildVersion() isEqual:version[@"ProductBuildVersion"]]);
		CHECK(CKProductType().length > 0);

		setenv("CFFIXED_USER_HOME", "/tmp", 1);
		CHECK([CKGetHomeDir() isEqual:@"/tmp"]);
		CHECK([CKGetHomeDirRealPath() isEqual:@"/private/tmp"]);
		CHECK([CKGetRealPath(@"/tmp") isEqual:@"/private/tmp"]);

		NSString *random = CKShortRandomID();
		CHECK(random.length == 16 && [random rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@"0123456789ABCDEF"].invertedSet].location == NSNotFound);
		CHECK(![random isEqual:CKShortRandomID()]);
		CHECK([CKSQLiteJournalSuffixes() isEqual:(@[@"-journal", @"-wal", @"-shm"])]);
		CHECK(CKShouldUseNewPredicateValidation());
		CHECK(!CKBoolFromCKTernary(0) && CKBoolFromCKTernary(1));
		CHECK(CKPIDIsStillAlive(getpid()) && CKPIDIsStillAlive(1) && !CKPIDIsStillAlive(999999));

		const int values[] = {9, 17, 25, 33, 0, 5, 21, -1};
		const int order[] = {0, 1, 3, 4, -1, -1, -1, 2};
		for (int i = 0; i < 8; i++) {
			CHECK((int)CKQoSClassFromNSQualityOfService(values[i]) == (i < 4 ? values[i] : 0));
			CHECK(CKNSQualityOfServiceFromQoSClass(values[i]) == (i < 4 ? values[i] : -1));
			CHECK(CKQualityOfServiceOrdering(values[i]) == order[i]);
		}
		onQueue(QOS_CLASS_BACKGROUND, NSQualityOfServiceBackground);
		onQueue(QOS_CLASS_UTILITY, NSQualityOfServiceUtility);
		// The default queue runs work with the class of the thread that submits it.
		pthread_set_qos_class_self_np(QOS_CLASS_DEFAULT, 0);
		onQueue(QOS_CLASS_DEFAULT, NSQualityOfServiceDefault);
		onQueue(QOS_CLASS_USER_INITIATED, NSQualityOfServiceUserInitiated);
		onQueue(QOS_CLASS_USER_INTERACTIVE, NSQualityOfServiceUserInteractive);

		const uint64_t megabyte = 1 << 20, limits[] = {megabyte, 10 * megabyte, 100 * megabyte, 1024 * megabyte, 10240 * megabyte, 102400 * megabyte};
		CHECK(CKOperationGroupTransferSizeForBytes(0) == 1);
		for (int i = 0; i < 6; i++)
			CHECK(CKOperationGroupTransferSizeForBytes(limits[i] - 1) == i + 1 && CKOperationGroupTransferSizeForBytes(limits[i]) == i + 2);
		CHECK(CKOperationGroupTransferSizeForBytes(UINT64_MAX) == 7);

		const NSInteger unavailable[] = {-1003, -1004, -1006, -1009, -1018, -1020, -2000}, failure[] = {0, -999, -1000, -1001, -1005, -1011, -1019, -1022, -1100, -1200};
		for (int i = 0; i < 7; i++) CHECK(CKErrorCodeForNSURLErrorCode(unavailable[i]) == CKErrorNetworkUnavailable);
		for (int i = 0; i < 10; i++) CHECK(CKErrorCodeForNSURLErrorCode(failure[i]) == CKErrorNetworkFailure);

		CHECK(CKDatabaseScopeFromString(@"public") == 1 && CKDatabaseScopeFromString(@"PUBLIC") == 1 && CKDatabaseScopeFromString(nil) == 1);
		CHECK(CKDatabaseScopeFromString(@"Private") == 2 && CKDatabaseScopeFromString(@"SHARED") == 3 && CKDatabaseScopeFromString(@"Organization") == 4);
		CHECK(CKDatabaseScopeFromString(@"") == 0 && CKDatabaseScopeFromString(@"production") == 0);
		CHECK(CKContainerEnvironmentFromString(@"Production") == 1 && CKContainerEnvironmentFromString(@"PRODUCTION") == 1 && CKContainerEnvironmentFromString(nil) == 1);
		CHECK(CKContainerEnvironmentFromString(@"sandbox") == 2 && CKContainerEnvironmentFromString(@"") == 2);
		CHECK(CKServerEnvironmentFromString(@"iCloud1") == 1 && CKServerEnvironmentFromString(@"icloud1") == 1 && CKServerEnvironmentFromString(@"iCloud2") == 2 && CKServerEnvironmentFromString(@"iCloud3") == 3);
		CHECK(CKServerEnvironmentFromString(@"iCloud4") == 0 && CKServerEnvironmentFromString(@"Production") == 0 && CKServerEnvironmentFromString(@"") == 0 && CKServerEnvironmentFromString(nil) == 0);
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
