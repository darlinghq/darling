/*
 This file is part of Darling.
 Copyright (C) 2026 Darling Developers - GPLv3+ (see LICENSE).
*/

#import "AVHTTPMediaSource.h"
#import <Foundation/Foundation.h>
#include <libavformat/avio.h>
#include <libavutil/error.h>
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define HTTP_PROBE_BYTES (64 * 1024)
#define HTTP_READAHEAD_BYTES (256 * 1024)
#define HTTP_RING_CAPACITY (2 * 1024 * 1024)

static NSString *httpHeader(NSHTTPURLResponse *resp, NSString *name)
{
    NSDictionary *headers = [resp allHeaderFields];
    for (NSString *k in headers) {
        if ([k caseInsensitiveCompare:name] == NSOrderedSame)
            return [headers objectForKey:k];
    }
    return nil;
}

static int64_t parseContentRangeTotal(NSString *hdr)
{
    if (!hdr)
        return -1;
    const char *p = [hdr UTF8String];
    if (!p)
        return -1;
    while (*p == ' ' || *p == '\t')
        p++;
    if (strncasecmp(p, "bytes ", 6) != 0)
        return -1;
    p += 6;
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p < '0' || *p > '9')
        return -1;
    char *end = NULL;
    errno = 0;
    long long start = strtoll(p, &end, 10);
    if (errno == ERANGE || !end || *end != '-' || start < 0)
        return -1;
    p = end + 1;
    if (*p < '0' || *p > '9')
        return -1;
    errno = 0;
    long long rangeEnd = strtoll(p, &end, 10);
    if (errno == ERANGE || !end || *end != '/' || rangeEnd < start)
        return -1;
    p = end + 1;
    if (*p < '0' || *p > '9')
        return -1;
    errno = 0;
    long long total = strtoll(p, &end, 10);
    if (errno == ERANGE || !end || total <= rangeEnd)
        return -1;
    while (*end == ' ' || *end == '\t')
        end++;
    return (*end == '\0') ? (int64_t)total : -1;
}

struct AVPECancelToken {
    pthread_mutex_t lock;
    int refcount;
    bool cancelled;
    AVHTTPMediaSource *source;
};

AVPECancelToken *AVPECancelTokenCreate(void) {
    AVPECancelToken *t = calloc(1, sizeof(*t));
    if (!t) return NULL;
    pthread_mutex_init(&t->lock, NULL);
    t->refcount = 1;
    return t;
}
AVPECancelToken *AVPECancelTokenRetain(AVPECancelToken *t) {
    if (!t) return NULL;
    pthread_mutex_lock(&t->lock); t->refcount++; pthread_mutex_unlock(&t->lock);
    return t;
}
void AVPECancelTokenRelease(AVPECancelToken *t) {
    if (!t) return;
    pthread_mutex_lock(&t->lock); int left = --t->refcount; pthread_mutex_unlock(&t->lock);
    if (left == 0) { pthread_mutex_destroy(&t->lock); free(t); }
}
void AVPECancelTokenCancel(AVPECancelToken *t) {
    if (!t) return;
    pthread_mutex_lock(&t->lock);
    t->cancelled = true;
    if (t->source) AVHTTPMediaSourceCancel(t->source);
    pthread_mutex_unlock(&t->lock);
}
bool AVPECancelTokenIsCancelled(AVPECancelToken *t) {
    if (!t) return false;
    pthread_mutex_lock(&t->lock); bool c = t->cancelled; pthread_mutex_unlock(&t->lock);
    return c;
}

@interface AVHTTPFetchResult : NSObject {
@public
    pthread_mutex_t lock;
    dispatch_semaphore_t sem;
    BOOL done;
    NSData *data;
    NSHTTPURLResponse *response;
    NSError *error;
}
@end

@implementation AVHTTPFetchResult
- (instancetype)init {
    if ((self = [super init])) { pthread_mutex_init(&lock, NULL); sem = dispatch_semaphore_create(0); }
    return self;
}
- (void)dealloc {
    [data release]; [response release]; [error release];
    if (sem) dispatch_release(sem);
    pthread_mutex_destroy(&lock);
    [super dealloc];
}
@end

