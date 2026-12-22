// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later

#import <Foundation/Foundation.h>
#import <dispatch/dispatch.h>
#include <dlfcn.h>

@interface ProbeEvent : NSObject
@property (readonly) NSString *composedMessage;
@property (readonly) NSString *formatString;
@property (readonly) NSString *subsystem;
@property (readonly) NSString *category;
@property (readonly) NSDate *date;
@property (readonly) pid_t processIdentifier;
@property (readonly) uint64_t threadIdentifier;
@end

@interface ProbeStream : NSObject
- (instancetype)initWithDataSourceDelegate:(id)delegate;
- (void)activateStreamFromDate:(NSDate *)date;
- (void)invalidate;
@property (readonly) NSDate *firstDate;
@property (readonly) NSDate *lastDate;
@property (readonly) NSDictionary *observedSubsystemCategories;
@property (assign) dispatch_queue_t queue;
@property (copy) void (^eventHandler)(ProbeEvent *);
@property (copy) dispatch_block_t invalidationHandler;
@end

@interface ProbeSource : NSObject {
    NSData *_metadataChunk;
    NSArray *_eventChunks;
    NSUInteger _chunkIndex;
}
- (instancetype)initWithMetadata:(NSData *)metadata chunks:(NSArray *)chunks;
@end

@implementation ProbeSource
- (instancetype)initWithMetadata:(NSData *)metadata chunks:(NSArray *)chunks
{
    self = [super init];
    if (self) {
        _metadataChunk = [metadata retain];
        _eventChunks = [chunks copy];
    }
    return self;
}

- (NSData *)metadataChunk { return _metadataChunk; }

- (NSData *)nextEventDataChunk
{
    return _chunkIndex < _eventChunks.count ? _eventChunks[_chunkIndex++] : nil;
}

- (void)dealloc
{
    [_metadataChunk release];
    [_eventChunks release];
    [super dealloc];
}
@end

static NSData *binaryPlist(NSDictionary *fields)
{
    return [NSPropertyListSerialization dataWithPropertyList:fields
                                        format:NSPropertyListBinaryFormat_v1_0 options:0 error:NULL];
}

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/Library/PrivateFrameworks/LoggingSupport.framework/LoggingSupport", RTLD_NOW)) {
            puts("FAIL unable to load LoggingSupport");
            return 1;
        }
        Class cls = NSClassFromString(@"OSLogDeserializedEventStream");
        if (!cls) {
            puts("FAIL missing deserialized event stream");
            return 1;
        }

        ProbeSource *invalid = [[ProbeSource alloc] initWithMetadata:binaryPlist(@{}) chunks:nil];
        id invalidStream = [[cls alloc] initWithDataSourceDelegate:invalid];
        [invalid release];
        if (invalidStream) {
            [invalidStream release];
            puts("FAIL invalid metadata was accepted");
            return 1;
        }

        NSDate *first = [NSDate dateWithTimeIntervalSince1970:100];
        NSDate *last = [NSDate dateWithTimeIntervalSince1970:200];
        NSString *subsystem = @"org.darlinghq.stream-fixture";
        NSData *metadata = binaryPlist(@{
            @"Version": @0, @"Flags": @0, @"FirstDate": first, @"LastDate": last,
            @"StringIndex": @{@"sample 42": @0, @"fixture": @1, subsystem: @2, @"sample %d": @3},
            @"SubsystemToCategories": @{subsystem: @[@"fixture"]},
            @"MaxLogEventBatchSize": @0, @"SerializedEventCount": @1
        });
        NSData *events = binaryPlist(@{@"Version": @0, @"Events": @[@{
            @"t": @1024, @"cm": @0, @"cat": @1, @"sub": @2, @"f": @3,
            @"pid": @42, @"tid": @7, @"ud": @{@"sec": @150, @"usec": @250000},
            @"utz": @{@"dt": @0, @"mw": @0}
        }]});
        ProbeSource *source = [[ProbeSource alloc] initWithMetadata:metadata chunks:@[events]];
        ProbeStream *stream = [[cls alloc] initWithDataSourceDelegate:source];
        [source release];
        if (![stream.firstDate isEqual:first] || ![stream.lastDate isEqual:last] ||
            ![stream.observedSubsystemCategories[subsystem] isEqual:[NSSet setWithObject:@"fixture"]]) {
            puts("FAIL stream metadata");
            [stream release];
            return 1;
        }

        dispatch_queue_t queue = dispatch_queue_create("org.darlinghq.stream-fixture", DISPATCH_QUEUE_SERIAL);
        dispatch_semaphore_t received = dispatch_semaphore_create(0);
        dispatch_semaphore_t stopped = dispatch_semaphore_create(0);
        stream.queue = queue;
        __block BOOL matched = NO;
        __block unsigned deliveries = 0;
        __block unsigned invalidations = 0;
        stream.eventHandler = ^(ProbeEvent *event) {
            deliveries++;
            matched = [event.composedMessage isEqualToString:@"sample 42"] &&
                      [event.formatString isEqualToString:@"sample %d"] &&
                      [event.category isEqualToString:@"fixture"] &&
                      [event.subsystem isEqualToString:subsystem] &&
                      event.processIdentifier == 42 && event.threadIdentifier == 7 &&
                      [event.date isEqual:[NSDate dateWithTimeIntervalSince1970:150.25]];
            dispatch_semaphore_signal(received);
        };
        stream.invalidationHandler = ^{
            invalidations++;
            dispatch_semaphore_signal(stopped);
        };
        [stream activateStreamFromDate:first];
        long receivedStatus = dispatch_semaphore_wait(received, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
        [stream invalidate];
        [stream invalidate];
        long stoppedStatus = dispatch_semaphore_wait(stopped, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
        dispatch_sync(queue, ^{});
        BOOL passed = !receivedStatus && !stoppedStatus && matched && deliveries == 1 && invalidations == 1;
        printf("%s event delivery and invalidation (%u delivered, %u invalidated)\n",
               passed ? "PASS" : "FAIL", deliveries, invalidations);
        [stream release];
        dispatch_release(received);
        dispatch_release(stopped);
        dispatch_release(queue);
        return passed ? 0 : 1;
    }
}
