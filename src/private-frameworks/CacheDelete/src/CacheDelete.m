// Copyright (C) 2026 Lubos Dolezel

#import <CacheDelete/CacheDelete.h>
#import <Foundation/Foundation.h>
#include <Block.h>
#include <dispatch/dispatch.h>
#include <sys/mount.h>

@protocol CacheDeleteClientProtocol
- (void)clientPurge:(NSDictionary *)request replyBlock:(void (^)(NSDictionary *result))reply;
// GUESS: the selector of the purgeable-space request is our assumption, after
// clientPurge:replyBlock:; no service in Darling answers either.
- (void)clientPurgeableSpace:(NSDictionary *)request replyBlock:(void (^)(NSDictionary *result))reply;
@end

typedef void (^PurgeCompletion)(CFDictionaryRef);

@interface CacheDeletePurgeRequest : NSObject {
    NSXPCConnection *_connection;
    PurgeCompletion _completion;
    BOOL _finished;
}
- (instancetype)initWithCompletion:(PurgeCompletion)completion;
- (void)start:(NSDictionary *)options token:(NSString *)token;
@end

static NSString *const VolumeKey = @"CACHE_DELETE_VOLUME";
static NSString *const AmountKey = @"CACHE_DELETE_AMOUNT";
static NSString *const ErrorKey = @"CACHE_DELETE_ERROR";

// The key is what callers look for. The texts are our own.
static NSDictionary *purgeError(NSString *message)
{
    return @{ErrorKey: message};
}

static NSString *volumeMountPoint(id volume, struct statfs *status, BOOL requireWritable)
{
    if (![volume isKindOfClass:[NSString class]])
        return nil;

    const char *path = [volume fileSystemRepresentation];
    if (!path || statfs(path, status) != 0 || (requireWritable && (status->f_flags & MNT_RDONLY)))
        return nil;

    return [NSString stringWithUTF8String:status->f_mntonname];
}

static NSString *writableMountPoint(id volume, struct statfs *status)
{
    return volumeMountPoint(volume, status, YES);
}

static uint64_t freeSpaceGoal(const struct statfs *status, int64_t amount)
{
    // An unlimited request has no finite free-space threshold. Otherwise ask the
    // service for the current unprivileged free space plus the requested bytes.
    if (amount < 0)
        return UINT64_MAX;
    uint64_t blockSize = status->f_bsize;
    uint64_t available = status->f_bavail;
    if (blockSize == 0 || available > (UINT64_MAX - (uint64_t)amount) / blockSize)
        return UINT64_MAX;
    return available * blockSize + (uint64_t)amount;
}

@implementation CacheDeletePurgeRequest

- (instancetype)initWithCompletion:(PurgeCompletion)completion
{
    self = [super init];
    if (self) {
        if (completion) {
            _completion = Block_copy(completion);
            if (!_completion) {
                [self release];
                return nil;
            }
        }
    }
    return self;
}

- (void)dealloc
{
    if (_completion)
        Block_release(_completion);
    [_connection release];
    [super dealloc];
}

- (void)finish:(NSDictionary *)result
{
    PurgeCompletion completion = NULL;
    NSXPCConnection *conn = nil;
    BOOL shouldFinish = NO;
    @synchronized (self) {
        if (!_finished) {
            _finished = YES;
            completion = _completion;
            _completion = NULL;
            conn = [_connection retain];
            [self retain];
            shouldFinish = YES;
        }
    }
    if (!shouldFinish)
        return;

    // Clear the handler before invalidating to break the connection -> block -> self cycle.
    conn.invalidationHandler = nil;
    [conn invalidate];
    [conn release];
    if (completion) {
        completion([result isKindOfClass:[NSDictionary class]] ? (CFDictionaryRef)result : NULL);
        Block_release(completion);
    }
    [self release];
}

