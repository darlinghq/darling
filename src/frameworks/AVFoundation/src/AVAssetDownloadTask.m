/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <AVFoundation/AVAssetDownloadTask.h>
#import <AVFoundation/AVError.h>
#import <AVFoundation/AVURLAsset.h>

// As observed with the public API on macOS 26.7.3, except that a download fails once it is started. macOS keeps trying
// when it cannot connect, but here an app would wait forever. Test: tests/src/avfoundation_asset_downloads.m

@interface AVAssetDownloadURLSession ()
- (void)_finishTask:(AVAssetDownloadTask *)task error:(NSError *)error;
@end

@implementation AVAssetDownloadTask

@synthesize URLAsset = _asset, options = _options, taskIdentifier = _identifier, priority = _priority;
@synthesize taskDescription = _description, delegate = _delegate;

- (instancetype)_initWithSession:(AVAssetDownloadURLSession *)session asset:(AVURLAsset *)asset options:(NSDictionary *)options identifier:(NSUInteger)identifier
{
    if ((self = [super init])) {
        _session = [session retain];
        _asset = [asset retain];
        _options = [options copy];
        _identifier = identifier;
        _state = NSURLSessionTaskStateSuspended;
        _priority = NSURLSessionTaskPriorityDefault;
    }
    return self;
}

- (void)dealloc
{
    [_session release];
    [_asset release];
    [_options release];
    [_error release];
    [_description release];
    [_delegate release];
    [super dealloc];
}

- (NSURLRequest *)originalRequest
{
    [NSException raise:NSGenericException format:@"AVAssetDownloadTask does not support originalRequest property"];
    return nil;
}

- (NSURLResponse *)response
{
    [NSException raise:NSGenericException format:@"AVAssetDownloadTask does not support response property"];
    return nil;
}

- (NSURLRequest *)currentRequest
{
    return _asset ? [NSURLRequest requestWithURL:[_asset URL]] : nil;
}

- (NSArray *)loadedTimeRanges
{
    return nil;
}

- (int64_t)countOfBytesReceived
{
    return 0;
}

- (int64_t)countOfBytesSent
{
    return 0;
}

- (int64_t)countOfBytesExpectedToSend
{
    return 0;
}

- (int64_t)countOfBytesExpectedToReceive
{
    return 0;
}

- (NSURLSessionTaskState)state
{
    @synchronized (self) {
        return _state;
    }
}

- (NSError *)error
{
    @synchronized (self) {
        return [[_error retain] autorelease];
    }
}

- (BOOL)_moveFrom:(NSURLSessionTaskState)from to:(NSURLSessionTaskState)to
{
    @synchronized (self) {
        if (_state != from)
            return NO;
        _state = to;
        return YES;
    }
}

- (void)resume
{
    if (![self _moveFrom:NSURLSessionTaskStateSuspended to:NSURLSessionTaskStateRunning])
        return;
    [[_session delegateQueue] addOperationWithBlock:^{
        // It may have been suspended or cancelled since.
        if ([self _moveFrom:NSURLSessionTaskStateRunning to:NSURLSessionTaskStateCanceling])
            [_session _finishTask:self error:[NSError errorWithDomain:AVFoundationErrorDomain code:AVErrorOperationNotSupportedForAsset
                userInfo:@{ NSLocalizedDescriptionKey: @"Darling cannot download streams yet." }]];
    }];
}

- (void)suspend
{
    [self _moveFrom:NSURLSessionTaskStateRunning to:NSURLSessionTaskStateSuspended];
}

- (void)cancel
{
    if (![self _moveFrom:NSURLSessionTaskStateRunning to:NSURLSessionTaskStateCanceling]
        && ![self _moveFrom:NSURLSessionTaskStateSuspended to:NSURLSessionTaskStateCanceling])
        return;
    [[_session delegateQueue] addOperationWithBlock:^{
        [_session _finishTask:self error:[NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorCancelled userInfo:nil]];
    }];
}

- (void)_completeWithError:(NSError *)error
{
    @synchronized (self) {
        _error = [error retain];
        _state = NSURLSessionTaskStateCompleted;
    }
}

@end

@implementation AVAssetDownloadContentConfiguration

@synthesize variantQualifiers = _variantQualifiers, mediaSelections = _mediaSelections;

