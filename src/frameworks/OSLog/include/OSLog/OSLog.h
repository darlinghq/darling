/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_OSLOG_H
#define DARLING_OSLOG_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, OSLogStoreScope) {
	OSLogStoreSystem = 0,
	OSLogStoreCurrentProcessIdentifier = 1,
};

typedef NS_OPTIONS(NSUInteger, OSLogEnumeratorOptions) {
	OSLogEnumeratorReverse = 1 << 0,
};

typedef NS_ENUM(NSInteger, OSLogEntryLogLevel) {
	OSLogEntryLogLevelUndefined,
	OSLogEntryLogLevelDebug,
	OSLogEntryLogLevelInfo,
	OSLogEntryLogLevelNotice,
	OSLogEntryLogLevelError,
	OSLogEntryLogLevelFault,
};

@interface OSLogPosition : NSObject
- (instancetype)init NS_UNAVAILABLE;
@end

@interface OSLogEntry : NSObject
@property(nonatomic, readonly, copy) NSDate *date;
@property(nonatomic, readonly, copy) NSString *composedMessage;
@end

@interface OSLogEntryLog : OSLogEntry
@property(nonatomic, readonly, copy) NSString *subsystem;
@property(nonatomic, readonly, copy) NSString *category;
@property(nonatomic, readonly, copy) NSString *process;
@property(nonatomic, readonly, copy) NSString *sender;
@property(nonatomic, readonly) pid_t processIdentifier;
@property(nonatomic, readonly) OSLogEntryLogLevel level;
@end

@interface OSLogEnumerator : NSEnumerator<OSLogEntry *>
@end

@interface OSLogStore : NSObject
+ (nullable instancetype)localStoreAndReturnError:(NSError * _Nullable * _Nullable)error;
+ (nullable instancetype)storeWithScope:(OSLogStoreScope)scope error:(NSError * _Nullable * _Nullable)error;
+ (nullable instancetype)storeWithURL:(NSURL *)url error:(NSError * _Nullable * _Nullable)error;
- (OSLogPosition *)positionWithDate:(NSDate *)date;
- (OSLogPosition *)positionWithTimeIntervalSinceEnd:(NSTimeInterval)seconds;
- (OSLogPosition *)positionWithTimeIntervalSinceLatestBoot:(NSTimeInterval)seconds;
- (nullable OSLogEnumerator *)entriesEnumeratorAndReturnError:(NSError * _Nullable * _Nullable)error;
- (nullable OSLogEnumerator *)entriesEnumeratorWithOptions:(OSLogEnumeratorOptions)options
	position:(nullable OSLogPosition *)position predicate:(nullable NSPredicate *)predicate
	error:(NSError * _Nullable * _Nullable)error;
@end

NS_ASSUME_NONNULL_END

#endif
