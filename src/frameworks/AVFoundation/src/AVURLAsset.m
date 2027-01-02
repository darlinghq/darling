/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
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

#import "AVPlaybackPrivate.h"
#import "AVPlaybackEngine.h"
#include <dispatch/dispatch.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#import <AVFoundation/AVError.h>
#import <AVFoundation/AVURLAsset.h>
#import <CoreMedia/CMFormatDescription.h>
#import <darling-stub-forwarding.h>

BOOL AVPlaybackIsHTTPURL(NSURL *URL)
{
    NSString *scheme = [URL scheme];
    return scheme && ([scheme caseInsensitiveCompare:@"http"] == NSOrderedSame ||
                      [scheme caseInsensitiveCompare:@"https"] == NSOrderedSame);
}

static void AVPopulateAssetStateLocked(AVAssetInternal *state, AVAsset *owner, AVPEMedia *media)
{
    state->duration = CMTimeMake(AVPEMediaDurationUs(media), 1000000);
    NSMutableArray *tracks = [[NSMutableArray alloc] init];
    BOOL hasVideo = NO, hasDecodableVideo = NO, hasDecodableAudio = NO;
    for (int i = 0; i < AVPEMediaTrackCount(media); i++) {
        const AVPETrackInfo *info = AVPEMediaTrack(media, i);
        AVMediaType type = AVMediaTypeVideo;
        if (info->type == AVPETrackAudio)
            type = AVMediaTypeAudio;
        else if (info->type == AVPETrackTimecode)
            type = AVMediaTypeTimecode;
        else if (info->type == AVPETrackMetadata)
            type = AVMediaTypeMetadata;
        if (info->type == AVPETrackVideo) {
            hasVideo = YES;
            hasDecodableVideo |= info->decodable;
            if (CGSizeEqualToSize(state->naturalSize, CGSizeZero) && info->decodable)
                state->naturalSize = CGSizeMake(info->width, info->height);
        } else if (info->type == AVPETrackAudio) {
            hasDecodableAudio |= info->decodable;
        }
        NSMutableArray *formatDescs = [NSMutableArray array];
        CFTypeRef engineDesc = AVPEMediaCopyFormatDescription(media, i);
        if (engineDesc) {
            [formatDescs addObject:(id)engineDesc];
            CFRelease(engineDesc);
        } else if (info->type == AVPETrackVideo && info->codecType != 0) {
            CMVideoFormatDescriptionRef vdesc = NULL;
            if (CMVideoFormatDescriptionCreate(kCFAllocatorDefault, info->codecType,
                                               info->width, info->height, NULL, &vdesc) == noErr && vdesc) {
                [formatDescs addObject:(id)vdesc];
                CFRelease(vdesc);
            }
        } else if (info->type == AVPETrackAudio && info->codecType != 0) {
            AudioStreamBasicDescription asbd = {0};
            asbd.mSampleRate = info->sampleRate;
            asbd.mFormatID = info->codecType;
            asbd.mChannelsPerFrame = info->channels > 0 ? (UInt32)info->channels : 2;
            CMAudioFormatDescriptionRef adesc = NULL;
            if (CMAudioFormatDescriptionCreate(kCFAllocatorDefault, &asbd, 0, NULL, 0, NULL, NULL, &adesc) == noErr && adesc) {
                [formatDescs addObject:(id)adesc];
                CFRelease(adesc);
            }
        }
        AVAssetTrack *track = [[AVAssetTrack alloc] _initWithAsset:owner
                                                           trackID:(CMPersistentTrackID)info->trackID
                                                         mediaType:type
                                                       naturalSize:CGSizeMake(info->width, info->height)
                                                  nominalFrameRate:info->frameRate
                                                         timeRange:CMTimeRangeMake(kCMTimeZero, CMTimeMake(info->durationUs, 1000000))
                                                formatDescriptions:formatDescs];
        [tracks addObject:track];
        [track release];
    }
    [state->tracks release];
    state->tracks = tracks;
    state->playable = hasVideo ? hasDecodableVideo : hasDecodableAudio;
    state->readable = [tracks count] > 0;
}

@implementation AVURLAsset

+ (instancetype)URLAssetWithURL:(NSURL *)URL options:(NSDictionary<NSString *, id> *)options
{
    return [[[self alloc] initWithURL:URL options:options] autorelease];
}

- (void)dealloc
{
    AVAssetInternal *state = [self _internal];
    pthread_mutex_lock(&state->loadLock);
    state->owner = nil;
    pthread_mutex_unlock(&state->loadLock);
    [self cancelLoading];
    [super dealloc];
}