@interface AVHTTPStreamState : NSObject {
@public
    pthread_mutex_t lock;
    pthread_cond_t cond;
    BOOL cancelled, probeDone, probeFailed, isRange, streamEOF, streamError;
    int64_t totalSize, streamReceived;
    NSMutableData *probeData;
    uint8_t *ring;
    size_t ringCap, ringHead, ringLen;
}
@end

@implementation AVHTTPStreamState
- (instancetype)init {
    if ((self = [super init])) {
        pthread_mutex_init(&lock, NULL);
        pthread_cond_init(&cond, NULL);
        totalSize = -1;
    }
    return self;
}
- (void)dealloc {
    [probeData release]; free(ring);
    pthread_cond_destroy(&cond); pthread_mutex_destroy(&lock);
    [super dealloc];
}
@end

@interface AVHTTPStreamDelegate : NSObject <NSURLSessionDataDelegate> {
@public
    AVHTTPStreamState *state;
}
@end

@implementation AVHTTPStreamDelegate
- (void)dealloc { [state release]; [super dealloc]; }

- (void)URLSession:(NSURLSession *)s dataTask:(NSURLSessionDataTask *)t
didReceiveResponse:(NSURLResponse *)resp completionHandler:(void (^)(NSURLSessionResponseDisposition))cb
{
    NSHTTPURLResponse *http = [resp isKindOfClass:[NSHTTPURLResponse class]] ? (NSHTTPURLResponse *)resp : nil;
    NSInteger code = http ? [http statusCode] : 0;
    NSURLSessionResponseDisposition disp = NSURLSessionResponseCancel;
    pthread_mutex_lock(&state->lock);
    if (state->cancelled) {
        state->probeFailed = state->probeDone = YES;
    } else if (code == 206) {
        int64_t total = parseContentRangeTotal(httpHeader(http, @"Content-Range"));
        if (total > 0) {
            state->isRange = YES;
            state->totalSize = total;
            state->probeData = [[NSMutableData alloc] init];
            disp = NSURLSessionResponseAllow;
        } else {
            state->probeFailed = state->probeDone = YES;
        }
    } else if (code == 200) {
        int64_t len = [resp expectedContentLength];
        if (len < 0) {
            NSString *cl = httpHeader(http, @"Content-Length");
            if (cl) {
                char *end = NULL;
                errno = 0;
                long long v = strtoll([cl UTF8String], &end, 10);
                if (errno != ERANGE && end && *end == '\0' && v >= 0)
                    len = (int64_t)v;
            }
        }
        state->totalSize = len;
        state->ring = malloc(HTTP_RING_CAPACITY);
        state->ringCap = state->ring ? HTTP_RING_CAPACITY : 0;
        if (state->ring) disp = NSURLSessionResponseAllow;
        else state->probeFailed = YES;
        state->probeDone = YES;
    } else {
        state->probeFailed = state->probeDone = YES;
    }
    pthread_cond_broadcast(&state->cond);
    pthread_mutex_unlock(&state->lock);
    cb(disp);
}

- (void)URLSession:(NSURLSession *)s dataTask:(NSURLSessionDataTask *)t didReceiveData:(NSData *)data
{
    const uint8_t *bytes = [data bytes];
    size_t len = [data length];
    if (!bytes || len == 0) return;
    pthread_mutex_lock(&state->lock);
    if (state->cancelled) { pthread_mutex_unlock(&state->lock); return; }
    if (state->isRange) { [state->probeData appendBytes:bytes length:len]; pthread_mutex_unlock(&state->lock); return; }
    for (size_t off = 0; off < len && !state->cancelled; ) {
        while (state->ringLen == state->ringCap && !state->cancelled)
            pthread_cond_wait(&state->cond, &state->lock);
        if (state->cancelled) break;
        size_t chunk = (len - off < state->ringCap - state->ringLen) ? (len - off) : (state->ringCap - state->ringLen);
        size_t tail = (state->ringHead + state->ringLen) % state->ringCap;
        size_t first = (state->ringCap - tail < chunk) ? (state->ringCap - tail) : chunk;
        memcpy(state->ring + tail, bytes + off, first);
        if (chunk > first) memcpy(state->ring, bytes + off + first, chunk - first);
        state->ringLen += chunk;
        state->streamReceived += (int64_t)chunk;
        off += chunk;
        pthread_cond_broadcast(&state->cond);
    }
    pthread_mutex_unlock(&state->lock);
}

