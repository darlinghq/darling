/*
 This file is part of Darling.
 Copyright (C) 2026 Darling Developers - GPLv3+ (see LICENSE).
*/

#import "AVHTTPMediaSource.h"
#import <Foundation/Foundation.h>
#include <libavutil/error.h>
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#define HTTP_PROBE_BYTES (64 * 1024)
#define HTTP_READAHEAD_BYTES (256 * 1024)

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
    NSRange slash = [hdr rangeOfString:@"/"];
    if (slash.location == NSNotFound || slash.location + 1 >= [hdr length])
        return -1;
    NSString *s = [[hdr substringFromIndex:slash.location + 1]
        stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
    if ([s isEqualToString:@"*"] || [s length] == 0)
        return -1;
    char *end = NULL;
    long long v = strtoll([s UTF8String], &end, 10);
    return (end && *end == '\0' && v > 0) ? (int64_t)v : -1;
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

struct AVHTTPMediaSource {
    pthread_mutex_t lock;
    bool cancelled, seekable;
    int64_t totalSize, pos, cacheOffset;
    NSURL *url;
    AVPECancelToken *cancelToken;
    NSURLSession *rangeSession;
    NSURLSessionDataTask *activeTask;
    AVHTTPFetchResult *activeFetch;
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
        src->rangeSession = [[NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration ephemeralSessionConfiguration]] retain];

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

        NSData *data = nil;
        NSHTTPURLResponse *resp = nil;
        int err = range_fetch(src, 0, HTTP_PROBE_BYTES - 1, &data, &resp);
        if (err < 0 || [resp statusCode] != 206 || [data length] == 0) {
            [data release];
            [resp release];
            AVHTTPMediaSourceClose(src);
            return NULL;
        }
        int64_t total = parseContentRangeTotal(httpHeader(resp, @"Content-Range"));
        [resp release];
        if (total <= 0) {
            [data release];
            AVHTTPMediaSourceClose(src);
            return NULL;
        }
        src->seekable = true;
        src->totalSize = total;
        size_t len = [data length];
        src->cache = malloc(len);
        if (src->cache) {
            memcpy(src->cache, [data bytes], len);
            src->cacheOffset = 0;
            src->cacheLen = len;
        }
        [data release];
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
        pthread_mutex_unlock(&src->lock);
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
        [src->rangeSession invalidateAndCancel];
        [src->rangeSession release];
        [src->activeTask release];
        [src->activeFetch release];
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