- (void)_startLoadLocked
{
    AVAssetInternal *state = [self _internal];
    if (state->loadState != 1)
        return;
    state->loadState = 2;
    if (!state->loadHandlers)
        state->loadHandlers = [[NSMutableArray alloc] init];
    state->loadCancelToken = AVPECancelTokenCreate();
    AVPECancelToken *token = AVPECancelTokenRetain(state->loadCancelToken);
    AVAssetInternal *captured = [state retain];
    NSString *urlStr = [[state->URL absoluteString] copy];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        @autoreleasepool {
            AVPEMedia *media = AVPEMediaOpenURL([urlStr UTF8String], token);
            pthread_mutex_lock(&captured->loadLock);
            NSArray *handlers = nil;
            if (captured->loadState == 2 && captured->owner != nil) {
                if (media) {
                    AVPopulateAssetStateLocked(captured, captured->owner, media);
                    captured->loadState = 0;
                } else {
                    captured->loadState = 3;
                    [captured->loadError release];
                    captured->loadError = [[NSError errorWithDomain:AVFoundationErrorDomain
                                                               code:-11828
                                                           userInfo:@{ NSLocalizedDescriptionKey: @"Cannot Open" }] retain];
                }
                handlers = [captured->loadHandlers copy];
                [captured->loadHandlers removeAllObjects];
                pthread_cond_broadcast(&captured->loadCond);
            }
            pthread_mutex_unlock(&captured->loadLock);
            if (media)
                AVPEMediaClose(media);
            for (void (^h)(void) in handlers)
                h();
            [handlers release];
        }
        AVPECancelTokenRelease(token);
    });
    [captured release];
    [urlStr release];
}

- (void)cancelLoading
{
    AVAssetInternal *state = [self _internal];
    pthread_mutex_lock(&state->loadLock);
    AVPECancelToken *tok = NULL;
    NSArray *handlers = nil;
    if (state->loadState == 1 || state->loadState == 2) {
        state->loadState = 4;
        [state->loadError release];
        state->loadError = nil;
        tok = state->loadCancelToken;
        state->loadCancelToken = NULL;
        handlers = [state->loadHandlers copy];
        [state->loadHandlers removeAllObjects];
        pthread_cond_broadcast(&state->loadCond);
    }
    pthread_mutex_unlock(&state->loadLock);

    if (tok) {
        AVPECancelTokenCancel(tok);
        AVPECancelTokenRelease(tok);
    }
    for (void (^h)(void) in handlers)
        h();
    [handlers release];
}

- (void)_populateIfNeededFromMedia:(AVPEMedia *)media
{
    if (!media)
        return;
    AVAssetInternal *state = [self _internal];
    pthread_mutex_lock(&state->loadLock);
    if (state->loadState != 1 && state->loadState != 2) {
        pthread_mutex_unlock(&state->loadLock);
        return;
    }
    AVPopulateAssetStateLocked(state, self, media);
    state->loadState = 0;
    AVPECancelToken *tok = state->loadCancelToken;
    state->loadCancelToken = NULL;
    NSArray *handlers = [state->loadHandlers copy];
    [state->loadHandlers removeAllObjects];
    pthread_cond_broadcast(&state->loadCond);
    pthread_mutex_unlock(&state->loadLock);

    if (tok) {
        AVPECancelTokenCancel(tok);
        AVPECancelTokenRelease(tok);
    }
    for (void (^h)(void) in handlers)
        h();
    [handlers release];
}

- (BOOL)_isLoaded
{
    AVAssetInternal *state = [self _internal];
    pthread_mutex_lock(&state->loadLock);
    BOOL loaded = state->loadState != 1 && state->loadState != 2;
    pthread_mutex_unlock(&state->loadLock);
    return loaded;
}

- (void)_waitForLoad
{
    AVAssetInternal *state = [self _internal];
    pthread_mutex_lock(&state->loadLock);
    if (state->loadState == 1)
        [self _startLoadLocked];
    while (state->loadState == 2)
        pthread_cond_wait(&state->loadCond, &state->loadLock);
    pthread_mutex_unlock(&state->loadLock);
}

- (instancetype)initWithURL:(NSURL *)URL options:(NSDictionary<NSString *, id> *)options
{
    if ((self = [super init])) {
        AVAssetInternal *state = [self _internal];
        state->owner = self;
        state->URL = [URL copy];
        state->options = [options copy];

        if ([URL isFileURL]) {
            AVPEMedia *media = AVPEMediaOpen([[URL path] fileSystemRepresentation]);
            if (media) {
                AVPopulateAssetStateLocked(state, self, media);
                AVPEMediaClose(media);
            }
        } else if (AVPlaybackIsHTTPURL(URL)) {
            state->loadState = 1;
        }
    }
    return self;
}

- (CMTime)duration { [self _waitForLoad]; return [super duration]; }
- (CGSize)naturalSize { [self _waitForLoad]; return [super naturalSize]; }
- (BOOL)isPlayable { [self _waitForLoad]; return [super isPlayable]; }
- (BOOL)isReadable { [self _waitForLoad]; return [super isReadable]; }
- (NSArray<AVAssetTrack *> *)tracks { [self _waitForLoad]; return [super tracks]; }