- (void)URLSession:(NSURLSession *)s task:(NSURLSessionTask *)t didCompleteWithError:(NSError *)error
{
    pthread_mutex_lock(&state->lock);
    if (!state->probeDone) {
        if (error || !state->isRange || [state->probeData length] == 0) state->probeFailed = YES;
        state->probeDone = YES;
    } else if (!state->isRange) {
        if (error || (state->totalSize > 0 && state->streamReceived < state->totalSize)) state->streamError = YES;
        state->streamEOF = YES;
    }
    pthread_cond_broadcast(&state->cond);
    pthread_mutex_unlock(&state->lock);
}
@end

struct AVHTTPMediaSource {
    pthread_mutex_t lock;
    bool cancelled, seekable;
    int64_t totalSize, pos, cacheOffset;
    NSURL *url;
    AVPECancelToken *cancelToken;
    NSURLSession *streamSession, *rangeSession;
    NSURLSessionDataTask *activeTask;
    AVHTTPFetchResult *activeFetch;
    AVHTTPStreamState *streamState;
    uint8_t *cache;
    size_t cacheLen;
};

static int range_fetch(AVHTTPMediaSource *src, int64_t start, int64_t end,
                       NSData **outData, NSHTTPURLResponse **outResp)
{
    @autoreleasepool {
        NSMutableURLRequest *req = [NSMutableURLRequest requestWithURL:src->url];
        [req setHTTPMethod:@"GET"];
        [req setValue:[NSString stringWithFormat:@"bytes=%lld-%lld", (long long)start, (long long)end]
            forHTTPHeaderField:@"Range"];
        AVHTTPFetchResult *box = [[AVHTTPFetchResult alloc] init];
        NSURLSessionDataTask *task = [src->rangeSession dataTaskWithRequest:req
                                                          completionHandler:^(NSData *data, NSURLResponse *resp, NSError *err) {
            pthread_mutex_lock(&box->lock);
            if (!box->done) {
                box->data = [data retain];
                if ([resp isKindOfClass:[NSHTTPURLResponse class]])
                    box->response = [(NSHTTPURLResponse *)resp retain];
                box->error = [err retain];
                box->done = YES;
                dispatch_semaphore_signal(box->sem);
            }
            pthread_mutex_unlock(&box->lock);
        }];
        pthread_mutex_lock(&src->lock);
        if (src->cancelled) {
            pthread_mutex_unlock(&src->lock);
            [box release];
            return AVERROR_EXIT;
        }
        src->activeTask = [task retain];
        src->activeFetch = [box retain];
        pthread_mutex_unlock(&src->lock);

        [task resume];
        dispatch_semaphore_wait(box->sem, DISPATCH_TIME_FOREVER);

        pthread_mutex_lock(&src->lock);
        bool wasCancelled = src->cancelled;
        if (src->activeTask == task) { [src->activeTask release]; src->activeTask = nil; }
        if (src->activeFetch == box) { [src->activeFetch release]; src->activeFetch = nil; }
        pthread_mutex_unlock(&src->lock);

        int ret = 0;
        if (wasCancelled) {
            ret = AVERROR_EXIT;
        } else {
            pthread_mutex_lock(&box->lock);
            if (box->error || !box->response) {
                ret = AVERROR(EIO);
            } else {
                *outResp = [box->response retain];
                *outData = [box->data retain];
            }
            pthread_mutex_unlock(&box->lock);
        }
        [box release];
        return ret;
    }
}