- (instancetype)init
{
    if ((self = [super init])) {
        _variantQualifiers = [[NSArray alloc] init];
        _mediaSelections = [[NSArray alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [_variantQualifiers release];
    [_mediaSelections release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    AVAssetDownloadContentConfiguration *copy = [[[self class] allocWithZone:zone] init];
    copy.variantQualifiers = _variantQualifiers;
    copy.mediaSelections = _mediaSelections;
    return copy;
}

@end

@implementation AVAssetDownloadConfiguration

@synthesize artworkData = _artworkData, primaryContentConfiguration = _primaryContentConfiguration;
@synthesize auxiliaryContentConfigurations = _auxiliaryContentConfigurations;
@synthesize optimizesAuxiliaryContentConfigurations = _optimizesAuxiliaryContentConfigurations;
@synthesize downloadsInterstitialAssets = _downloadsInterstitialAssets;

// The title is for the system's list of downloads, which Darling does not have.
+ (instancetype)downloadConfigurationWithAsset:(AVURLAsset *)asset title:(NSString *)title
{
    AVAssetDownloadConfiguration *configuration = [[[self alloc] init] autorelease];
    configuration->_asset = [asset retain];
    return configuration;
}

- (instancetype)init
{
    if ((self = [super init])) {
        _primaryContentConfiguration = [[AVAssetDownloadContentConfiguration alloc] init];
        _auxiliaryContentConfigurations = [@[ [[[AVAssetDownloadContentConfiguration alloc] init] autorelease] ] retain];
        _optimizesAuxiliaryContentConfigurations = YES;
    }
    return self;
}

- (void)dealloc
{
    [_asset release];
    [_artworkData release];
    [_primaryContentConfiguration release];
    [_auxiliaryContentConfigurations release];
    [super dealloc];
}

- (AVURLAsset *)_asset
{
    return _asset;
}

@end

static void refuse(NSString *kind)
{
    [NSException raise:NSGenericException format:@"AVAssetDownloadURLSession does not support %@", kind];
}

@implementation AVAssetDownloadURLSession

@synthesize delegateQueue = _delegateQueue, sessionDescription = _sessionDescription;

+ (AVAssetDownloadURLSession *)sessionWithConfiguration:(NSURLSessionConfiguration *)configuration assetDownloadDelegate:(id <AVAssetDownloadDelegate>)delegate delegateQueue:(NSOperationQueue *)delegateQueue
{
    if (![configuration identifier])
        [NSException raise:NSInvalidArgumentException format:@"Can only create an AVAssetDownloadURLSession from a background configuration"];
    AVAssetDownloadURLSession *session = [[[self alloc] init] autorelease];
    session->_configuration = [configuration copy];
    session->_delegate = [delegate retain];
    session->_tasks = [[NSMutableArray alloc] init];
    session->_delegateQueue = [delegateQueue retain];
    if (!delegateQueue) {
        session->_delegateQueue = [[NSOperationQueue alloc] init];
        [session->_delegateQueue setMaxConcurrentOperationCount:1];
    }
    return session;
}

- (void)dealloc
{
    [_configuration release];
    [_delegate release];
    [_delegateQueue release];
    [_sessionDescription release];
    [_tasks release];
    [super dealloc];
}

- (NSURLSessionConfiguration *)configuration
{
    return [[_configuration copy] autorelease];
}

- (id <NSURLSessionDelegate>)delegate
{
    @synchronized (self) {
        return [[_delegate retain] autorelease];
    }
}

- (AVAssetDownloadTask *)assetDownloadTaskWithURLAsset:(AVURLAsset *)asset assetTitle:(NSString *)title assetArtworkData:(NSData *)artworkData options:(NSDictionary *)options
{
    @synchronized (self) {
        if (_invalid)
            [NSException raise:NSGenericException format:@"Task created in a session that has been invalidated"];
        AVAssetDownloadTask *task = [[[AVAssetDownloadTask alloc] _initWithSession:self asset:asset options:options identifier:++_lastIdentifier] autorelease];
        [_tasks addObject:task];
        return task;
    }
}

- (AVAssetDownloadTask *)assetDownloadTaskWithConfiguration:(AVAssetDownloadConfiguration *)configuration
{
    return [self assetDownloadTaskWithURLAsset:[configuration _asset] assetTitle:@"" assetArtworkData:nil options:nil];
}

- (AVAggregateAssetDownloadTask *)aggregateAssetDownloadTaskWithURLAsset:(AVURLAsset *)asset mediaSelections:(NSArray *)mediaSelections assetTitle:(NSString *)title assetArtworkData:(NSData *)artworkData options:(NSDictionary *)options
{
    return nil;
}

- (NSArray *)_unfinishedTasks
{
    @synchronized (self) {
        return [[_tasks copy] autorelease];
    }
}

- (void)getAllTasksWithCompletionHandler:(void (^)(NSArray *tasks))completionHandler
{
    NSArray *tasks = [self _unfinishedTasks];
    [_delegateQueue addOperationWithBlock:^{
        completionHandler(tasks);
    }];
}

- (void)getTasksWithCompletionHandler:(void (^)(NSArray *dataTasks, NSArray *uploadTasks, NSArray *downloadTasks))completionHandler
{
    [_delegateQueue addOperationWithBlock:^{
        completionHandler(@[], @[], @[]);
    }];
}

// Nothing is stored, so there is nothing to write out or to empty.
- (void)flushWithCompletionHandler:(void (^)(void))completionHandler
{
    if (completionHandler)
        [_delegateQueue addOperationWithBlock:completionHandler];
}

- (void)resetWithCompletionHandler:(void (^)(void))completionHandler
{
    [self flushWithCompletionHandler:completionHandler];
}

- (void)_deliverInvalidation
{
    id delegate = [self delegate];
    if ([delegate respondsToSelector:@selector(URLSession:didBecomeInvalidWithError:)])
        [delegate URLSession:self didBecomeInvalidWithError:nil];
    @synchronized (self) {
        [_delegate autorelease];
        _delegate = nil;
    }
}

// Returns the tasks that the session still has to wait for.
- (NSArray *)_invalidate
{
    NSArray *tasks;
    @synchronized (self) {
        tasks = [self _unfinishedTasks];
        if (_invalid || [tasks count] > 0) {
            _invalid = YES;
            return tasks;
        }
        _invalid = YES;
    }
    [_delegateQueue addOperationWithBlock:^{
        [self _deliverInvalidation];
    }];
    return tasks;
}

- (void)finishTasksAndInvalidate
{
    [self _invalidate];
}

- (void)invalidateAndCancel
{
    [[self _invalidate] makeObjectsPerformSelector:@selector(cancel)];
}

// Runs on the delegate queue.
- (void)_finishTask:(AVAssetDownloadTask *)task error:(NSError *)error
{
    [task _completeWithError:error];
    id delegate = [task delegate];
    if (![delegate respondsToSelector:@selector(URLSession:task:didCompleteWithError:)])
        delegate = [self delegate];
    if ([delegate respondsToSelector:@selector(URLSession:task:didCompleteWithError:)])
        [delegate URLSession:self task:task didCompleteWithError:error];
    [task setDelegate:nil];
    BOOL last;
    @synchronized (self) {
        [_tasks removeObject:task];
        last = _invalid && [_tasks count] == 0;
    }
    if (last)
        [self _deliverInvalidation];
}

- (NSURLSessionDataTask *)dataTaskWithRequest:(NSURLRequest *)request
{
    refuse(@"NSURLSessionDataTask");
    return nil;
}

- (NSURLSessionDataTask *)dataTaskWithRequest:(NSURLRequest *)request completionHandler:(void (^)(NSData *, NSURLResponse *, NSError *))handler
{
    refuse(@"NSURLSessionDataTask");
    return nil;
}

- (NSURLSessionUploadTask *)uploadTaskWithRequest:(NSURLRequest *)request fromFile:(NSURL *)fileURL
{
    refuse(@"NSURLSessionUploadTask");
    return nil;
}

- (NSURLSessionUploadTask *)uploadTaskWithRequest:(NSURLRequest *)request fromData:(NSData *)bodyData
{
    refuse(@"NSURLSessionUploadTask");
    return nil;
}

- (NSURLSessionUploadTask *)uploadTaskWithStreamedRequest:(NSURLRequest *)request
{
    refuse(@"NSURLSessionUploadTask");
    return nil;
}

- (NSURLSessionUploadTask *)uploadTaskWithRequest:(NSURLRequest *)request fromFile:(NSURL *)fileURL completionHandler:(void (^)(NSData *, NSURLResponse *, NSError *))handler
{
    refuse(@"NSURLSessionUploadTask");
    return nil;
}

- (NSURLSessionUploadTask *)uploadTaskWithRequest:(NSURLRequest *)request fromData:(NSData *)bodyData completionHandler:(void (^)(NSData *, NSURLResponse *, NSError *))handler
{
    refuse(@"NSURLSessionUploadTask");
    return nil;
}

- (NSURLSessionDownloadTask *)downloadTaskWithRequest:(NSURLRequest *)request
{
    refuse(@"NSURLSessionDownloadTask");
    return nil;
}

- (NSURLSessionDownloadTask *)downloadTaskWithResumeData:(NSData *)resumeData
{
    refuse(@"NSURLSessionDownloadTask");
    return nil;
}

- (NSURLSessionDownloadTask *)downloadTaskWithRequest:(NSURLRequest *)request completionHandler:(void (^)(NSURL *, NSURLResponse *, NSError *))handler
{
    refuse(@"NSURLSessionDownloadTask");
    return nil;
}

- (NSURLSessionDownloadTask *)downloadTaskWithResumeData:(NSData *)resumeData completionHandler:(void (^)(NSURL *, NSURLResponse *, NSError *))handler
{
    refuse(@"NSURLSessionDownloadTask");
    return nil;
}

@end
