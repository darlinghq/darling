// CFLAGS: -Isrc/private-frameworks/EmailFoundation/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework EmailFoundation -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for EmailFoundation.framework (MRC). */

#if !defined(__LP64__)
#error "emailfoundation.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <EmailFoundation/EmailFoundation.h>
#include <dlfcn.h>
#include <mach-o/getsect.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "emailfoundation.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/EmailFoundation.framework/Versions/A/EmailFoundation";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_EFARC4NormallyDistributedRandomDouble", "_EFARC4NormallyDistributedRandomDoubleInRange", "_EFARC4NormallyDistributedRandomDoubleWithMinimum",
	"_EFArraysAreEqual", "_EFAtomicObjectLoad", "_EFAtomicObjectRelease", "_EFAtomicObjectReleaseIfIdentical", "_EFAtomicObjectSetIfIdentical",
	"_EFAtomicObjectSetIfNil", "_EFAtomicSetOnceObjectLoad", "_EFAtomicSetOnceObjectRelease", "_EFAttributedStringsAreEqual",
	"_EFBundleIdentifierForXPCConnection", "_EFComparatorFromSortDescriptors", "_EFContentProtectionDumpDiagnosticState",
	"_EFContentProtectionGetDeviceLockState", "_EFContentProtectionGetObservedState", "_EFContentProtectionSimulateState",
	"_EFContentProtectionStateDescription", "_EFContentProtectionValidateObservedStateIsUnlocked", "_EFCopyResponseDataForURLRequest", "_EFDataAreEqual",
	"_EFDecodeCacheableInstance", "_EFDefaultsKeyLogWithPII", "_EFDeviceUnlockedSinceBoot", "_EFDictionarysAreEqual", "_EFDirectionalLeftToRightMark",
	"_EFDirectionalRightToLeftMark", "_EFEmailMessageUTType", "_EFEncodeCacheableInstance", "_EFErrorDomain", "_EFFetchSignpostLog", "_EFFrameworkVersion",
	"_EFGetFileIsPurgeableFD", "_EFHEICImageUTType", "_EFInt64RangeMax", "_EFIsCustomerBuild", "_EFIsNotNull", "_EFIsNull", "_EFIsRunningUnitTests",
	"_EFIsSeedBuild", "_EFLogRegisterStateCaptureBlock", "_EFMarkFileAsPurgeable", "_EFMarkFileAsPurgeableFD", "_EFMurmurHash3Data", "_EFMurmurHash3Mix",
	"_EFMurmurHash3String", "_EFNonContainerizedHomeDirectory", "_EFNumbersAreEqual", "_EFObjectsAreEqual", "_EFPostUTF8FormData",
	"_EFPriorityDesignatorKey", "_EFProductName", "_EFProtectedDataAvailable", "_EFProtectedDataAvailableInState", "_EFPublicErrorInfoKey",
	"_EFRegisterContentProtectionObserver", "_EFRoundUnsignedInteger", "_EFSQLSchemaColumnNameRowID", "_EFSQLSchemaDatabaseNameMain",
	"_EFSQLStringForCollation", "_EFSQLStringForConflictResolution", "_EFSQLStringForOrderDirection", "_EFSQLVerboseDebugLoggingEnabled",
	"_EFSQLiteErrorDomain", "_EFSQLiteExtendedErrorCodeKey", "_EFSaveTailspin", "_EFSetsAreEqual", "_EFStringWithInt", "_EFStringWithInt64",
	"_EFStringWithUInt64", "_EFStringWithUnsignedInteger", "_EFStringsAreEqual", "_EFSystemBuildVersion", "_EFSystemVersion",
	"_EFUnregisterContentProtectionObserver", "_EFVerboseVersion", "_EFVerifyFileProtectionType", "_OBJC_CLASS_$_EFAutoBugCaptureReporter",
	"_OBJC_CLASS_$_EFBloomFilter", "_OBJC_CLASS_$_EFByteSet", "_OBJC_CLASS_$_EFCancelationToken", "_OBJC_CLASS_$_EFCoalescer",
	"_OBJC_CLASS_$_EFDeallocInvocationToken", "_OBJC_CLASS_$_EFDebouncer", "_OBJC_CLASS_$_EFDevice", "_OBJC_CLASS_$_EFFileCompression",
	"_OBJC_CLASS_$_EFFileLogger", "_OBJC_CLASS_$_EFFileWrapper", "_OBJC_CLASS_$_EFFuture", "_OBJC_CLASS_$_EFHTMLUtilities",
	"_OBJC_CLASS_$_EFImmediateScheduler", "_OBJC_CLASS_$_EFInt64Set", "_OBJC_CLASS_$_EFInvocationToken", "_OBJC_CLASS_$_EFLRUCache",
	"_OBJC_CLASS_$_EFLazyCache", "_OBJC_CLASS_$_EFLazyFuture", "_OBJC_CLASS_$_EFLinearFunction", "_OBJC_CLASS_$_EFListStateCapturer",
	"_OBJC_CLASS_$_EFLocked", "_OBJC_CLASS_$_EFMainThreadScheduler", "_OBJC_CLASS_$_EFManualCancelationToken", "_OBJC_CLASS_$_EFMeasuredObject",
	"_OBJC_CLASS_$_EFMutableBloomFilter", "_OBJC_CLASS_$_EFMutableByteSet", "_OBJC_CLASS_$_EFMutableIndexMap", "_OBJC_CLASS_$_EFMutableInt64Set",
	"_OBJC_CLASS_$_EFMutableOrderedDictionary", "_OBJC_CLASS_$_EFNSSetDifference", "_OBJC_CLASS_$_EFNetworkDomainUtilities",
	"_OBJC_CLASS_$_EFNetworkStatus", "_OBJC_CLASS_$_EFObservable", "_OBJC_CLASS_$_EFObserver", "_OBJC_CLASS_$_EFOperationQueueScheduler",
	"_OBJC_CLASS_$_EFOrderedCollectionGroupedInsertion", "_OBJC_CLASS_$_EFOrderedCollectionGroupedInsertionByObject", "_OBJC_CLASS_$_EFOrderedDictionary",
	"_OBJC_CLASS_$_EFPair", "_OBJC_CLASS_$_EFParenthesizedSQLExpression", "_OBJC_CLASS_$_EFPathComponent", "_OBJC_CLASS_$_EFPriorityDesignator",
	"_OBJC_CLASS_$_EFPrivacy", "_OBJC_CLASS_$_EFProcessTransaction", "_OBJC_CLASS_$_EFPromise", "_OBJC_CLASS_$_EFProtectedFile",
	"_OBJC_CLASS_$_EFProtectedFileGroup", "_OBJC_CLASS_$_EFQueryLogger", "_OBJC_CLASS_$_EFQueryStatistics", "_OBJC_CLASS_$_EFQueue",
	"_OBJC_CLASS_$_EFQueueScheduler", "_OBJC_CLASS_$_EFResource", "_OBJC_CLASS_$_EFResourcePool", "_OBJC_CLASS_$_EFSQLAggregateFunction",
	"_OBJC_CLASS_$_EFSQLAndExpression", "_OBJC_CLASS_$_EFSQLBetweenExpression", "_OBJC_CLASS_$_EFSQLBinaryExpression", "_OBJC_CLASS_$_EFSQLBinding",
	"_OBJC_CLASS_$_EFSQLBitExpression", "_OBJC_CLASS_$_EFSQLBlockValueSource", "_OBJC_CLASS_$_EFSQLCaseExpression", "_OBJC_CLASS_$_EFSQLColumn",
	"_OBJC_CLASS_$_EFSQLColumnExpression", "_OBJC_CLASS_$_EFSQLColumnSchema", "_OBJC_CLASS_$_EFSQLColumnValueSource", "_OBJC_CLASS_$_EFSQLConnection",
	"_OBJC_CLASS_$_EFSQLDeleteStatement", "_OBJC_CLASS_$_EFSQLDisqualifiedColumnExpression", "_OBJC_CLASS_$_EFSQLFunction",
	"_OBJC_CLASS_$_EFSQLGeneratorComparisonPredicateNode", "_OBJC_CLASS_$_EFSQLGeneratorCompoundPredicateNode", "_OBJC_CLASS_$_EFSQLIndexSchema",
	"_OBJC_CLASS_$_EFSQLIndexedColumnSchema", "_OBJC_CLASS_$_EFSQLInsertStatement", "_OBJC_CLASS_$_EFSQLLikeEscapedExpression",
	"_OBJC_CLASS_$_EFSQLNotExpression", "_OBJC_CLASS_$_EFSQLObjectPropertyMapper", "_OBJC_CLASS_$_EFSQLOrExpression", "_OBJC_CLASS_$_EFSQLOrderExpression",
	"_OBJC_CLASS_$_EFSQLPreparedStatement", "_OBJC_CLASS_$_EFSQLPropertyMapper", "_OBJC_CLASS_$_EFSQLQueryGenerator", "_OBJC_CLASS_$_EFSQLRow",
	"_OBJC_CLASS_$_EFSQLSchema", "_OBJC_CLASS_$_EFSQLSelectStatement", "_OBJC_CLASS_$_EFSQLTableRelationship", "_OBJC_CLASS_$_EFSQLTableSchema",
	"_OBJC_CLASS_$_EFSQLUpdateStatement", "_OBJC_CLASS_$_EFSQLUpsertStatement", "_OBJC_CLASS_$_EFSQLValueSource", "_OBJC_CLASS_$_EFSandboxedURLWrapper",
	"_OBJC_CLASS_$_EFScheduler", "_OBJC_CLASS_$_EFSchedulerTrampoline", "_OBJC_CLASS_$_EFSortDescriptor", "_OBJC_CLASS_$_EFStoppableScheduler",
	"_OBJC_CLASS_$_EFStringHash", "_OBJC_CLASS_$_EFWatchdog", "_OBJC_CLASS_$_EFXPCAlarm", "_OBJC_CLASS_$_EFXPCAlarmEvent",
	"_OBJC_CLASS_$_EFXPCAlarmScheduler", "_OBJC_CLASS_$__EFBackgroundProcessingAssertion", "_OBJC_CLASS_$__EFBlockObservable",
	"_OBJC_CLASS_$__EFBlockObserver", "_OBJC_CLASS_$__EFCancelationTokenImpl", "_OBJC_CLASS_$__EFCombineLatestObservable",
	"_OBJC_CLASS_$__EFCombineLatestObservableSubscription", "_OBJC_CLASS_$__EFConcatenatingObservable", "_OBJC_CLASS_$__EFConnectableObservable",
	"_OBJC_CLASS_$__EFContentProtectionObserverWrapper", "_OBJC_CLASS_$__EFDistinctUntilChangedObservable", "_OBJC_CLASS_$__EFGeneratorObservable",
	"_OBJC_CLASS_$__EFIdealTimerObservable", "_OBJC_CLASS_$__EFKeyValueObserverHandler", "_OBJC_CLASS_$__EFLRUCacheNode",
	"_OBJC_CLASS_$__EFManualObservable", "_OBJC_CLASS_$__EFMergingObservable", "_OBJC_CLASS_$__EFMutableIndexMapTuple", "_OBJC_CLASS_$__EFProtectedFile",
	"_OBJC_CLASS_$__EFReplayObservable", "_OBJC_CLASS_$__EFSQLAliasedExpression", "_OBJC_CLASS_$__EFSQLCharacterExpression",
	"_OBJC_CLASS_$__EFSQLDataBinding", "_OBJC_CLASS_$__EFSQLDistinctExpression", "_OBJC_CLASS_$__EFSQLDoubleBinding",
	"_OBJC_CLASS_$__EFSQLInsertStatementFirstValue", "_OBJC_CLASS_$__EFSQLInsertStatementFollowUpValue", "_OBJC_CLASS_$__EFSQLInsertStatementValue",
	"_OBJC_CLASS_$__EFSQLInt64Binding", "_OBJC_CLASS_$__EFSQLJoinExpression", "_OBJC_CLASS_$__EFSQLStringBinding", "_OBJC_CLASS_$__EFSamplingObservable",
	"_OBJC_CLASS_$__EFURLConnectionDelegate", "_OBJC_METACLASS_$_EFAutoBugCaptureReporter", "_OBJC_METACLASS_$_EFBloomFilter",
	"_OBJC_METACLASS_$_EFByteSet", "_OBJC_METACLASS_$_EFCancelationToken", "_OBJC_METACLASS_$_EFCoalescer", "_OBJC_METACLASS_$_EFDeallocInvocationToken",
	"_OBJC_METACLASS_$_EFDebouncer", "_OBJC_METACLASS_$_EFDevice", "_OBJC_METACLASS_$_EFFileCompression", "_OBJC_METACLASS_$_EFFileLogger",
	"_OBJC_METACLASS_$_EFFileWrapper", "_OBJC_METACLASS_$_EFFuture", "_OBJC_METACLASS_$_EFHTMLUtilities", "_OBJC_METACLASS_$_EFImmediateScheduler",
	"_OBJC_METACLASS_$_EFInt64Set", "_OBJC_METACLASS_$_EFInvocationToken", "_OBJC_METACLASS_$_EFLRUCache", "_OBJC_METACLASS_$_EFLazyCache",
	"_OBJC_METACLASS_$_EFLazyFuture", "_OBJC_METACLASS_$_EFLinearFunction", "_OBJC_METACLASS_$_EFListStateCapturer", "_OBJC_METACLASS_$_EFLocked",
	"_OBJC_METACLASS_$_EFMainThreadScheduler", "_OBJC_METACLASS_$_EFManualCancelationToken", "_OBJC_METACLASS_$_EFMeasuredObject",
	"_OBJC_METACLASS_$_EFMutableBloomFilter", "_OBJC_METACLASS_$_EFMutableByteSet", "_OBJC_METACLASS_$_EFMutableIndexMap",
	"_OBJC_METACLASS_$_EFMutableInt64Set", "_OBJC_METACLASS_$_EFMutableOrderedDictionary", "_OBJC_METACLASS_$_EFNSSetDifference",
	"_OBJC_METACLASS_$_EFNetworkDomainUtilities", "_OBJC_METACLASS_$_EFNetworkStatus", "_OBJC_METACLASS_$_EFObservable", "_OBJC_METACLASS_$_EFObserver",
	"_OBJC_METACLASS_$_EFOperationQueueScheduler", "_OBJC_METACLASS_$_EFOrderedCollectionGroupedInsertion",
	"_OBJC_METACLASS_$_EFOrderedCollectionGroupedInsertionByObject", "_OBJC_METACLASS_$_EFOrderedDictionary", "_OBJC_METACLASS_$_EFPair",
	"_OBJC_METACLASS_$_EFParenthesizedSQLExpression", "_OBJC_METACLASS_$_EFPathComponent", "_OBJC_METACLASS_$_EFPriorityDesignator",
	"_OBJC_METACLASS_$_EFPrivacy", "_OBJC_METACLASS_$_EFProcessTransaction", "_OBJC_METACLASS_$_EFPromise", "_OBJC_METACLASS_$_EFProtectedFile",
	"_OBJC_METACLASS_$_EFProtectedFileGroup", "_OBJC_METACLASS_$_EFQueryLogger", "_OBJC_METACLASS_$_EFQueryStatistics", "_OBJC_METACLASS_$_EFQueue",
	"_OBJC_METACLASS_$_EFQueueScheduler", "_OBJC_METACLASS_$_EFResource", "_OBJC_METACLASS_$_EFResourcePool", "_OBJC_METACLASS_$_EFSQLAggregateFunction",
	"_OBJC_METACLASS_$_EFSQLAndExpression", "_OBJC_METACLASS_$_EFSQLBetweenExpression", "_OBJC_METACLASS_$_EFSQLBinaryExpression",
	"_OBJC_METACLASS_$_EFSQLBinding", "_OBJC_METACLASS_$_EFSQLBitExpression", "_OBJC_METACLASS_$_EFSQLBlockValueSource",
	"_OBJC_METACLASS_$_EFSQLCaseExpression", "_OBJC_METACLASS_$_EFSQLColumn", "_OBJC_METACLASS_$_EFSQLColumnExpression",
	"_OBJC_METACLASS_$_EFSQLColumnSchema", "_OBJC_METACLASS_$_EFSQLColumnValueSource", "_OBJC_METACLASS_$_EFSQLConnection",
	"_OBJC_METACLASS_$_EFSQLDeleteStatement", "_OBJC_METACLASS_$_EFSQLDisqualifiedColumnExpression", "_OBJC_METACLASS_$_EFSQLFunction",
	"_OBJC_METACLASS_$_EFSQLGeneratorComparisonPredicateNode", "_OBJC_METACLASS_$_EFSQLGeneratorCompoundPredicateNode",
	"_OBJC_METACLASS_$_EFSQLIndexSchema", "_OBJC_METACLASS_$_EFSQLIndexedColumnSchema", "_OBJC_METACLASS_$_EFSQLInsertStatement",
	"_OBJC_METACLASS_$_EFSQLLikeEscapedExpression", "_OBJC_METACLASS_$_EFSQLNotExpression", "_OBJC_METACLASS_$_EFSQLObjectPropertyMapper",
	"_OBJC_METACLASS_$_EFSQLOrExpression", "_OBJC_METACLASS_$_EFSQLOrderExpression", "_OBJC_METACLASS_$_EFSQLPreparedStatement",
	"_OBJC_METACLASS_$_EFSQLPropertyMapper", "_OBJC_METACLASS_$_EFSQLQueryGenerator", "_OBJC_METACLASS_$_EFSQLRow", "_OBJC_METACLASS_$_EFSQLSchema",
	"_OBJC_METACLASS_$_EFSQLSelectStatement", "_OBJC_METACLASS_$_EFSQLTableRelationship", "_OBJC_METACLASS_$_EFSQLTableSchema",
	"_OBJC_METACLASS_$_EFSQLUpdateStatement", "_OBJC_METACLASS_$_EFSQLUpsertStatement", "_OBJC_METACLASS_$_EFSQLValueSource",
	"_OBJC_METACLASS_$_EFSandboxedURLWrapper", "_OBJC_METACLASS_$_EFScheduler", "_OBJC_METACLASS_$_EFSchedulerTrampoline",
	"_OBJC_METACLASS_$_EFSortDescriptor", "_OBJC_METACLASS_$_EFStoppableScheduler", "_OBJC_METACLASS_$_EFStringHash", "_OBJC_METACLASS_$_EFWatchdog",
	"_OBJC_METACLASS_$_EFXPCAlarm", "_OBJC_METACLASS_$_EFXPCAlarmEvent", "_OBJC_METACLASS_$_EFXPCAlarmScheduler",
	"_OBJC_METACLASS_$__EFBackgroundProcessingAssertion", "_OBJC_METACLASS_$__EFBlockObservable", "_OBJC_METACLASS_$__EFBlockObserver",
	"_OBJC_METACLASS_$__EFCancelationTokenImpl", "_OBJC_METACLASS_$__EFCombineLatestObservable",
	"_OBJC_METACLASS_$__EFCombineLatestObservableSubscription", "_OBJC_METACLASS_$__EFConcatenatingObservable",
	"_OBJC_METACLASS_$__EFConnectableObservable", "_OBJC_METACLASS_$__EFContentProtectionObserverWrapper",
	"_OBJC_METACLASS_$__EFDistinctUntilChangedObservable", "_OBJC_METACLASS_$__EFGeneratorObservable", "_OBJC_METACLASS_$__EFIdealTimerObservable",
	"_OBJC_METACLASS_$__EFKeyValueObserverHandler", "_OBJC_METACLASS_$__EFLRUCacheNode", "_OBJC_METACLASS_$__EFManualObservable",
	"_OBJC_METACLASS_$__EFMergingObservable", "_OBJC_METACLASS_$__EFMutableIndexMapTuple", "_OBJC_METACLASS_$__EFProtectedFile",
	"_OBJC_METACLASS_$__EFReplayObservable", "_OBJC_METACLASS_$__EFSQLAliasedExpression", "_OBJC_METACLASS_$__EFSQLCharacterExpression",
	"_OBJC_METACLASS_$__EFSQLDataBinding", "_OBJC_METACLASS_$__EFSQLDistinctExpression", "_OBJC_METACLASS_$__EFSQLDoubleBinding",
	"_OBJC_METACLASS_$__EFSQLInsertStatementFirstValue", "_OBJC_METACLASS_$__EFSQLInsertStatementFollowUpValue",
	"_OBJC_METACLASS_$__EFSQLInsertStatementValue", "_OBJC_METACLASS_$__EFSQLInt64Binding", "_OBJC_METACLASS_$__EFSQLJoinExpression",
	"_OBJC_METACLASS_$__EFSQLStringBinding", "_OBJC_METACLASS_$__EFSamplingObservable", "_OBJC_METACLASS_$__EFURLConnectionDelegate",
	"__DiagnosticStateDictionary", "__EFARC4NormallyDistributedRandomDouble", "__EFLocalizedString", "__EFLocalizedStringFromTable", "__EFRepairString",
	"__ef_log_EFNetworkStatus", "__ef_log_EFObservable", "__ef_log_EFProtectedFile", "__ef_log_EFSQLQueryGenerator", "__ef_xpc_activity_register",
	"_describableObjectForExpression", "_ef_xpc_activity_register", "_ef_xpc_activity_register_withcriteria", "_ef_xpc_activity_run_if_necessary",
	"_kEFSQLQueryGeneratorAdditionalMapperSpecialKey", "_operatorDescriptionForPredicate", "_test_setUse32BitMurmurHash3",
	"_test_unsetUse32BitMurmurHash3",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"EFDefaultsKeyLogWithPII", "LogWithPII"}, {"EFDirectionalLeftToRightMark", "\xe2\x80\x8e"}, {"EFDirectionalRightToLeftMark", "\xe2\x80\x8f"},
	{"EFEmailMessageUTType", "com.apple.mail.email"}, {"EFErrorDomain", "EFErrorDomain"}, {"EFHEICImageUTType", "public.heic"},
	{"EFPriorityDesignatorKey", "EFThreadPriorityDesignator"}, {"EFPublicErrorInfoKey", "EFPublicErrorInfoKey"}, {"EFSQLSchemaColumnNameRowID", "ROWID"},
	{"EFSQLSchemaDatabaseNameMain", "main"}, {"EFSQLiteErrorDomain", "EFSQLiteErrorDomain"},
	{"EFSQLiteExtendedErrorCodeKey", "EFSQLiteExtendedErrorCodeKey"}, {"kEFSQLQueryGeneratorAdditionalMapperSpecialKey", "additionalMapper"},
};