- (void)connectionFailed:(NSError *)underlyingError
{
    NSDictionary *userInfo = underlyingError ? @{NSUnderlyingErrorKey: underlyingError} : nil;
    NSError *error = [NSError errorWithDomain:@"CacheDeleteErrorDomain" code:2 userInfo:userInfo];
    [self finish:purgeError([NSString stringWithFormat:@"purge request not carried out: %@", error])];
}

- (void)start:(NSDictionary *)options token:(NSString *)token
{
    id volume = options[VolumeKey];
    struct statfs status;
    NSString *mountPoint = writableMountPoint(volume, &status);
    if (!mountPoint) {
        [self finish:purgeError([NSString stringWithFormat:@"cannot use this volume: %@", volume])];
        return;
    }

    id amount = options[AmountKey];
    int64_t requested = [amount isKindOfClass:[NSNumber class]] ? [amount longLongValue] : 0;
    NSMutableDictionary *request = [[options mutableCopy] autorelease];
    request[VolumeKey] = mountPoint;
    request[@"CACHE_DELETE_FREESPACE_GOAL"] = @(freeSpaceGoal(&status, requested));
    request[@"CACHE_DELETE_CALLING_PROCESS"] = [NSProcessInfo processInfo].processName;
    request[@"CACHE_DELETE_TOKEN"] = token ? token : [[NSUUID UUID] UUIDString];

    NSXPCConnection *conn = [[NSXPCConnection alloc] initWithMachServiceName:@"com.apple.cache_delete" options:0];
    if (!conn) {
        [self connectionFailed:nil];
        return;
    }
    @synchronized (self) {
        _connection = conn;
    }
    conn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(CacheDeleteClientProtocol)];
    conn.invalidationHandler = ^{ [self connectionFailed:nil]; };
    [conn resume];

    BOOL alreadyFinished = NO;
    @synchronized (self) {
        alreadyFinished = _finished;
    }
    if (alreadyFinished)
        return;
    id<CacheDeleteClientProtocol> proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        [self connectionFailed:error];
    }];
    if (!proxy) {
        [self connectionFailed:nil];
        return;
    }
    @synchronized (self) {
        alreadyFinished = _finished;
    }
    if (alreadyFinished)
        return;
    [proxy clientPurge:request replyBlock:^(NSDictionary *result) {
        [self finish:result];
    }];
}

@end

static void dispatchPurgeRequest(CFDictionaryRef options, NSString *token, PurgeCompletion completion)
{
    NSDictionary *request = options && CFGetTypeID(options) == CFDictionaryGetTypeID()
        ? [(NSDictionary *)options copy] : nil;
    NSString *tokenCopy = [token copy];
    CacheDeletePurgeRequest *purgeRequest = [[CacheDeletePurgeRequest alloc] initWithCompletion:completion];
    if (purgeRequest) {
        dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
            @autoreleasepool {
                [purgeRequest start:request token:tokenCopy];
            }
        });
        [purgeRequest release];
    } else if (completion) {
        dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
            @autoreleasepool {
                completion((CFDictionaryRef)purgeError(@"Failed to allocate purge request"));
            }
        });
    }
    [tokenCopy release];
    [request release];
}

void CacheDeletePurgeAsync(CFDictionaryRef options, PurgeCompletion completion)
{
    if (!completion)
        return;
    dispatchPurgeRequest(options, nil, completion);
}

// GUESS: that the caller owns the returned token was not measured on macOS.
CFStringRef CacheDeletePurgeSpaceWithInfo(CFDictionaryRef options, PurgeCompletion completion)
{
    NSString *token = nil;
    @autoreleasepool {
        token = [[[NSUUID UUID] UUIDString] copy];
        dispatchPurgeRequest(options, token, completion);
    }
    return (CFStringRef)token;
}

static NSDictionary *purgeableError(NSError *underlyingError)
{
    NSDictionary *userInfo = underlyingError ? @{NSUnderlyingErrorKey: underlyingError} : nil;
    NSError *error = [NSError errorWithDomain:@"CacheDeleteErrorDomain" code:2 userInfo:userInfo];
    return purgeError([NSString stringWithFormat:@"no answer about purgeable space: %@", error]);
}