AVHTTPMediaSource *AVHTTPMediaSourceOpen(const char *urlStr, AVPECancelToken *cancelToken)
{
    if (!urlStr)
        return NULL;
    @autoreleasepool {
        NSURL *url = [NSURL URLWithString:[NSString stringWithUTF8String:urlStr]];
        if (!url)
            return NULL;
        AVHTTPMediaSource *src = calloc(1, sizeof(*src));
        if (!src)
            return NULL;
        pthread_mutex_init(&src->lock, NULL);
        src->totalSize = -1;
        src->url = [url retain];

        AVHTTPStreamState *state = [[AVHTTPStreamState alloc] init];
        src->streamState = state;

        if (cancelToken) {
            src->cancelToken = AVPECancelTokenRetain(cancelToken);
            pthread_mutex_lock(&cancelToken->lock);
            if (cancelToken->cancelled) {
                pthread_mutex_unlock(&cancelToken->lock);
                AVHTTPMediaSourceClose(src);
                return NULL;
            }
            cancelToken->source = src;
            pthread_mutex_unlock(&cancelToken->lock);
        }

        AVHTTPStreamDelegate *del = [[AVHTTPStreamDelegate alloc] init];
        del->state = [state retain];
        NSOperationQueue *q = [[NSOperationQueue alloc] init];
        [q setMaxConcurrentOperationCount:1];
        src->streamSession = [[NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration ephemeralSessionConfiguration]
                                                            delegate:del delegateQueue:q] retain];
        [del release]; [q release];

        NSMutableURLRequest *req = [NSMutableURLRequest requestWithURL:url];
        [req setHTTPMethod:@"GET"];
        [req setValue:[NSString stringWithFormat:@"bytes=0-%d", HTTP_PROBE_BYTES - 1] forHTTPHeaderField:@"Range"];
        NSURLSessionDataTask *task = [src->streamSession dataTaskWithRequest:req];
        pthread_mutex_lock(&src->lock);
        if (src->cancelled) { pthread_mutex_unlock(&src->lock); AVHTTPMediaSourceClose(src); return NULL; }
        src->activeTask = [task retain];
        pthread_mutex_unlock(&src->lock);
        [task resume];

        pthread_mutex_lock(&state->lock);
        while (!state->probeDone && !state->cancelled) pthread_cond_wait(&state->cond, &state->lock);
        BOOL failed = state->probeFailed || state->cancelled;
        BOOL isRange = state->isRange;
        int64_t totalSize = state->totalSize;
        NSData *initial = isRange ? [state->probeData copy] : nil;
        pthread_mutex_unlock(&state->lock);
        if (failed) { [initial release]; AVHTTPMediaSourceClose(src); return NULL; }

        src->seekable = isRange;
        src->totalSize = totalSize;
        if (isRange) {
            pthread_mutex_lock(&src->lock); [src->activeTask release]; src->activeTask = nil; pthread_mutex_unlock(&src->lock);
            [src->streamSession invalidateAndCancel]; [src->streamSession release]; src->streamSession = nil;
            size_t len = [initial length];
            src->cache = len > 0 ? malloc(len) : NULL;
            if (src->cache) { memcpy(src->cache, [initial bytes], len); src->cacheOffset = 0; src->cacheLen = len; }
            [initial release];
            src->rangeSession = [[NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration ephemeralSessionConfiguration]] retain];
        }
        return src;
    }
}

void AVHTTPMediaSourceCancel(AVHTTPMediaSource *src)
{
    if (!src)
        return;
    @autoreleasepool {
        pthread_mutex_lock(&src->lock);
        src->cancelled = true;
        NSURLSessionDataTask *task = [src->activeTask retain];
        AVHTTPFetchResult *box = [src->activeFetch retain];
        AVHTTPStreamState *state = [src->streamState retain];
        pthread_mutex_unlock(&src->lock);
        if (state) {
            pthread_mutex_lock(&state->lock);
            state->cancelled = YES;
            pthread_cond_broadcast(&state->cond);
            pthread_mutex_unlock(&state->lock);
            [state release];
        }
        if (task) { [task cancel]; [task release]; }
        if (box) {
            pthread_mutex_lock(&box->lock);
            if (!box->done) {
                box->done = YES;
                dispatch_semaphore_signal(box->sem);
            }
            pthread_mutex_unlock(&box->lock);
            [box release];
        }
    }
}

void AVHTTPMediaSourceClose(AVHTTPMediaSource *src)
{
    if (!src)
        return;
    @autoreleasepool {
        if (src->cancelToken) {
            pthread_mutex_lock(&src->cancelToken->lock);
            if (src->cancelToken->source == src)
                src->cancelToken->source = NULL;
            pthread_mutex_unlock(&src->cancelToken->lock);
            AVPECancelTokenRelease(src->cancelToken);
            src->cancelToken = NULL;
        }
        AVHTTPMediaSourceCancel(src);
        [src->streamSession invalidateAndCancel];
        [src->streamSession release];
        [src->rangeSession invalidateAndCancel];
        [src->rangeSession release];
        [src->activeTask release];
        [src->activeFetch release];
        [src->streamState release];
        [src->url release];
        free(src->cache);
        pthread_mutex_destroy(&src->lock);
        free(src);
    }
}

