/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#import <OSLog/OSLog.h>

#include <asl.h>
#include <stdio.h>
#include <sys/sysctl.h>
#include <unistd.h>

static NSString *log_field(asl_object_t record, const char *key)
{
	const char *value = asl_get(record, key);
	return (value ? [NSString stringWithUTF8String:value] : nil) ?: @"";
}

static OSLogEntryLogLevel log_level(NSString *value)
{
	switch (value.length ? value.intValue : -1) {
	case ASL_LEVEL_DEBUG: return OSLogEntryLogLevelDebug;
	case ASL_LEVEL_INFO: return OSLogEntryLogLevelInfo;
	case ASL_LEVEL_NOTICE:
	case ASL_LEVEL_WARNING: return OSLogEntryLogLevelNotice;
	case ASL_LEVEL_ERR: return OSLogEntryLogLevelError;
	case ASL_LEVEL_CRIT:
	case ASL_LEVEL_ALERT:
	case ASL_LEVEL_EMERG: return OSLogEntryLogLevelFault;
	default: return OSLogEntryLogLevelUndefined;
	}
}

static void set_log_error(NSError **error, NSInteger code, NSString *description)
{
	if (error) {
		*error = [NSError errorWithDomain:NSCocoaErrorDomain code:code
			userInfo:@{NSLocalizedDescriptionKey: description}];
	}
}

@interface OSLogPosition ()
@property(nonatomic, readonly, copy) NSDate *timestamp;
- (instancetype)initWithTimestamp:(NSDate *)timestamp;
@end

@implementation OSLogPosition
- (instancetype)initWithTimestamp:(NSDate *)timestamp
{
	self = [super init];
	if (self)
		_timestamp = [timestamp copy];
	return self;
}

- (void)dealloc
{
	[_timestamp release];
	[super dealloc];
}
@end

@interface OSLogEntry ()
- (instancetype)initWithRecord:(asl_object_t)record;
@end

@implementation OSLogEntry
- (instancetype)initWithRecord:(asl_object_t)record
{
	self = [super init];
	if (self) {
		NSTimeInterval seconds = log_field(record, ASL_KEY_TIME).doubleValue;
		seconds += log_field(record, ASL_KEY_TIME_NSEC).doubleValue / 1e9;
		_date = [[NSDate alloc] initWithTimeIntervalSince1970:seconds];
		_composedMessage = [log_field(record, ASL_KEY_MSG) copy];
	}
	return self;
}

- (void)dealloc
{
	[_date release];
	[_composedMessage release];
	[super dealloc];
}
@end

@interface OSLogMessageComponent ()
- (instancetype)initWithLiteral:(NSString *)literal;
@end

@implementation OSLogMessageComponent
- (instancetype)initWithLiteral:(NSString *)literal
{
	self = [super init];
	if (self)
		_formatSubstring = [literal copy];
	return self;
}

- (NSString *)placeholder { return @""; }
- (OSLogMessageComponentArgumentCategory)argumentCategory { return OSLogMessageComponentArgumentCategoryUndefined; }
- (NSData *)argumentDataValue { return nil; }
- (double)argumentDoubleValue { return 0; }
- (int64_t)argumentInt64Value { return 0; }
- (NSNumber *)argumentNumberValue { return nil; }
- (NSString *)argumentStringValue { return nil; }
- (uint64_t)argumentUInt64Value { return 0; }

- (void)dealloc
{
	[_formatSubstring release];
	[super dealloc];
}
@end

@implementation OSLogEntryLog
- (instancetype)initWithRecord:(asl_object_t)record
{
	self = [super initWithRecord:record];
	if (self) {
		_subsystem = [log_field(record, "Subsystem") copy];
		_category = [log_field(record, "Category") copy];
		_sender = [log_field(record, ASL_KEY_SENDER) copy];
		_processIdentifier = log_field(record, ASL_KEY_PID).intValue;
		_level = log_level(log_field(record, ASL_KEY_LEVEL));
	}
	return self;
}

- (NSString *)process
{
	return _sender;
}

- (NSString *)formatString
{
	// ASL retains the rendered message. Percent signs in a literal are not placeholders.
	return [self.composedMessage stringByReplacingOccurrencesOfString:@"%" withString:@"%%"];
}

- (NSArray<OSLogMessageComponent *> *)components
{
	// A message without retained arguments is represented by its terminal literal component.
	OSLogMessageComponent *component = [[OSLogMessageComponent alloc] initWithLiteral:self.composedMessage];
	return @[[component autorelease]];
}

- (void)dealloc
{
	[_subsystem release];
	[_category release];
	[_sender release];
	[super dealloc];
}
@end

@interface OSLogEnumerator ()
@property(nonatomic, readonly, retain) NSEnumerator *entries;
- (instancetype)initWithEntries:(NSEnumerator *)entries;
@end

@implementation OSLogEnumerator
- (instancetype)initWithEntries:(NSEnumerator *)entries
{
	self = [super init];
	if (self)
		_entries = [entries retain];
	return self;
}

- (id)nextObject
{
	return [_entries nextObject];
}

- (void)dealloc
{
	[_entries release];
	[super dealloc];
}
@end

@interface OSLogStore ()
@property(nonatomic, readonly, copy) NSArray<OSLogEntry *> *snapshot;
- (instancetype)initWithRecords:(asl_object_t)records;
@end

