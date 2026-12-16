/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#import <OSLog/OSLog.h>
#include <asl.h>
#include <stdio.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
		return 1; \
	} \
} while (0)

static int write_entry(asl_object_t file, const char *time, const char *text, BOOL unified)
{
	asl_object_t entry = asl_new(ASL_TYPE_MSG);
	if (unified)
		asl_set(entry, "os_log(3)", "TRUE");
	asl_set(entry, ASL_KEY_TIME, time);
	asl_set(entry, ASL_KEY_MSG, text);
	asl_set(entry, ASL_KEY_LEVEL, "3");
	asl_set(entry, "Subsystem", "org.darlinghq.log-test");
	asl_set(entry, "Category", "unit");
	int rc = asl_send(file, entry);
	asl_release(entry);
	return rc;
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		CHECK(argc == 2);
		asl_object_t file = asl_open_path(argv[1], ASL_OPT_OPEN_WRITE);
		CHECK(file);
		CHECK(write_entry(file, "1000", "first", YES) == 0);
		CHECK(write_entry(file, "1001", "ASL only", NO) == 0);
		CHECK(write_entry(file, "1002", "last", YES) == 0);
		asl_release(file);

		NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]]];
		NSError *error = nil;
		OSLogStore *store = [OSLogStore storeWithURL:url error:&error];
		CHECK(store && !error);
		NSArray *entries = [store entriesEnumeratorAndReturnError:&error].allObjects;
		CHECK(entries.count == 2 && !error);
		OSLogEntryLog *first = entries.firstObject;
		CHECK([first isKindOfClass:[OSLogEntryLog class]]);
		CHECK([first.composedMessage isEqualToString:@"first"]);
		CHECK([first.subsystem isEqualToString:@"org.darlinghq.log-test"]);
		CHECK([first.category isEqualToString:@"unit"]);
		CHECK(first.level == OSLogEntryLogLevelError);

		CHECK([first conformsToProtocol:@protocol(OSLogEntryWithPayload)]);
		CHECK([first.formatString isEqualToString:@"first"]);
		CHECK(first.components.count == 1);
		OSLogMessageComponent *component = first.components.firstObject;
		CHECK([component.formatSubstring isEqualToString:@"first"]);
		CHECK(component.placeholder.length == 0);
		CHECK(component.argumentCategory == OSLogMessageComponentArgumentCategoryUndefined);
		CHECK(!component.argumentStringValue && !component.argumentDataValue && !component.argumentNumberValue);

		OSLogPosition *lastPosition = [store positionWithDate:[NSDate dateWithTimeIntervalSince1970:1002]];
		OSLogEnumerator *enumerator = [store entriesEnumeratorWithOptions:0 position:lastPosition predicate:nil error:&error];
		CHECK(enumerator && !error);
		CHECK([((OSLogEntry *)enumerator.nextObject).composedMessage isEqualToString:@"last"]);
		CHECK(!enumerator.nextObject);

		NSPredicate *predicate = [NSPredicate predicateWithFormat:@"category == %@", @"unit"];
		enumerator = [store entriesEnumeratorWithOptions:OSLogEnumeratorReverse position:nil predicate:predicate error:&error];
		CHECK(enumerator && !error);
		CHECK([((OSLogEntry *)enumerator.nextObject).composedMessage isEqualToString:@"last"]);
		CHECK([((OSLogEntry *)enumerator.nextObject).composedMessage isEqualToString:@"first"]);

		error = nil;
		CHECK(![OSLogStore storeWithScope:(OSLogStoreScope)42 error:&error] && error);
		puts("PASS: OSLog store");
	}
	return 0;
}
