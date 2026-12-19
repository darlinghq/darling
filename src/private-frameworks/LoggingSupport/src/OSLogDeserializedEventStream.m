/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#import <LoggingSupport/OSLogEventProxy.h>
#import <LoggingSupport/OSLogEventStreamBase.h>
#import <dispatch/dispatch.h>

@protocol OSLogSerializedEventSource <NSObject>
- (NSData *)metadataChunk;
- (NSData *)nextEventDataChunk;
@end

// QUIRK: the serialized stream uses version-0 property lists. Events refer to
// the metadata's string table by index. Observed by round-tripping a probe's
// own log message on macOS 26.7.3 (tier 2). Test: logging-deserialized-stream.m.
static NSDictionary *streamDictionary(NSData *data)
{
    if (![data isKindOfClass:[NSData class]] || !data.length)
        return nil;
    id plist = [NSPropertyListSerialization propertyListWithData:data options:0 format:NULL error:NULL];
    if (![plist isKindOfClass:[NSDictionary class]] || ![plist[@"Version"] isEqual:@0])
        return nil;
    return plist;
}

static NSNumber *numberForKey(NSDictionary *dictionary, NSString *key)
{
    id value = dictionary[key];
    return [value isKindOfClass:[NSNumber class]] ? value : nil;
}

static NSDate *dateForKey(NSDictionary *dictionary, NSString *key)
{
    id value = dictionary[key];
    return [value isKindOfClass:[NSDate class]] ? value : nil;
}

@interface _OSLogEventSerializationMetadata : NSObject {
    NSData *_dataRepresentation;
    NSDictionary *_fields;
    NSDictionary *_indexToStringMapping;
    NSDictionary *_subsystemToCategories;
}
- (instancetype)initWithDataRepresentation:(NSData *)data;
- (NSString *)stringForIndex:(NSNumber *)index;
@property (nonatomic, readonly) NSData *dataRepresentation;
@property (nonatomic, readonly) NSDictionary *subsystemToCategories;
@property (nonatomic, readonly) NSDate *firstDate;
@property (nonatomic, readonly) NSDate *lastDate;
@end

@implementation _OSLogEventSerializationMetadata
@synthesize dataRepresentation = _dataRepresentation;
@synthesize subsystemToCategories = _subsystemToCategories;

- (instancetype)initWithDataRepresentation:(NSData *)data
{
    self = [super init];
    if (!self)
        return nil;
    NSDictionary *fields = streamDictionary(data);
    id strings = fields[@"StringIndex"];
    id categories = fields[@"SubsystemToCategories"];
    if (![strings isKindOfClass:[NSDictionary class]] ||
        (categories && ![categories isKindOfClass:[NSDictionary class]])) {
        [self release];
        return nil;
    }

    NSMutableDictionary *byIndex = [NSMutableDictionary dictionary];
    for (NSString *string in strings) {
        NSNumber *index = numberForKey(strings, string);
        if (!index || byIndex[index]) {
            [self release];
            return nil;
        }
        byIndex[index] = string;
    }

    NSMutableDictionary *categorySets = [NSMutableDictionary dictionary];
    for (NSString *subsystem in categories) {
        id names = categories[subsystem];
        if (![names isKindOfClass:[NSArray class]]) {
            [self release];
            return nil;
        }
        for (id name in names) {
            if (![name isKindOfClass:[NSString class]]) {
                [self release];
                return nil;
            }
        }
        categorySets[subsystem] = [NSSet setWithArray:names];
    }

    _dataRepresentation = [data copy];
    _fields = [fields retain];
    _indexToStringMapping = [byIndex copy];
    _subsystemToCategories = [categorySets copy];
    return self;
}

- (NSString *)stringForIndex:(NSNumber *)index
{
    return index ? _indexToStringMapping[index] : nil;
}

- (NSDate *)firstDate
{
    return dateForKey(_fields, @"FirstDate");
}

- (NSDate *)lastDate
{
    return dateForKey(_fields, @"LastDate");
}

- (void)dealloc
{
    [_dataRepresentation release];
    [_fields release];
    [_indexToStringMapping release];
    [_subsystemToCategories release];
    [super dealloc];
}
@end

@interface _OSLogDeserializedEventProxy : OSLogEventProxy {
    NSDictionary *_event;
    _OSLogEventSerializationMetadata *_metadata;
    NSDate *_date;
}
- (instancetype)initWithEvent:(NSDictionary *)event metadata:(_OSLogEventSerializationMetadata *)metadata;
@property (nonatomic, readonly) NSDate *date;
@end

@implementation _OSLogDeserializedEventProxy
@synthesize date = _date;

- (instancetype)initWithEvent:(NSDictionary *)event metadata:(_OSLogEventSerializationMetadata *)metadata
{
    self = [super init];
    if (!self)
        return nil;
    id timestamp = event[@"ud"];
    NSNumber *seconds = [timestamp isKindOfClass:[NSDictionary class]] ? numberForKey(timestamp, @"sec") : nil;
    if (!seconds) {
        [self release];
        return nil;
    }
    _event = [event retain];
    _metadata = [metadata retain];
    _date = [[NSDate alloc] initWithTimeIntervalSince1970:seconds.doubleValue +
             numberForKey(timestamp, @"usec").doubleValue / 1000000.0];
    return self;
}