static const char *const kFunctions[] = {
	"EFARC4NormallyDistributedRandomDouble", "EFARC4NormallyDistributedRandomDoubleInRange", "EFARC4NormallyDistributedRandomDoubleWithMinimum",
	"EFAtomicObjectLoad", "EFAtomicObjectRelease", "EFAtomicObjectReleaseIfIdentical", "EFAtomicObjectSetIfIdentical",
	"EFAtomicObjectSetIfNil", "EFAtomicSetOnceObjectLoad", "EFAtomicSetOnceObjectRelease", "EFAttributedStringsAreEqual",
	"EFBundleIdentifierForXPCConnection", "EFComparatorFromSortDescriptors", "EFContentProtectionDumpDiagnosticState",
	"EFContentProtectionGetDeviceLockState", "EFContentProtectionGetObservedState", "EFContentProtectionSimulateState",
	"EFContentProtectionStateDescription", "EFContentProtectionValidateObservedStateIsUnlocked", "EFCopyResponseDataForURLRequest", "EFDataAreEqual",
	"EFDecodeCacheableInstance", "EFDeviceUnlockedSinceBoot", "EFDictionarysAreEqual", "EFEncodeCacheableInstance", "EFFetchSignpostLog",
	"EFFrameworkVersion", "EFGetFileIsPurgeableFD", "EFIsCustomerBuild", "EFIsRunningUnitTests", "EFIsSeedBuild",
	"EFLogRegisterStateCaptureBlock", "EFMarkFileAsPurgeable", "EFMarkFileAsPurgeableFD", "EFMurmurHash3Data", "EFMurmurHash3Mix", "EFMurmurHash3String",
	"EFNumbersAreEqual", "EFPostUTF8FormData", "EFProductName", "EFProtectedDataAvailable",
	"EFProtectedDataAvailableInState", "EFRegisterContentProtectionObserver", "EFRoundUnsignedInteger", "EFSQLStringForCollation",
	"EFSQLStringForConflictResolution", "EFSQLStringForOrderDirection", "EFSQLVerboseDebugLoggingEnabled", "EFSaveTailspin", "EFSetsAreEqual",
	"EFStringWithInt", "EFStringWithInt64", "EFStringWithUInt64", "EFStringWithUnsignedInteger", "EFSystemBuildVersion",
	"EFSystemVersion", "EFUnregisterContentProtectionObserver", "EFVerboseVersion", "EFVerifyFileProtectionType", "_DiagnosticStateDictionary",
	"_EFARC4NormallyDistributedRandomDouble", "_EFRepairString", "_ef_log_EFNetworkStatus",
	"_ef_log_EFObservable", "_ef_log_EFProtectedFile", "_ef_log_EFSQLQueryGenerator", "_ef_xpc_activity_register", "describableObjectForExpression",
	"ef_xpc_activity_register", "ef_xpc_activity_register_withcriteria", "ef_xpc_activity_run_if_necessary", "operatorDescriptionForPredicate",
	"test_setUse32BitMurmurHash3", "test_unsetUse32BitMurmurHash3",
};