@interface CacheDeletePurgeableRequest : NSObject {
    NSXPCConnection *_connection;
    dispatch_semaphore_t _semaphore;
    NSDictionary *_result;
    BOOL _finished;
}
- (NSDictionary *)runSync:(NSDictionary *)options mountPoint:(NSString *)mountPoint;
@end

@implementation CacheDeletePurgeableRequest

- (instancetype)init
{
    self = [super init];
    if (self) {
        _semaphore = dispatch_semaphore_create(0);
        if (!_semaphore) {
            [self release];
            return nil;
        }
    }
    return self;
}

- (void)dealloc
{
    if (_semaphore)
        dispatch_release(_semaphore);
    [_connection release];
    [_result release];
    [super dealloc];
}

- (void)finish:(NSDictionary *)result
{
    NSXPCConnection *conn = nil;
    BOOL shouldSignal = NO;
    @synchronized (self) {
        if (!_finished) {
            _finished = YES;
            if ([result isKindOfClass:[NSDictionary class]])
                _result = [result copy];
            conn = [_connection retain];
            [self retain];
            shouldSignal = YES;
        }
    }
    if (!shouldSignal)
        return;

    // Clear the handler before invalidating to break the connection -> block -> self cycle.
    conn.invalidationHandler = nil;
    [conn invalidate];
    [conn release];
    dispatch_semaphore_signal(_semaphore);
    [self release];
}

- (void)connectionFailed:(NSError *)underlyingError
{
    [self finish:purgeableError(underlyingError)];
}

- (NSDictionary *)runSync:(NSDictionary *)options mountPoint:(NSString *)mountPoint
{
    NSMutableDictionary *request = [[options mutableCopy] autorelease];
    request[VolumeKey] = mountPoint;
    request[@"CACHE_DELETE_CALLING_PROCESS"] = [NSProcessInfo processInfo].processName;
    request[@"CACHE_DELETE_TOKEN"] = [[NSUUID UUID] UUIDString];

    NSXPCConnection *conn = [[NSXPCConnection alloc] initWithMachServiceName:@"com.apple.cache_delete" options:0];
    if (!conn)
        return purgeableError(nil);

    @synchronized (self) {
        _connection = conn;
    }
    conn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(CacheDeleteClientProtocol)];
    conn.invalidationHandler = ^{ [self connectionFailed:nil]; };
    [conn resume];

    id<CacheDeleteClientProtocol> proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        [self connectionFailed:error];
    }];
    if (!proxy) {
        [self connectionFailed:nil];
    } else {
        [proxy clientPurgeableSpace:request replyBlock:^(NSDictionary *result) {
            [self finish:result];
        }];
        if (dispatch_semaphore_wait(_semaphore, dispatch_time(DISPATCH_TIME_NOW, 5LL * NSEC_PER_SEC)) != 0)
            [self connectionFailed:nil];
    }

    NSDictionary *out = nil;
    @synchronized (self) {
        out = [[_result retain] autorelease];
    }
    return out ? out : purgeableError(nil);
}

@end

CFDictionaryRef CacheDeleteCopyPurgeableSpaceWithInfo(CFDictionaryRef options)
{
    NSDictionary *result = nil;
    @autoreleasepool {
        NSDictionary *dict = (options && CFGetTypeID(options) == CFDictionaryGetTypeID())
            ? (NSDictionary *)options : nil;
        id volume = dict[VolumeKey];
        struct statfs status;
        NSString *mountPoint = volumeMountPoint(volume, &status, NO);
        if (!mountPoint) {
            result = [purgeError([NSString stringWithFormat:@"cannot use this volume: %@", volume]) retain];
        } else {
            CacheDeletePurgeableRequest *req = [[CacheDeletePurgeableRequest alloc] init];
            if (req) {
                result = [[req runSync:dict mountPoint:mountPoint] retain];
                [req release];
            } else {
                result = [purgeableError(nil) retain];
            }
        }
    }
    return (CFDictionaryRef)result;
}
