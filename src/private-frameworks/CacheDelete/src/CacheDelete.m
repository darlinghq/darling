// Copyright (C) 2026 Lubos Dolezel

#import <CacheDelete/CacheDelete.h>
#import <Foundation/Foundation.h>
#include <Block.h>
#include <dispatch/dispatch.h>
#include <sys/mount.h>

@protocol CacheDeleteClientProtocol
- (void)clientPurge:(NSDictionary *)request replyBlock:(void (^)(NSDictionary *result))reply;
@end

typedef void (^PurgeCompletion)(CFDictionaryRef);

@interface CacheDeletePurgeRequest : NSObject {
    NSXPCConnection *_connection;
    PurgeCompletion _completion;
}
- (instancetype)initWithCompletion:(PurgeCompletion)completion;
- (void)start:(NSDictionary *)options;
@end

static NSString *const VolumeKey = @"CACHE_DELETE_VOLUME";
static NSString *const AmountKey = @"CACHE_DELETE_AMOUNT";
static NSString *const ErrorKey = @"CACHE_DELETE_ERROR";

static NSDictionary *purgeError(NSString *message)
{
    return @{ErrorKey: message};
}

static NSString *writableMountPoint(id volume, struct statfs *status)
{
    if (![volume isKindOfClass:[NSString class]])
        return nil;

    const char *path = [volume fileSystemRepresentation];
    if (!path || statfs(path, status) != 0 || (status->f_flags & MNT_RDONLY))
        return nil;

    return [NSString stringWithUTF8String:status->f_mntonname];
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
    if (self)
        _completion = Block_copy(completion);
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
    PurgeCompletion completion;
    @synchronized (self) {
        completion = _completion;
        _completion = NULL;
    }
    if (!completion)
        return;

    _connection.invalidationHandler = nil;
    [_connection invalidate];
    completion((CFDictionaryRef)result);
    Block_release(completion);
}

- (void)connectionFailed:(NSError *)underlyingError
{
    NSDictionary *userInfo = underlyingError ? @{NSUnderlyingErrorKey: underlyingError} : nil;
    NSError *error = [NSError errorWithDomain:@"CacheDeleteErrorDomain" code:2 userInfo:userInfo];
    [self finish:purgeError([NSString stringWithFormat:@"Failed to purge space: %@", error])];
}

- (void)start:(NSDictionary *)options
{
    id volume = options[VolumeKey];
    struct statfs status;
    NSString *mountPoint = writableMountPoint(volume, &status);
    if (!mountPoint) {
        [self finish:purgeError([NSString stringWithFormat:@"Bad volume: %@", volume])];
        return;
    }

    id amount = options[AmountKey];
    int64_t requested = [amount isKindOfClass:[NSNumber class]] ? [amount longLongValue] : 0;
    NSMutableDictionary *request = [[options mutableCopy] autorelease];
    request[VolumeKey] = mountPoint;
    request[@"CACHE_DELETE_FREESPACE_GOAL"] = @(freeSpaceGoal(&status, requested));
    request[@"CACHE_DELETE_CALLING_PROCESS"] = [NSProcessInfo processInfo].processName;
    request[@"CACHE_DELETE_TOKEN"] = [[NSUUID UUID] UUIDString];

    _connection = [[NSXPCConnection alloc] initWithMachServiceName:@"com.apple.cache_delete" options:0];
    if (!_connection) {
        [self connectionFailed:nil];
        return;
    }
    _connection.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(CacheDeleteClientProtocol)];
    _connection.invalidationHandler = ^{ [self connectionFailed:nil]; };
    [_connection resume];

    id<CacheDeleteClientProtocol> proxy = [_connection remoteObjectProxyWithErrorHandler:^(NSError *error) {
        [self connectionFailed:error];
    }];
    if (!proxy) {
        [self connectionFailed:nil];
        return;
    }
    [proxy clientPurge:request replyBlock:^(NSDictionary *result) {
        [self finish:result];
    }];
}

@end

void CacheDeletePurgeAsync(CFDictionaryRef options, PurgeCompletion completion)
{
    if (!completion)
        return;

    NSDictionary *request = options && CFGetTypeID(options) == CFDictionaryGetTypeID()
        ? [(NSDictionary *)options copy] : nil;
    CacheDeletePurgeRequest *purgeRequest = [[CacheDeletePurgeRequest alloc] initWithCompletion:completion];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        @autoreleasepool {
            [purgeRequest start:request];
        }
    });
    [purgeRequest release];
    [request release];
}