@implementation OSLogStore
- (instancetype)initWithRecords:(asl_object_t)records
{
	self = [super init];
	if (self) {
		NSMutableArray *entries = [NSMutableArray array];
		size_t count = records ? asl_count(records) : 0;
		for (size_t i = 0; i < count; ++i) {
			@autoreleasepool {
				OSLogEntry *entry = [[OSLogEntryLog alloc] initWithRecord:asl_get_index(records, i)];
				[entries addObject:entry];
				[entry release];
			}
		}
		_snapshot = [entries copy];
	}
	return self;
}

- (void)dealloc
{
	[_snapshot release];
	[super dealloc];
}

+ (instancetype)_storeFromASL:(asl_object_t)source scope:(OSLogStoreScope)scope error:(NSError **)error
{
	asl_object_t query = asl_new(ASL_TYPE_QUERY);
	if (!query) {
		set_log_error(error, NSFileReadUnknownError, @"Could not allocate a log query.");
		return nil;
	}
	int queryStatus = asl_set_query(query, "os_log(3)", "TRUE", ASL_QUERY_OP_EQUAL);
	if (queryStatus == 0 && scope == OSLogStoreCurrentProcessIdentifier) {
		char pid[24];
		snprintf(pid, sizeof(pid), "%d", getpid());
		queryStatus = asl_set_query(query, ASL_KEY_PID, pid, ASL_QUERY_OP_EQUAL);
	}
	if (queryStatus != 0) {
		asl_release(query);
		set_log_error(error, NSFileReadUnknownError, @"Could not configure the log query.");
		return nil;
	}

	asl_object_t records = asl_search(source, query);
	asl_release(query);

	// A search with no hits may return NULL, even on a readable ASL store.
	if (!records && !source) {
		asl_object_t local = asl_open_path(NULL, 0);
		if (!local) {
			set_log_error(error, NSFileReadUnknownError, @"The local log store is unavailable.");
			return nil;
		}
		asl_release(local);
	}

	OSLogStore *store = [[self alloc] initWithRecords:records];
	if (records)
		asl_release(records);
	return [store autorelease];
}

- (instancetype)init
{
	Class storeClass = self.class;
	[self release];
	return [[storeClass localStoreAndReturnError:NULL] retain];
}

+ (instancetype)localStoreAndReturnError:(NSError **)error
{
	return [self storeWithScope:OSLogStoreSystem error:error];
}

+ (instancetype)storeWithScope:(OSLogStoreScope)scope error:(NSError **)error
{
	if (scope != OSLogStoreSystem && scope != OSLogStoreCurrentProcessIdentifier) {
		set_log_error(error, NSFileReadUnknownError, @"Unknown log store scope.");
		return nil;
	}
	return [self _storeFromASL:NULL scope:scope error:error];
}

+ (instancetype)storeWithURL:(NSURL *)url error:(NSError **)error
{
	if (!url.isFileURL) {
		set_log_error(error, NSFileReadUnsupportedSchemeError, @"The log archive URL must be a file URL.");
		return nil;
	}

	asl_object_t source = asl_open_path(url.fileSystemRepresentation, 0);
	if (!source) {
		set_log_error(error, NSFileReadUnknownError, @"The file is unavailable or is not an ASL archive.");
		return nil;
	}

	OSLogStore *store = [self _storeFromASL:source scope:OSLogStoreSystem error:error];
	asl_release(source);
	return store;
}

- (OSLogPosition *)positionWithDate:(NSDate *)date
{
	return [[[OSLogPosition alloc] initWithTimestamp:date] autorelease];
}

- (OSLogPosition *)positionWithTimeIntervalSinceEnd:(NSTimeInterval)seconds
{
	NSDate *end = self.snapshot.lastObject.date ?: [NSDate date];
	return [self positionWithDate:[end dateByAddingTimeInterval:seconds]];
}

- (OSLogPosition *)positionWithTimeIntervalSinceLatestBoot:(NSTimeInterval)seconds
{
	struct timeval boot = {0};
	size_t size = sizeof(boot);
	sysctlbyname("kern.boottime", &boot, &size, NULL, 0);
	NSTimeInterval timestamp = boot.tv_sec + boot.tv_usec / 1e6 + seconds;
	return [self positionWithDate:[NSDate dateWithTimeIntervalSince1970:timestamp]];
}

- (OSLogEnumerator *)entriesEnumeratorAndReturnError:(NSError **)error
{
	return [self entriesEnumeratorWithOptions:0 position:nil predicate:nil error:error];
}

- (OSLogEnumerator *)entriesEnumeratorWithOptions:(OSLogEnumeratorOptions)options
	position:(OSLogPosition *)position predicate:(NSPredicate *)predicate error:(NSError **)error
{
	if (options & ~OSLogEnumeratorReverse) {
		set_log_error(error, NSFileReadUnknownError, @"Unknown log enumeration option.");
		return nil;
	}

	BOOL reverse = (options & OSLogEnumeratorReverse) != 0;
	NSMutableArray *entries = [NSMutableArray array];
	for (OSLogEntry *entry in self.snapshot) {
		if (position) {
			NSComparisonResult comparison = [entry.date compare:position.timestamp];
			if (comparison == (reverse ? NSOrderedDescending : NSOrderedAscending))
				continue;
		}
		if (!predicate || [predicate evaluateWithObject:entry])
			[entries addObject:entry];
	}

	NSEnumerator *enumerator = reverse ? entries.reverseObjectEnumerator : entries.objectEnumerator;
	return [[[OSLogEnumerator alloc] initWithEntries:enumerator] autorelease];
}
@end