int AVHTTPMediaSourceRead(AVHTTPMediaSource *src, uint8_t *buffer, int size)
{
    if (!src || !buffer || size <= 0)
        return AVERROR(EINVAL);
    if (!src->seekable) {
        AVHTTPStreamState *state = src->streamState;
        pthread_mutex_lock(&state->lock);
        while (state->ringLen == 0 && !state->streamEOF && !state->cancelled)
            pthread_cond_wait(&state->cond, &state->lock);
        if (state->cancelled) { pthread_mutex_unlock(&state->lock); return AVERROR_EXIT; }
        if (state->ringLen == 0) {
            int e = state->streamError ? AVERROR(EIO) : AVERROR_EOF;
            pthread_mutex_unlock(&state->lock);
            return e;
        }
        size_t take = (size_t)size < state->ringLen ? (size_t)size : state->ringLen;
        size_t first = (state->ringCap - state->ringHead < take) ? (state->ringCap - state->ringHead) : take;
        memcpy(buffer, state->ring + state->ringHead, first);
        if (take > first) memcpy(buffer + first, state->ring, take - first);
        state->ringHead = (state->ringHead + take) % state->ringCap;
        state->ringLen -= take;
        src->pos += (int64_t)take;
        pthread_cond_broadcast(&state->cond);
        pthread_mutex_unlock(&state->lock);
        return (int)take;
    }
    pthread_mutex_lock(&src->lock);
    bool cancelled = src->cancelled;
    pthread_mutex_unlock(&src->lock);
    if (cancelled)
        return AVERROR_EXIT;
    if (src->totalSize >= 0 && src->pos >= src->totalSize)
        return AVERROR_EOF;
    if (src->cache && src->pos >= src->cacheOffset && src->pos < src->cacheOffset + (int64_t)src->cacheLen) {
        size_t off = (size_t)(src->pos - src->cacheOffset);
        size_t take = (size_t)size < (src->cacheLen - off) ? (size_t)size : (src->cacheLen - off);
        memcpy(buffer, src->cache + off, take);
        src->pos += (int64_t)take;
        return (int)take;
    }
    int64_t end = src->pos + HTTP_READAHEAD_BYTES - 1;
    if (src->totalSize > 0 && end >= src->totalSize)
        end = src->totalSize - 1;
    NSData *data = nil;
    NSHTTPURLResponse *resp = nil;
    int err = range_fetch(src, src->pos, end, &data, &resp);
    if (err < 0)
        return err;
    NSInteger code = [resp statusCode];
    [resp release];
    int ret;
    if (code == 416) {
        ret = AVERROR_EOF;
    } else if (code != 206 && !(code == 200 && src->pos == 0)) {
        ret = AVERROR(EIO);
    } else if ([data length] == 0) {
        ret = AVERROR_EOF;
    } else {
        size_t len = [data length];
        uint8_t *buf = malloc(len);
        if (!buf) {
            ret = AVERROR(ENOMEM);
        } else {
            memcpy(buf, [data bytes], len);
            free(src->cache);
            src->cache = buf;
            src->cacheOffset = src->pos;
            src->cacheLen = len;
            size_t take = (size_t)size < len ? (size_t)size : len;
            memcpy(buffer, buf, take);
            src->pos += (int64_t)take;
            ret = (int)take;
        }
    }
    [data release];
    return ret;
}

int64_t AVHTTPMediaSourceSeek(AVHTTPMediaSource *src, int64_t offset, int whence)
{
    if (!src)
        return AVERROR(EINVAL);
    if (whence & AVSEEK_SIZE)
        return src->totalSize;
    if (!src->seekable)
        return AVERROR(ENOSYS);
    whence &= ~AVSEEK_FORCE;
    int64_t next = (whence == SEEK_SET) ? offset : (whence == SEEK_CUR) ? (src->pos + offset) :
                   (whence == SEEK_END && src->totalSize >= 0) ? (src->totalSize + offset) : -1;
    if (next < 0)
        return AVERROR(EINVAL);
    src->pos = next;
    return next;
}

int64_t AVHTTPMediaSourceSize(const AVHTTPMediaSource *src) { return src ? src->totalSize : -1; }
bool AVHTTPMediaSourceIsSeekable(const AVHTTPMediaSource *src) { return src ? src->seekable : false; }