- (NSString *)composedMessage { return [_metadata stringForIndex:numberForKey(_event, @"cm")]; }
- (NSString *)formatString { return [_metadata stringForIndex:numberForKey(_event, @"f")]; }
- (NSString *)category { return [_metadata stringForIndex:numberForKey(_event, @"cat")]; }
- (NSString *)subsystem { return [_metadata stringForIndex:numberForKey(_event, @"sub")]; }
- (NSString *)process { return [_metadata stringForIndex:numberForKey(_event, @"p")]; }
- (NSString *)sender { return [_metadata stringForIndex:numberForKey(_event, @"send")]; }
- (pid_t)processIdentifier { return numberForKey(_event, @"pid").intValue; }
- (uint64_t)threadIdentifier { return numberForKey(_event, @"tid").unsignedLongLongValue; }
- (uint64_t)type { return numberForKey(_event, @"t").unsignedLongLongValue; }

- (void)dealloc
{
    [_event release];
    [_metadata release];
    [_date release];
    [super dealloc];
}
@end

@interface OSLogDeserializedEventStream : OSLogEventStreamBase {
    id<OSLogSerializedEventSource> _dataSourceDelegate;
    _OSLogEventSerializationMetadata *_metadata;
    NSPredicate *_filterPredicate;
    dispatch_queue_t _queue;
    void (^_eventHandler)(OSLogEventProxy *);
    dispatch_block_t _invalidationHandler;
    uint64_t _flags;
    BOOL _hasActivated;
    BOOL _invalidated;
}
@property (retain, readonly) id<OSLogSerializedEventSource> dataSourceDelegate;
@property (retain, readonly) _OSLogEventSerializationMetadata *metadata;
@property (copy) NSPredicate *filterPredicate;
@property uint64_t flags;
@property (assign) dispatch_queue_t queue;
@property (copy) void (^eventHandler)(OSLogEventProxy *);
@property (copy) dispatch_block_t invalidationHandler;
- (instancetype)initWithDataSourceDelegate:(id<OSLogSerializedEventSource>)delegate;
@end

@implementation OSLogDeserializedEventStream
@synthesize dataSourceDelegate = _dataSourceDelegate;
@synthesize metadata = _metadata;
@synthesize filterPredicate = _filterPredicate;
@synthesize flags = _flags;
@synthesize eventHandler = _eventHandler;
@synthesize invalidationHandler = _invalidationHandler;

- (instancetype)initWithDataSourceDelegate:(id<OSLogSerializedEventSource>)delegate
{
    self = [super init];
    if (!self)
        return nil;
    _metadata = [[_OSLogEventSerializationMetadata alloc] initWithDataRepresentation:[delegate metadataChunk]];
    if (!_metadata) {
        [self release];
        return nil;
    }
    _dataSourceDelegate = [delegate retain];
    _queue = dispatch_queue_create("org.darlinghq.LoggingSupport.deserialized-events", DISPATCH_QUEUE_SERIAL);
    return self;
}

- (NSDate *)firstDate { return self.metadata.firstDate; }
- (NSDate *)lastDate { return self.metadata.lastDate; }
- (NSDictionary *)observedSubsystemCategories { return self.metadata.subsystemToCategories; }

- (dispatch_queue_t)queue
{
    return _queue;
}

- (void)setQueue:(dispatch_queue_t)queue
{
    if (!queue)
        return;
    @synchronized (self) {
        dispatch_retain(queue);
        if (_queue)
            dispatch_release(_queue);
        _queue = queue;
    }
}

- (BOOL)isInvalidated
{
    @synchronized (self) {
        return _invalidated;
    }
}

- (void)activate
{
    [self activateStreamFromDate:nil];
}

- (void)activateStreamFromDate:(NSDate *)start
{
    @synchronized (self) {
        if (!_queue || _hasActivated || _invalidated)
            return;
        _hasActivated = YES;
        dispatch_async(_queue, ^{
            [self readEventsFromDate:start];
        });
    }
}

- (void)readEventsFromDate:(NSDate *)start
{
    while (![self isInvalidated]) {
        @autoreleasepool {
            NSData *data = [self.dataSourceDelegate nextEventDataChunk];
            if (!data)
                return;
            id events = streamDictionary(data)[@"Events"];
            if (![events isKindOfClass:[NSArray class]])
                continue;
            for (id entry in events) {
                if ([self isInvalidated])
                    return;
                if (![entry isKindOfClass:[NSDictionary class]])
                    continue;
                _OSLogDeserializedEventProxy *event = [[[_OSLogDeserializedEventProxy alloc]
                    initWithEvent:entry metadata:self.metadata] autorelease];
                if (!event || (start && [event.date compare:start] == NSOrderedAscending))
                    continue;
                NSPredicate *filter = self.filterPredicate;
                void (^handler)(OSLogEventProxy *) = self.eventHandler;
                if (handler && (!filter || [filter evaluateWithObject:event]))
                    handler(event);
            }
        }
    }
}

- (void)invalidate
{
    @synchronized (self) {
        if (_invalidated)
            return;
        _invalidated = YES;
        dispatch_block_t handler = self.invalidationHandler;
        if (_queue && handler)
            dispatch_async(_queue, handler);
        self.invalidationHandler = nil;
        self.eventHandler = nil;
    }
}

- (void)dealloc
{
    if (_queue)
        dispatch_release(_queue);
    [_dataSourceDelegate release];
    [_metadata release];
    [_filterPredicate release];
    [_eventHandler release];
    [_invalidationHandler release];
    [super dealloc];
}
@end