- (AVKeyValueStatus)statusOfValueForKey:(NSString *)key error:(NSError **)outError
{
    AVAssetInternal *state = [self _internal];
    pthread_mutex_lock(&state->loadLock);
    int st = state->loadState;
    NSError *err = st == 3 ? [state->loadError retain] : nil;
    pthread_mutex_unlock(&state->loadLock);
    if (st == 1) {
        if (outError)
            *outError = nil;
        return AVKeyValueStatusUnknown;
    }
    if (st == 2) {
        if (outError)
            *outError = nil;
        return AVKeyValueStatusLoading;
    }
    if (st == 3) {
        if (outError)
            *outError = [err autorelease];
        else
            [err release];
        return AVKeyValueStatusFailed;
    }
    if (st == 4) {
        if (outError)
            *outError = nil;
        return AVKeyValueStatusCancelled;
    }
    return [super statusOfValueForKey:key error:outError];
}

- (void)loadValuesAsynchronouslyForKeys:(NSArray<NSString *> *)keys completionHandler:(void (^)(void))handler
{
    AVAssetInternal *state = [self _internal];
    pthread_mutex_lock(&state->loadLock);
    if (state->loadState == 1)
        [self _startLoadLocked];
    if (state->loadState == 2) {
        if (handler) {
            void (^copy)(void) = [handler copy];
            [state->loadHandlers addObject:copy];
            [copy release];
        }
        pthread_mutex_unlock(&state->loadLock);
        return;
    }
    pthread_mutex_unlock(&state->loadLock);
    [super loadValuesAsynchronouslyForKeys:keys completionHandler:handler];
}

- (NSURL *)URL { return [self _internal]->URL; }

- (NSArray<AVAssetVariant *> *)variants { return @[]; }

enum { kMaxUserDataBoxPayload = 64 << 20 };

// Calls visit for each box in [start, end) with its type and payload range; stops when visit
// returns NO or a box does not fit its parent (malformed input ends the walk, never crashes).
static void AVEachBox(int fd, uint64_t start, uint64_t end,
                      BOOL (^visit)(uint32_t type, uint64_t payload, uint64_t boxEnd))
{
    uint64_t off = start;
    while (end - off >= 8) {
        uint8_t h[16];
        if (pread(fd, h, 8, off) != 8)
            return;
        uint64_t size = ((uint64_t)h[0] << 24) | (h[1] << 16) | (h[2] << 8) | h[3];
        uint32_t type = ((uint32_t)h[4] << 24) | (h[5] << 16) | (h[6] << 8) | h[7];
        uint64_t header = 8;
        if (size == 1) {
            if (end - off < 16 || pread(fd, h + 8, 8, off + 8) != 8)
                return;
            size = 0;
            for (int i = 8; i < 16; i++)
                size = (size << 8) | h[i];
            header = 16;
        } else if (size == 0) {
            size = end - off;
        }
        if (size < header || size > end - off)
            return;
        if (!visit(type, off + header, off + size))
            return;
        off += size;
    }
}

// libavformat does not expose the udta children, so read them from the file.
- (NSArray *)_isoUserDataItems
{
    @synchronized (self) {
        AVAssetInternal *state = [self _internal];
        if (!state->userDataItems) {
            NSMutableArray *items = [NSMutableArray array];
            int fd = [state->URL isFileURL] ? open([[state->URL path] fileSystemRepresentation], O_RDONLY | O_CLOEXEC | O_NONBLOCK) : -1;
            struct stat st;
            off_t length = (fd >= 0 && fstat(fd, &st) == 0 && S_ISREG(st.st_mode)) ? st.st_size : -1;
            if (length > 0) {
                AVEachBox(fd, 0, length, ^BOOL(uint32_t type, uint64_t moov, uint64_t moovEnd) {
                    if (type != 'moov')
                        return YES;
                    AVEachBox(fd, moov, moovEnd, ^BOOL(uint32_t childType, uint64_t udta, uint64_t udtaEnd) {
                        if (childType != 'udta')
                            return YES;
                        AVEachBox(fd, udta, udtaEnd, ^BOOL(uint32_t itemType, uint64_t p, uint64_t pEnd) {
                            if (itemType == 0)
                                return NO;
                            if (pEnd - p > kMaxUserDataBoxPayload) {
                                NSLog(@"AVFoundation: skipping udta box larger than %d bytes", (int)kMaxUserDataBoxPayload);
                                return YES;
                            }
                            NSMutableData *payload = [NSMutableData dataWithLength:(NSUInteger)(pEnd - p)];
                            if (pread(fd, [payload mutableBytes], [payload length], p) == (ssize_t)[payload length]) {
                                AVMetadataItem *item = [[AVMetadataItem alloc] _initWithUserDataType:itemType payload:payload];
                                [items addObject:item];
                                [item release];
                            }
                            return YES;
                        });
                        return YES;
                    });
                    return NO;
                });
            }
            if (fd >= 0)
                close(fd);
            state->userDataItems = [items copy];
        }
        return state->userDataItems;
    }
}

+ (NSArray<NSString *> *)audiovisualTypes
{
    return [NSArray arrayWithObjects:
        @"public.movie",
        @"public.audio",
        @"com.apple.quicktime-movie",
        @"public.mpeg-4",
        nil];
}

+ (NSArray<NSString *> *)audiovisualMIMETypes
{
    return [NSArray arrayWithObjects:
        @"video/quicktime",
        @"video/mp4",
        @"audio/mp4",
        @"audio/mpeg",
        @"audio/wav",
        nil];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