// Constants: data in __TEXT,__const with the bytes that macOS 26.7.3 has.
static const struct { const char *name; size_t size; unsigned long long bytes; } kConstants[] = {
	{"EFInt64RangeMax", 8, 0x8000000000000000ULL},
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 133,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int dup2_eintr(int a, int b) { int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc; }
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 3 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

static int check_nsstring(void *h, const void *fbase, const char *sym, const char *expected_utf8)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	NSString *val = *(NSString * const *)p, *exp = [NSString stringWithUTF8String:expected_utf8];
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!val || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:exp] ||
	    dladdr((const void *)val, &di) == 0 || di.dli_fbase != fbase) { fprintf(stderr, "FAIL nsstring %s\n", sym); return 1; }
	return 0;
}

static int count_substr(const char *hay, const char *needle) {
	int n = 0; size_t nl = strlen(needle);
	for (const char *p = hay; nl > 0 && (p = strstr(p, needle)) != NULL; p += nl) ++n;
	return n;
}

static int check_fwd_pipe(id target, SEL sel, int is_direct, const char *cname)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0, after1 = 0, after2 = 0, rfail = 0;
	void *ret1 = (void *)(uintptr_t)0x1, *ret2 = (void *)(uintptr_t)0x1;
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { fprintf(stderr, "FAIL sig %s\n", cname); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { fprintf(stderr, "FAIL inv %s\n", cname); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd); if (pfd[0] >= 0) close(pfd[0]); if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", cname); return 1;
	}
	close(pfd[1]);
	@try {
		[inv setReturnValue:&ret1]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after1 = errno; [inv getReturnValue:&ret1]; }
		else { ret1 = (void *)[target performSelector:sel]; after1 = errno; }
		[inv setReturnValue:&ret2]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after2 = errno; [inv getReturnValue:&ret2]; }
		else { ret2 = (void *)[target performSelector:sel]; after2 = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr); clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char cap[4096] = {0}, chunk[4096]; size_t total = 0;
	if (rrc >= 0) {
		for (;;) {
			ssize_t n = read(pfd[0], chunk, sizeof(chunk));
			if (n < 0) { if (errno == EINTR) continue; rfail = 1; break; }
			if (n == 0) break;
			if (total < sizeof(cap) - 1) {
				size_t take = (size_t)n < (sizeof(cap) - 1) - total ? (size_t)n : (sizeof(cap) - 1) - total;
				memcpy(cap + total, chunk, take); total += take; cap[total] = '\0';
			}
		}
	}
	close(pfd[0]);
	char tag[256]; snprintf(tag, sizeof(tag), "Stub called: %s in %s\n", sel_getName(sel), cname);
	int hits = count_substr(cap, tag);
	if (rrc < 0 || rfail || threw || ret1 != NULL || ret2 != NULL ||
	    (is_direct && (after1 != EACCES || after2 != EACCES)) || hits != 2) {
		fprintf(stderr, "FAIL pipe %s dir=%d hits=%d threw=%d ret=%p/%p errno=%d/%d\n", tag, is_direct, hits, threw, ret1, ret2, after1, after2);
		return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int sfd = -1, threw = 0, after = 0;
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { close(sfd); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { close(sfd); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1; [inv setReturnValue:&ret];
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO), rerr = errno;
	close(sfd);
	if (rrc < 0) { printf("FAIL closed %s restore errno=%d\n", label, rerr); fflush(stdout); return 1; }
	if (threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL closed %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"EFDeallocInvocationToken", "EFInvocationToken"},
	{"EFFileWrapper", "NSFileWrapper"},
	{"EFLazyFuture", "EFFuture"},
	{"EFMainThreadScheduler", "EFQueueScheduler"},
	{"EFMutableBloomFilter", "EFBloomFilter"},
	{"EFMutableByteSet", "EFByteSet"},
	{"EFMutableInt64Set", "EFInt64Set"},
	{"EFMutableOrderedDictionary", "EFOrderedDictionary"},
	{"EFSQLBetweenExpression", "EFPair"},
	{"EFSQLBlockValueSource", "EFSQLValueSource"},
	{"EFSQLColumnValueSource", "EFSQLValueSource"},
	{"EFSQLDisqualifiedColumnExpression", "EFSQLColumnExpression"},
	{"EFSortDescriptor", "NSSortDescriptor"},
	{"_EFBlockObservable", "EFObservable"},
	{"_EFBlockObserver", "EFObserver"},
	{"_EFCancelationTokenImpl", "EFInvocationToken"},
	{"_EFCombineLatestObservable", "EFObservable"},
	{"_EFConcatenatingObservable", "EFObservable"},
	{"_EFConnectableObservable", "EFObservable"},
	{"_EFDistinctUntilChangedObservable", "EFObservable"},
	{"_EFGeneratorObservable", "EFObservable"},
	{"_EFIdealTimerObservable", "EFObservable"},
	{"_EFManualObservable", "EFObservable"},
	{"_EFReplayObservable", "EFObservable"},
	{"_EFSQLDataBinding", "EFSQLBinding"},
	{"_EFSQLDoubleBinding", "EFSQLBinding"},
	{"_EFSQLInsertStatementFirstValue", "_EFSQLInsertStatementValue"},
	{"_EFSQLInsertStatementFollowUpValue", "_EFSQLInsertStatementValue"},
	{"_EFSQLInt64Binding", "EFSQLBinding"},
	{"_EFSQLStringBinding", "EFSQLBinding"},
	{"_EFSamplingObservable", "EFObservable"},
};

static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	id inst = [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"efPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"efPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"efPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"efPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"efClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"efClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"efClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"efClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

static int seenByOwner;
/* Observes itself and drops the token in -dealloc. */
@interface TokenOwner : NSObject { EFCancelationToken *_token; }
@property (nonatomic, copy) NSString *k;
@end
@implementation TokenOwner
- (instancetype)init
{
	if ((self = [super init])) @autoreleasepool {
		_token = [[self ef_observeKeyPath:@"k" options:NSKeyValueObservingOptionNew autoCancelToken:YES usingBlock:^(__unused NSDictionary *change) { ++seenByOwner; }] retain];
	}
	return self;
}
- (void)dealloc
{
	[_token release];
	self.k = @"late";
	[_k release];
	[super dealloc];
}
@end

/* Changes seen while a token lives, is added to another one, is dropped, or is cancelled. */
static int check_observing(void)
{
	NSMutableDictionary *object = [NSMutableDictionary dictionary]; __block int seen = 0; __block id last = nil; int f = 0;
	void (^block)(NSDictionary *) = ^(NSDictionary *change) { ++seen; last = change[NSKeyValueChangeNewKey]; };
	EFCancelationToken *all = [EFCancelationToken new];
	@autoreleasepool { [all addCancelable:[object ef_observeKeyPath:@"k" options:NSKeyValueObservingOptionNew autoCancelToken:YES usingBlock:block]]; }
	[object setValue:@1 forKey:@"k"];
	if (seen != 1 || ![last isEqual:@1]) { fprintf(stderr, "FAIL change not seen\n"); ++f; }
	[all cancel]; [object setValue:@2 forKey:@"k"];
	if (seen != 1) { fprintf(stderr, "FAIL seen after cancel\n"); ++f; }
	@autoreleasepool { [all addCancelable:[object ef_observeKeyPath:@"k" options:NSKeyValueObservingOptionNew autoCancelToken:YES usingBlock:block]]; }
	EFCancelationToken *more;
	@autoreleasepool { more = [[object ef_observeKeyPath:@"k" options:NSKeyValueObservingOptionNew autoCancelToken:YES usingBlock:block] retain]; }
	[all addCancelable:more]; [more release]; // not in a pool: only the token may keep it
	[all release]; [object setValue:@3 forKey:@"k"];
	if (seen != 1) { fprintf(stderr, "FAIL seen after the token is gone\n"); ++f; }
	EFCancelationToken *kept;
	@autoreleasepool { kept = [[object ef_observeKeyPath:@"k" options:NSKeyValueObservingOptionNew autoCancelToken:NO usingBlock:block] retain]; }
	[kept release]; [object setValue:@4 forKey:@"k"];
	if (seen != 2) { fprintf(stderr, "FAIL observation without auto cancel ended\n"); ++f; }
	@autoreleasepool { [[kept retain] cancel]; } // the object still has it
	[object setValue:@5 forKey:@"k"];
	if (seen != 2) { fprintf(stderr, "FAIL seen after cancel without auto cancel\n"); ++f; }
	[kept cancel]; [kept release];
	__block EFCancelationToken *inside; __block int calls = 0;
	@autoreleasepool { inside = [object ef_observeKeyPath:@"k" options:NSKeyValueObservingOptionNew autoCancelToken:NO usingBlock:^(__unused NSDictionary *change) { ++calls; [inside cancel]; }]; }
	[object setValue:@6 forKey:@"k"]; [object setValue:@7 forKey:@"k"];
	if (calls != 1) { fprintf(stderr, "FAIL cancel in the block: %d calls\n", calls); ++f; }
	EFCancelationToken *late;
	@autoreleasepool {
		TokenOwner *owner = [TokenOwner new]; owner.k = @"early"; [owner release];
		NSMutableDictionary *gone = [NSMutableDictionary new];
		late = [[gone ef_observeKeyPath:@"k" options:0 autoCancelToken:NO usingBlock:block] retain]; [gone release];
	}
	[late cancel]; [late release]; // its object is gone
	BOOL raised = NO;
	@autoreleasepool { // an array cannot be observed; the token must not try to end that
		@try { [@[] ef_observeKeyPath:@"k" options:0 autoCancelToken:YES usingBlock:block]; } @catch (NSException *exception) { raised = YES; }
	}
	if (!raised) { fprintf(stderr, "FAIL array observed\n"); ++f; }
	NSObject *holder = [NSObject new]; // its token goes with its other associated objects
	@autoreleasepool { objc_setAssociatedObject(holder, &seenByOwner, [holder ef_observeKeyPath:@"description" options:0 autoCancelToken:YES usingBlock:block], OBJC_ASSOCIATION_RETAIN); }
	[holder release];
	if (seenByOwner != 1) { fprintf(stderr, "FAIL owner of its token: %d changes\n", seenByOwner); ++f; }
	return f;
}

static int check_locked(void)
{
	NSMutableArray *object = [NSMutableArray array];
	EFLocked *locked = [[NSClassFromString(@"EFLocked") alloc] initWithObject:object], *empty = [[NSClassFromString(@"EFLocked") alloc] initWithObject:nil];
	int f = 0;
	if ([locked getObject] != object || [empty getObject]) { fprintf(stderr, "FAIL locked object\n"); ++f; }
	dispatch_apply(100, dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^(size_t i) {
		[locked performWhileLocked:^(NSMutableArray *outer) {
			[locked performWhileLocked:^(NSMutableArray *inner) { if (inner == outer) [inner addObject:@(i)]; }];
		}];
	});
	if (object.count != 100) { fprintf(stderr, "FAIL changes under the lock: %lu\n", (unsigned long)object.count); ++f; }
	[locked release]; [empty release];
	return f;
}

static int check_schedulers(void)
{
	Class cls = NSClassFromString(@"EFScheduler");
	dispatch_queue_t queue = dispatch_queue_create("test", DISPATCH_QUEUE_SERIAL);
	static char key;
	dispatch_queue_set_specific(queue, &key, &key, NULL);
	__block int f = 0;
	__block BOOL ran = NO;
	[[cls mainThreadScheduler] performSyncBlock:^{ ran = NSThread.isMainThread; }];
	if (!ran) { fprintf(stderr, "FAIL sync on the main thread\n"); ++f; }
	ran = NO;
	[[cls dispatchQueueSchedulerWithQueue:queue] performSyncBlock:^{ ran = dispatch_get_specific(&key) == &key; }];
	if (!ran) { fprintf(stderr, "FAIL sync on a queue\n"); ++f; }
	dispatch_group_t group = dispatch_group_create();
	NSMutableArray *order = [NSMutableArray array];
	EFScheduler *serial = [cls serialDispatchQueueSchedulerWithName:@"serial" qualityOfService:NSQualityOfServiceUtility];
	EFScheduler *namedSerial = [cls serialDispatchQueueSchedulerWithName:@"named-serial"];
	EFScheduler *plain = [cls serialDispatchQueueSchedulerWithName:nil qualityOfService:NSQualityOfServiceDefault];
	EFScheduler *unnamedSerial = [cls serialDispatchQueueSchedulerWithName:nil];
	NSMutableArray *namedOrder = [NSMutableArray array];
	__block BOOL namedLabelOK = NO;
	for (int i = 0; i < 50; ++i) { dispatch_group_enter(group); [serial performBlock:^{ [order addObject:@(i)]; dispatch_group_leave(group); }]; }
	if (![namedSerial isKindOfClass:cls]) {
		fprintf(stderr, "FAIL no named serial scheduler\n"); ++f;
	} else {
		for (int i = 0; i < 20; ++i) {
			dispatch_group_enter(group);
			[namedSerial performBlock:^{
				if (i == 0) namedLabelOK = strcmp(dispatch_queue_get_label(DISPATCH_CURRENT_QUEUE_LABEL), "named-serial") == 0;
				[namedOrder addObject:@(i)];
				dispatch_group_leave(group);
			}];
		}
	}
	for (EFScheduler *scheduler in @[plain ?: (id)@"", unnamedSerial ?: (id)@"", [cls globalAsyncScheduler] ?: (id)@""]) {
		if (![scheduler isKindOfClass:cls]) { fprintf(stderr, "FAIL no scheduler\n"); ++f; continue; }
		dispatch_group_enter(group);
		[scheduler performBlock:^{ if (NSThread.isMainThread) abort(); dispatch_group_leave(group); }];
	}
	if (dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC))) { fprintf(stderr, "FAIL blocks did not run\n"); ++f; }
	for (int i = 0; i < 50; ++i) if ((int)order.count != 50 || [order[i] intValue] != i) { fprintf(stderr, "FAIL order of a serial scheduler\n"); ++f; break; }
	if ([namedSerial isKindOfClass:cls]) {
		if (!namedLabelOK) { fprintf(stderr, "FAIL label of named serial scheduler\n"); ++f; }
		for (int i = 0; i < 20; ++i) if ((int)namedOrder.count != 20 || [namedOrder[i] intValue] != i) { fprintf(stderr, "FAIL order of named serial scheduler\n"); ++f; break; }
	}
	ran = NO;
	[[cls mainThreadScheduler] performBlock:^{ ran = NSThread.isMainThread; }];
	if (ran) { fprintf(stderr, "FAIL block on the main thread ran at once\n"); ++f; }
	for (int i = 0; i < 100 && !ran; ++i) [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
	if (!ran) { fprintf(stderr, "FAIL block on the main thread\n"); ++f; }
	dispatch_release(group); dispatch_release(queue);
	return f;
}

@interface DeallocCountingObserver : NSObject {
	int *_deallocCount;
	NSMutableArray *_results;
	int _completions;
	int _failures;
	NSError *_lastError;
	BOOL _sawNilError;
}
@end
@implementation DeallocCountingObserver
- (instancetype)initWithDeallocCount:(int *)count
{
	if ((self = [super init])) {
		_deallocCount = count;
		_results = [NSMutableArray new];
	}
	return self;
}
- (void)observerDidReceiveResult:(id)result { [_results addObject:result ?: [NSNull null]]; }
- (void)observerDidComplete { ++_completions; }
- (void)observerDidFailWithError:(NSError *)error
{
	++_failures;
	[_lastError release];
	_lastError = [error retain];
	if (!error) _sawNilError = YES;
}
- (NSArray *)results { return _results; }
- (int)completions { return _completions; }
- (int)failures { return _failures; }
- (NSError *)lastError { return _lastError; }
- (BOOL)sawNilError { return _sawNilError; }
- (void)dealloc
{
	if (_deallocCount) ++(*_deallocCount);
	[_results release];
	[_lastError release];
	[super dealloc];
}
@end

static id make_stack_block_observer(NSMutableArray *sink, int tag)
{
	return [EFObserver observerWithResultBlock:^(id result) {
		[sink addObject:[NSString stringWithFormat:@"%d:%@", tag, result]];
	}];
}

static void scrub_stack(void)
{
	volatile char buf[512];
	for (size_t i = 0; i < sizeof(buf); ++i) buf[i] = (char)0xA5;
}

static int check_observable_observer(void)
{
	int f = 0;
	NSMutableArray *stackSink = [NSMutableArray array];
	id stackObs = make_stack_block_observer(stackSink, 7);
	scrub_stack();
	if (![stackObs isKindOfClass:[EFObserver class]] || ![stackObs isKindOfClass:[_EFBlockObserver class]]) {
		fprintf(stderr, "FAIL EFObserver class\n"); ++f;
	}
	[stackObs observerDidReceiveResult:@"hi"];
	[stackObs observerDidComplete];
	[stackObs observerDidReceiveResult:@"ignored"];
	if (![stackSink isEqual:(@[@"7:hi"])]) { fprintf(stderr, "FAIL stack block observer\n"); ++f; }

	__block int compCount = 0, failCount = 0;
	__block NSError *seenErr = nil;
	NSMutableArray *vals = [NSMutableArray array];
	id fullObs = [EFObserver observerWithResultBlock:^(id result) {
		[vals addObject:result ?: [NSNull null]];
	} completionBlock:^{
		++compCount;
	} failureBlock:^(NSError *error) {
		++failCount;
		seenErr = error;
	}];
	[fullObs observerDidReceiveResult:@1];
	[fullObs observerDidReceiveResult:nil];
	[fullObs observerDidComplete];
	[fullObs observerDidComplete];
	[fullObs observerDidFailWithError:[NSError errorWithDomain:@"d" code:1 userInfo:nil]];
	[fullObs observerDidReceiveResult:@2];
	if (![vals isEqual:(@[@1, [NSNull null]])] || compCount != 1 || failCount != 0 || seenErr != nil) {
		fprintf(stderr, "FAIL EFObserver completion lifecycle\n"); ++f;
	}

	__block int fComp = 0, fFail = 0;
	__block NSError *fErr = nil;
	NSError *boom = [NSError errorWithDomain:@"EFTest" code:42 userInfo:nil];
	id failObs = [EFObserver observerWithResultBlock:nil completionBlock:^{ ++fComp; } failureBlock:^(NSError *error) { ++fFail; fErr = error; }];
	[failObs observerDidReceiveResult:@"noop"];
	[failObs observerDidFailWithError:boom];
	[failObs observerDidFailWithError:boom];
	[failObs observerDidComplete];
	if (fComp != 0 || fFail != 1 || fErr != boom) { fprintf(stderr, "FAIL EFObserver failure lifecycle\n"); ++f; }

	__block id reentrantObs = nil;
	__block int reentrantResults = 0, reentrantCompletions = 0;
	reentrantObs = [EFObserver observerWithResultBlock:^(__unused id result) {
		++reentrantResults;
		[reentrantObs observerDidComplete];
	} completionBlock:^{
		++reentrantCompletions;
	} failureBlock:nil];
	[reentrantObs observerDidReceiveResult:@"a"];
	[reentrantObs observerDidReceiveResult:@"b"];
	if (reentrantResults != 1 || reentrantCompletions != 1) { fprintf(stderr, "FAIL EFObserver reentrant complete\n"); ++f; }

	id rawBlockObs = [[_EFBlockObserver new] autorelease];
	[rawBlockObs observerDidReceiveResult:@"x"];
	[rawBlockObs observerDidComplete];
	[rawBlockObs observerDidFailWithError:nil];

	id subject = [EFObservable observableObserver];
	if (![subject isKindOfClass:[EFObservable class]] || ![subject isKindOfClass:[_EFManualObservable class]]) {
		fprintf(stderr, "FAIL observableObserver class\n"); ++f;
	}
	EFCancelationToken *nilTok = [subject subscribe:nil];
	if (![nilTok isKindOfClass:[EFCancelationToken class]]) { fprintf(stderr, "FAIL subscribe:nil\n"); ++f; }
	[nilTok cancel];

	int deallocA = 0, deallocB = 0;
	__block int activeCompletions = 0;
	NSMutableArray *order = [NSMutableArray array];
	EFCancelationToken *tok1 = nil, *tok2 = nil;
	@autoreleasepool {
		DeallocCountingObserver *obsA = [[[DeallocCountingObserver alloc] initWithDeallocCount:&deallocA] autorelease];
		DeallocCountingObserver *obsB = [[[DeallocCountingObserver alloc] initWithDeallocCount:&deallocB] autorelease];
		tok1 = [[subject subscribe:obsA] retain];
		tok2 = [[subject subscribe:obsA] retain]; // same observer twice
		(void)[subject subscribe:obsB]; // ignored token: subscription stays active
		[subject subscribe:[EFObserver observerWithResultBlock:^(id result) { [order addObject:result]; } completionBlock:^{ ++activeCompletions; } failureBlock:nil]];
		[subject observerDidReceiveResult:@"r1"];
		[tok1 cancel]; // cancels only first subscription of obsA
		[tok1 cancel]; // double cancel is safe
		[subject observerDidReceiveResult:@"r2"];
		[tok2 cancel];
		[subject observerDidReceiveResult:@"r3"];
		if (![[obsA results] isEqual:(@[@"r1", @"r1", @"r2"])] || ![[obsB results] isEqual:(@[@"r1", @"r2", @"r3"])] || ![order isEqual:(@[@"r1", @"r2", @"r3"])]) {
			fprintf(stderr, "FAIL manual observable fanout/cancel\n"); ++f;
		}
	}
	[tok1 release]; [tok2 release];
	if (deallocA != 1 || deallocB != 0 || activeCompletions != 0) {
		fprintf(stderr, "FAIL observer lifetime before complete: A=%d B=%d comp=%d\n", deallocA, deallocB, activeCompletions); ++f;
	}
	[subject observerDidComplete];
	if (deallocB != 1 || activeCompletions != 1) {
		fprintf(stderr, "FAIL active observer complete/release: B=%d comp=%d\n", deallocB, activeCompletions); ++f;
	}

	int lateCompDealloc = 0;
	@autoreleasepool {
		DeallocCountingObserver *late = [[[DeallocCountingObserver alloc] initWithDeallocCount:&lateCompDealloc] autorelease];
		EFCancelationToken *lateTok = [subject subscribe:late];
		if (![lateTok isKindOfClass:[EFCancelationToken class]] || [late completions] != 1 || [late failures] != 0) {
			fprintf(stderr, "FAIL late subscriber after complete\n"); ++f;
		}
	}
	if (lateCompDealloc != 1) { fprintf(stderr, "FAIL late subscriber retained after complete\n"); ++f; }

	// Active and late failure delivery with both non-nil and nil errors
	id failSubj = [EFObservable observableObserver];
	int activeFailDealloc = 0;
	__block int activeFailSeen = 0;
	__block NSError *activeFailErr = nil;
	@autoreleasepool {
		DeallocCountingObserver *activeFail = [[[DeallocCountingObserver alloc] initWithDeallocCount:&activeFailDealloc] autorelease];
		[failSubj subscribe:activeFail];
		[failSubj subscribe:[EFObserver observerWithResultBlock:nil completionBlock:nil failureBlock:^(NSError *error) {
			++activeFailSeen; activeFailErr = error;
		}]];
		[failSubj observerDidFailWithError:boom];
		if ([activeFail failures] != 1 || [activeFail lastError] != boom || [activeFail completions] != 0) {
			fprintf(stderr, "FAIL active subscriber fail\n"); ++f;
		}
	}
	if (activeFailDealloc != 1 || activeFailSeen != 1 || activeFailErr != boom) {
		fprintf(stderr, "FAIL active subscriber fail release/notify: d=%d s=%d\n", activeFailDealloc, activeFailSeen); ++f;
	}
	[failSubj observerDidComplete];
	DeallocCountingObserver *lateFail = [[DeallocCountingObserver alloc] initWithDeallocCount:NULL];
	[failSubj subscribe:lateFail];
	if ([lateFail failures] != 1 || [lateFail lastError] != boom || [lateFail completions] != 0) {
		fprintf(stderr, "FAIL late subscriber after fail\n"); ++f;
	}
	[lateFail release];

	id nilFailSubj = [EFObservable observableObserver];
	[nilFailSubj observerDidFailWithError:nil];
	DeallocCountingObserver *lateNilFail = [[DeallocCountingObserver alloc] initWithDeallocCount:NULL];
	[nilFailSubj subscribe:lateNilFail];
	if ([lateNilFail failures] != 1 || ![lateNilFail sawNilError] || [lateNilFail completions] != 0) {
		fprintf(stderr, "FAIL late subscriber after nil fail\n"); ++f;
	}
	[lateNilFail release];

	// Reentrant cancel during result and terminal delivery + result released during fanout
	id reSubj = [EFObservable observableObserver];
	__block EFCancelationToken *secondTok = nil;
	__block int firstSeen = 0, secondSeen = 0;
	[reSubj subscribe:[EFObserver observerWithResultBlock:^(__unused id result) {
		++firstSeen;
		[secondTok cancel];
	}]];
	secondTok = [[reSubj subscribe:[EFObserver observerWithResultBlock:^(__unused id result) {
		++secondSeen;
	}]] retain];
	[reSubj observerDidReceiveResult:@"go"];
	[secondTok release];
	if (firstSeen != 1 || secondSeen != 0) { fprintf(stderr, "FAIL reentrant cancel: first=%d second=%d\n", firstSeen, secondSeen); ++f; }

	id reTerm = [EFObservable observableObserver];
	__block EFCancelationToken *termTok2 = nil;
	__block int term1 = 0, term2 = 0;
	[reTerm subscribe:[EFObserver observerWithResultBlock:nil completionBlock:^{ ++term1; [termTok2 cancel]; } failureBlock:nil]];
	termTok2 = [[reTerm subscribe:[EFObserver observerWithResultBlock:nil completionBlock:^{ ++term2; } failureBlock:nil]] retain];
	[reTerm observerDidComplete];
	[termTok2 release];
	if (term1 != 1 || term2 != 0) { fprintf(stderr, "FAIL reentrant cancel on complete: %d/%d\n", term1, term2); ++f; }

	id releaseSubj = [EFObservable observableObserver];
	__block NSMutableString *ephemeralPayload = [[NSMutableString alloc] initWithString:@"payload-alive"];
	__block BOOL secondReadOK = NO;
	[releaseSubj subscribe:[EFObserver observerWithResultBlock:^(__unused id result) {
		[ephemeralPayload release];
		ephemeralPayload = nil;
	}]];
	[releaseSubj subscribe:[EFObserver observerWithResultBlock:^(id result) {
		secondReadOK = [result isEqual:@"payload-alive"];
	}]];
	[releaseSubj observerDidReceiveResult:ephemeralPayload];
	if (!secondReadOK) { fprintf(stderr, "FAIL payload UAF across observers\n"); ++f; }

	// Concurrent subscribe/deliver/cancel/complete stress test
	id concSubj = [EFObservable observableObserver];
	dispatch_apply(32, dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^(size_t i) {
		@autoreleasepool {
			EFCancelationToken *t = [concSubj subscribe:[EFObserver observerWithResultBlock:^(__unused id r) {} completionBlock:^{} failureBlock:nil]];
			[concSubj observerDidReceiveResult:@(i)];
			if ((i & 1) == 0) [t cancel];
			if (i == 16) [concSubj observerDidComplete];
		}
	});
	[concSubj observerDidComplete];

	// Dropping subject + uncancelled token without completion frees observer (no retain cycle)
	int cycleDealloc = 0;
	@autoreleasepool {
		id ephemeral = [EFObservable observableObserver];
		DeallocCountingObserver *obs = [[[DeallocCountingObserver alloc] initWithDeallocCount:&cycleDealloc] autorelease];
		EFCancelationToken *keptTok = [[ephemeral subscribe:obs] retain];
		[keptTok release];
	}
	if (cycleDealloc != 1) { fprintf(stderr, "FAIL retain cycle on uncancelled observable: %d\n", cycleDealloc); ++f; }

	EFCancelationToken *baseTok = [[[EFObservable new] autorelease] subscribe:nil];
	if (![baseTok isKindOfClass:[EFCancelationToken class]]) { fprintf(stderr, "FAIL base EFObservable subscribe\n"); ++f; }
	return f;
}

static int check_mail_start(void)
{
	int f = 0;
	NSArray *list = @[@"a", @"bb", @"cc"];
	if (![list respondsToSelector:@selector(ef_firstObjectPassingTest:)] ||
	    ![[list ef_firstObjectPassingTest:^BOOL(id object) { return [object length] == 2; }] isEqual:@"bb"] ||
	    [list ef_firstObjectPassingTest:^BOOL(id object) { return [object length] == 3; }] != nil) {
		fprintf(stderr, "FAIL ef_firstObjectPassingTest:\n"); return 1;
	}
	Class debouncerClass = NSClassFromString(@"EFDebouncer");
	if (![debouncerClass instancesRespondToSelector:@selector(debounceResult:)]) {
		fprintf(stderr, "FAIL EFDebouncer\n"); return 1;
	}
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	__block int calls = 0;
	__block id seen = nil;
	EFDebouncer *debouncer = [[debouncerClass alloc] initWithTimeInterval:0.2 scheduler:[NSClassFromString(@"EFScheduler") globalAsyncScheduler] startAfter:NO block:^(id result) {
		++calls; seen = [result retain]; dispatch_semaphore_signal(done);
	}];
	[debouncer debounceResult:@"first"];
	[debouncer debounceResult:@"last"];
	if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) != 0 ||
	    dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC / 2)) == 0 || calls != 1 || ![seen isEqual:@"last"]) {
		fprintf(stderr, "FAIL debounceResult: %d\n", calls); ++f;
	}
	[seen release];
	[debouncer release];
	id observable = [[NSClassFromString(@"_EFManualObservable") new] autorelease];
	if (![observable respondsToSelector:@selector(replay:)] || [observable replay:1] != observable) {
		fprintf(stderr, "FAIL replay:\n"); ++f;
	}
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		id made = [NSClassFromString(@"EFDebouncer") alloc];
		if ([made performSelector:NSSelectorFromString(@"initWithDarling:test:") withObject:nil withObject:nil] != made || [made performSelector:NSSelectorFromString(@"initialDarlingTest")]) { fprintf(stderr, "FAIL unknown initializer\n"); ++f; }
		[made release];
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (size_t i = 0; i < sizeof(kConstants) / sizeof(kConstants[0]); ++i) {
			const void *value = dlsym(h, kConstants[i].name);
			f += check_sym_owner((void *)value, hdr, kConstants[i].name);
			Dl_info info;
			unsigned long size = 0;
			const uint8_t *text = value && dladdr(value, &info) ? getsectiondata((const struct mach_header_64 *)info.dli_fbase, "__TEXT", "__const", &size) : NULL;
			if (!text || (const uint8_t *)value < text || (const uint8_t *)value >= text + size || memcmp(value, &kConstants[i].bytes, kConstants[i].size)) {
				fprintf(stderr, "FAIL constant %s\n", kConstants[i].name);
				++f;
			}
		}
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		NSMutableArray *array = [NSMutableArray arrayWithObject:@"a"];
		if ([array ef_addObjectIfAbsent:[NSMutableString stringWithString:@"a"]] || ![array ef_addObjectIfAbsent:@"b"]
			|| ![array isEqual:(@[@"a", @"b"])]) { fprintf(stderr, "FAIL ef_addObjectIfAbsent:\n"); ++f; }
		NSString *a = @"a", *a2 = [NSMutableString stringWithString:@"a"];
		if (!EFStringsAreEqual(a, a2) || EFStringsAreEqual(a, @"b") || EFStringsAreEqual(a, nil) || EFStringsAreEqual(nil, a) || !EFStringsAreEqual(nil, nil)
			|| !EFObjectsAreEqual(@1, @1) || EFObjectsAreEqual(@1, a) || !EFArraysAreEqual(@[a], @[a2]) || EFArraysAreEqual(@[a], @[])) {
			fprintf(stderr, "FAIL equality\n"); ++f;
		}
		NSURL *home = EFNonContainerizedHomeDirectory();
		if (![home isKindOfClass:NSURL.class] || !home.isFileURL || ![home.path isEqual:NSHomeDirectory()]) { fprintf(stderr, "FAIL home directory\n"); ++f; }
		if (_EFLocalizedString(a) != a || _EFLocalizedStringFromTable(a) != a) { fprintf(stderr, "FAIL localized string\n"); ++f; }
		BOOL (^isA)(id) = ^BOOL(id object) { return [object isEqual:@"a"]; };
		array = [NSMutableArray arrayWithObjects:@"a", @"b", nil];
		NSMutableSet *set = [NSMutableSet setWithArray:array];
		if ([array ef_all:isA] || ![@[@"a", @"a"] ef_all:isA] || ![@[] ef_all:isA] || ![array ef_any:isA] || [@[@"b"] ef_any:isA] || [@[] ef_any:isA]
			|| ![[array ef_filter:isA] isEqual:@[@"a"]] || ![[set ef_filter:isA] isEqual:[NSSet setWithObject:@"a"]]
			|| ![[array ef_compactMap:^id(id object) { return isA(object) ? @1 : nil; }] isEqual:@[@1]]) { fprintf(stderr, "FAIL tests of collections\n"); ++f; }
		__block int emptyMapCalls = 0;
		NSArray *emptyMapped = [@[] ef_map:^id(id object) { ++emptyMapCalls; return object; }];
		NSArray *mapped = [array ef_map:^id(id object) { return isA(object) ? @"A" : nil; }];
		if (emptyMapCalls != 0 || ![emptyMapped isEqual:@[]] || ![mapped isEqual:(@[@"A", [NSNull null]])]) { fprintf(stderr, "FAIL ef_map:\n"); ++f; }
		NSArray *base = @[@"a", @"a"];
		NSArray *added = [base ef_arrayByAddingAbsentObjectsFromArray:@[[NSMutableString stringWithString:@"a"], @"b", @"b", @"c"]];
		NSArray *addedNil = [base ef_arrayByAddingAbsentObjectsFromArray:nil];
		NSArray *addedEmpty = [base ef_arrayByAddingAbsentObjectsFromArray:@[]];
		NSMutableArray *selfAliased = [NSMutableArray arrayWithObjects:@"x", @"y", nil];
		NSArray *addedSelf = [selfAliased ef_arrayByAddingAbsentObjectsFromArray:selfAliased];
		[selfAliased addObject:@"z"];
		if (![added isEqual:(@[@"a", @"a", @"b", @"c"])] || ![addedNil isEqual:base] || ![addedEmpty isEqual:base] || ![addedSelf isEqual:(@[@"x", @"y"])]) { fprintf(stderr, "FAIL ef_arrayByAddingAbsentObjectsFromArray:\n"); ++f; }
		[array ef_addOptionalObject:nil]; [array ef_addOptionalObject:@"b"]; [set ef_removeObjectsInArray:@[@"a", @"c"]];
		if (![array isEqual:(@[@"a", @"b", @"b"])] || ![set isEqual:[NSSet setWithObject:@"b"]]) { fprintf(stderr, "FAIL changes of collections\n"); ++f; }
		if (EFIsNotNull(nil) || EFIsNotNull(NSNull.null) || !EFIsNotNull(a) || !EFIsNull(nil) || !EFIsNull(NSNull.null) || EFIsNull(a)) { fprintf(stderr, "FAIL null blocks\n"); ++f; }
		NSError *error = [NSError errorWithDomain:a code:3 userInfo:nil];
		if (!error.ef_match(@"a", 3) || error.ef_match(@"a", 4) || error.ef_match(@"b", 3)) { fprintf(stderr, "FAIL ef_match\n"); ++f; }
		f += check_observing();
		NSArray *numbers = @[@1, @2, @3];
		if (![[numbers ef_shortDescriptionStringWithLimit:3] isEqual:@"[1, 2, 3]"] || ![[numbers ef_shortDescriptionStringWithLimit:2] isEqual:@"[1, 2; 3 in all]"]
			|| ![[@[] ef_shortDescriptionStringWithLimit:0] isEqual:@"[]"] || ![[@[@{@"description": @"x"}] ef_shortDescriptionStringWithLimit:9] containsString:@"="]) { fprintf(stderr, "FAIL short description\n"); ++f; }
		NSMutableDictionary *optional = [NSMutableDictionary dictionaryWithObject:@1 forKey:@"a"];
		[optional ef_setOptionalObject:nil forKey:@"a"];
		[optional ef_setOptionalObject:@2 forKey:@"b"];
		if (![optional isEqual:@{@"a": @1, @"b": @2}]) { fprintf(stderr, "FAIL optional object\n"); ++f; }
		f += check_locked();
		f += check_schedulers();
		f += check_observable_observer();
		EFDevice *device = [NSClassFromString(@"EFDevice") currentDevice];
		if (!device || device != [NSClassFromString(@"EFDevice") currentDevice] || device.isInternal || !device.isRunningNative) { fprintf(stderr, "FAIL device\n"); ++f; }
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		f += check_mail_start();
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL emailfoundation_test: %d\n", f); return 1; }
		printf("PASS: emailfoundation_test\n");
		return 0;
	}
}
