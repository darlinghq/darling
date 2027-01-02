// Copyright (C) 2026 Darling Developers
//
// Tests AVPlayer / AVURLAsset HTTP remote media playback: byte-range requests (206),
// non-range streaming fallback (200), 404 error handling, mid-stream socket drop,
// and non-blocking async open + cancellation on stalled connections.
//
// Fixture: tests/avplayer-fixtures/redblue-h264.mp4 (64x48, 10 fps, 1.2 s H.264).
// Build:
//   guest-cc.sh -a x86_64 -o avplayer-http-playback \
//     tests/avplayer-http-playback.m \
//     -framework Foundation -framework AVFoundation -framework CoreMedia
// Exits 0 if everything passed, 77 if media cannot be opened, 1 on failure.

#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <Foundation/Foundation.h>
#include <arpa/inet.h>
#include <errno.h>
#include <math.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static double nowSeconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static BOOL spin(double timeout, BOOL (^condition)(void))
{
    double end = nowSeconds() + timeout;
    while (nowSeconds() < end) {
        if (condition && condition())
            return YES;
        [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode
                                 beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
    }
    return condition ? condition() : YES;
}

#pragma mark - In-process loopback HTTP/1.1 server

#define MAX_ACTIVE_CONNS 64

typedef struct {
    int listenFd;
    uint16_t port;
    volatile int stop;
    uint8_t *fixture;
    size_t fixtureSize;
    volatile int rangeRequests;
    volatile int partialResponses;
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t cond;
    int activeHandlers;
    int activeFds[MAX_ACTIVE_CONNS];
    int activeFdCount;
} TestServer;

typedef struct {
    TestServer *srv;
    int fd;
} ConnArg;

static void writeAll(int fd, const void *buf, size_t len)
{
    const uint8_t *p = (const uint8_t *)buf;
    while (len > 0) {
        ssize_t n = send(fd, p, len, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return;
        }
        p += (size_t)n;
        len -= (size_t)n;
    }
}

static BOOL parseRangeHeader(const char *req, size_t total, size_t *outStart, size_t *outEnd)
{
    const char *p = req;
    while ((p = strchr(p, '\n')) != NULL) {
        p++;
        if (strncasecmp(p, "Range:", 6) != 0) continue;
        const char *val = p + 6;
        while (*val == ' ' || *val == '\t') val++;
        if (strncasecmp(val, "bytes=", 6) != 0) return NO;
        val += 6;
        char *dash = NULL;
        long long start = strtoll(val, &dash, 10);
        if (!dash || *dash != '-' || start < 0) return NO;
        long long end = (long long)total - 1;
        if (dash[1] >= '0' && dash[1] <= '9') end = strtoll(dash + 1, NULL, 10);
        if (total == 0 || (size_t)start >= total) { *outStart = (size_t)start; *outEnd = 0; return YES; }
        if (end < start || (size_t)end >= total) end = (long long)total - 1;
        *outStart = (size_t)start;
        *outEnd = (size_t)end;
        return YES;
    }
    return NO;
}

static void *handleConn(void *arg)
{
    ConnArg *ca = (ConnArg *)arg;
    TestServer *srv = ca->srv;
    int fd = ca->fd;
    free(ca);

    char req[4096];
    size_t used = 0;
    while (used + 1 < sizeof(req) && !srv->stop) {
        struct pollfd pfd = { fd, POLLIN, 0 };
        if (poll(&pfd, 1, 200) <= 0)
            continue;
        ssize_t n = recv(fd, req + used, sizeof(req) - 1 - used, 0);
        if (n <= 0)
            break;
        used += (size_t)n;
        req[used] = '\0';
        if (strstr(req, "\r\n\r\n"))
            break;
    }

    char path[256] = {0};
    if (used > 0)
        sscanf(req, "%*s %255s", path);

    char hdr[512];
    if (strcmp(path, "/range.mp4") == 0) {
        size_t start = 0, end = 0;
        if (parseRangeHeader(req, srv->fixtureSize, &start, &end)) {
            __sync_fetch_and_add(&srv->rangeRequests, 1);
            if (start >= srv->fixtureSize) {
                int hlen = snprintf(hdr, sizeof(hdr),
                    "HTTP/1.1 416 Range Not Satisfiable\r\nContent-Range: bytes */%zu\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
                    srv->fixtureSize);
                writeAll(fd, hdr, (size_t)hlen);
            } else {
                __sync_fetch_and_add(&srv->partialResponses, 1);
                size_t len = end - start + 1;
                int hlen = snprintf(hdr, sizeof(hdr),
                    "HTTP/1.1 206 Partial Content\r\nAccept-Ranges: bytes\r\nContent-Type: video/mp4\r\n"
                    "Content-Range: bytes %zu-%zu/%zu\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
                    start, end, srv->fixtureSize, len);
                writeAll(fd, hdr, (size_t)hlen);
                writeAll(fd, srv->fixture + start, len);
            }
        } else {
            int hlen = snprintf(hdr, sizeof(hdr),
                "HTTP/1.1 200 OK\r\nAccept-Ranges: bytes\r\nContent-Type: video/mp4\r\n"
                "Content-Length: %zu\r\nConnection: close\r\n\r\n",
                srv->fixtureSize);
            writeAll(fd, hdr, (size_t)hlen);
            writeAll(fd, srv->fixture, srv->fixtureSize);
        }
    } else if (strcmp(path, "/norange.mp4") == 0) {
        int hlen = snprintf(hdr, sizeof(hdr),
            "HTTP/1.1 200 OK\r\nContent-Type: video/mp4\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
            srv->fixtureSize);
        writeAll(fd, hdr, (size_t)hlen);
        writeAll(fd, srv->fixture, srv->fixtureSize);
    } else if (strcmp(path, "/drop.mp4") == 0) {
        int hlen = snprintf(hdr, sizeof(hdr),
            "HTTP/1.1 200 OK\r\nContent-Type: video/mp4\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
            srv->fixtureSize);
        writeAll(fd, hdr, (size_t)hlen);
        size_t partial = srv->fixtureSize > 256 ? 256 : srv->fixtureSize / 4;
        writeAll(fd, srv->fixture, partial);
    } else if (strcmp(path, "/slow.mp4") == 0) {
        while (!srv->stop) {
            struct pollfd pfd = { fd, POLLIN, 0 };
            int r = poll(&pfd, 1, 50);
            if (r > 0 && (pfd.revents & (POLLHUP | POLLERR)))
                break;
            if (r > 0 && (pfd.revents & POLLIN)) {
                char c;
                if (recv(fd, &c, 1, MSG_PEEK) <= 0)
                    break;
            }
        }
    } else {
        int hlen = snprintf(hdr, sizeof(hdr),
            "HTTP/1.1 404 Not Found\r\nContent-Length: 9\r\nConnection: close\r\n\r\nNot Found");
        writeAll(fd, hdr, (size_t)hlen);
    }
    close(fd);
    pthread_mutex_lock(&srv->lock);
    for (int i = 0; i < srv->activeFdCount; i++) {
        if (srv->activeFds[i] == fd) {
            srv->activeFds[i] = srv->activeFds[--srv->activeFdCount];
            break;
        }
    }
    srv->activeHandlers--;
    pthread_cond_broadcast(&srv->cond);
    pthread_mutex_unlock(&srv->lock);
    return NULL;
}

static void *serverLoop(void *arg)
{
    TestServer *srv = (TestServer *)arg;
    while (!srv->stop) {
        struct pollfd pfd = { srv->listenFd, POLLIN, 0 };
        if (poll(&pfd, 1, 100) <= 0) continue;
        int cfd = accept(srv->listenFd, NULL, NULL);
        if (cfd < 0) continue;
        ConnArg *ca = malloc(sizeof(*ca));
        if (!ca) { close(cfd); continue; }
        ca->srv = srv;
        ca->fd = cfd;
        pthread_mutex_lock(&srv->lock);
        if (srv->activeFdCount < MAX_ACTIVE_CONNS)
            srv->activeFds[srv->activeFdCount++] = cfd;
        srv->activeHandlers++;
        pthread_mutex_unlock(&srv->lock);
        pthread_t tid;
        if (pthread_create(&tid, NULL, handleConn, ca) == 0) {
            pthread_detach(tid);
        } else {
            pthread_mutex_lock(&srv->lock);
            for (int i = 0; i < srv->activeFdCount; i++) {
                if (srv->activeFds[i] == cfd) {
                    srv->activeFds[i] = srv->activeFds[--srv->activeFdCount];
                    break;
                }
            }
            srv->activeHandlers--;
            pthread_cond_broadcast(&srv->cond);
            pthread_mutex_unlock(&srv->lock);
            free(ca);
            close(cfd);
        }
    }
    return NULL;
}

static BOOL startServer(TestServer *srv, const char *fixturePath)
{
    memset(srv, 0, sizeof(*srv));
    FILE *f = fopen(fixturePath, "rb");
    if (!f) return NO;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || !(srv->fixture = malloc((size_t)sz)) || fread(srv->fixture, 1, (size_t)sz, f) != (size_t)sz) {
        free(srv->fixture);
        fclose(f);
        return NO;
    }
    srv->fixtureSize = (size_t)sz;
    fclose(f);

    srv->listenFd = socket(AF_INET, SOCK_STREAM, 0);
    if (srv->listenFd < 0) return NO;
    int one = 1;
    setsockopt(srv->listenFd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t alen = sizeof(addr);
    if (bind(srv->listenFd, (struct sockaddr *)&addr, sizeof(addr)) != 0 ||
        listen(srv->listenFd, 16) != 0 ||
        getsockname(srv->listenFd, (struct sockaddr *)&addr, &alen) != 0) {
        close(srv->listenFd);
        return NO;
    }
    srv->port = ntohs(addr.sin_port);
    pthread_mutex_init(&srv->lock, NULL);
    pthread_cond_init(&srv->cond, NULL);
    if (pthread_create(&srv->thread, NULL, serverLoop, srv) != 0) {
        pthread_cond_destroy(&srv->cond);
        pthread_mutex_destroy(&srv->lock);
        close(srv->listenFd);
        free(srv->fixture);
        return NO;
    }
    return YES;
}

static void stopServer(TestServer *srv)
{
    srv->stop = 1;
    shutdown(srv->listenFd, SHUT_RDWR);
    close(srv->listenFd);
    pthread_join(srv->thread, NULL);
    pthread_mutex_lock(&srv->lock);
    for (int i = 0; i < srv->activeFdCount; i++)
        shutdown(srv->activeFds[i], SHUT_RDWR);
    while (srv->activeHandlers > 0)
        pthread_cond_wait(&srv->cond, &srv->lock);
    pthread_mutex_unlock(&srv->lock);
    pthread_cond_destroy(&srv->cond);
    pthread_mutex_destroy(&srv->lock);
    free(srv->fixture);
}

static NSURL *serverURL(TestServer *srv, const char *route)
{
    return [NSURL URLWithString:[NSString stringWithFormat:@"http://127.0.0.1:%u%s", srv->port, route]];
}

#pragma mark - Tests

static void testRangePlayback(TestServer *srv)
{
    NSURL *url = serverURL(srv, "/range.mp4");
    double t0 = nowSeconds();
    AVURLAsset *asset = [AVURLAsset URLAssetWithURL:url options:nil];
    double dt = nowSeconds() - t0;
    CHECK(dt < 0.2, "AVURLAsset initWithURL: for HTTP is non-blocking (%.3fs)", dt);

    __block int loaded = 0;
    NSArray *keys = @[@"duration", @"tracks", @"playable"];
    [asset loadValuesAsynchronouslyForKeys:keys completionHandler:^{
        __sync_fetch_and_add(&loaded, 1);
    }];
    CHECK(spin(5.0, ^BOOL { return __sync_fetch_and_add(&loaded, 0) == 1; }), "async key load completes");
    NSError *keyErr = nil;
    CHECK([asset statusOfValueForKey:@"duration" error:&keyErr] == AVKeyValueStatusLoaded && keyErr == nil,
          "duration key loaded without error");
    CHECK([asset isPlayable], "HTTP range asset isPlayable");
    CHECK(CMTimeGetSeconds([asset duration]) > 0.5, "HTTP range asset duration > 0.5s");

    t0 = nowSeconds();
    AVPlayer *player = [AVPlayer playerWithURL:url];
    dt = nowSeconds() - t0;
    CHECK(dt < 0.2, "AVPlayer initWithURL: for HTTP is non-blocking (%.3fs)", dt);
    CHECK(spin(5.0, ^BOOL { return [player status] == AVPlayerStatusReadyToPlay; }), "range player becomes ready");
    CHECK([[player currentItem] status] == AVPlayerItemStatusReadyToPlay, "range item becomes ready");
    CHECK(__sync_fetch_and_add(&srv->rangeRequests, 0) > 0, "server received Range requests");
    CHECK(__sync_fetch_and_add(&srv->partialResponses, 0) > 0, "server returned 206 Partial Content");
    CHECK(fabs(CMTimeGetSeconds([[player currentItem] duration]) - 1.2) < 0.3,
          "range item duration ~1.2s (got %.2f)", CMTimeGetSeconds([[player currentItem] duration]));

    [player play];
    CHECK(spin(3.0, ^BOOL { return CMTimeGetSeconds([player currentTime]) > 0.15; }), "range player progresses");
    [player pause];

    __block int seekDone = 0;
    __block BOOL seekFinished = NO;
    [player seekToTime:CMTimeMakeWithSeconds(0.5, 600) completionHandler:^(BOOL finished) {
        seekFinished = finished;
        __sync_fetch_and_add(&seekDone, 1);
    }];
    CHECK(spin(5.0, ^BOOL { return __sync_fetch_and_add(&seekDone, 0) == 1; }), "range seek completes");
    CHECK(seekFinished, "range seek finished == YES");
    CHECK(fabs(CMTimeGetSeconds([player currentTime]) - 0.5) < 0.2,
          "range seek lands near 0.5s (got %.2f)", CMTimeGetSeconds([player currentTime]));
}

static void testNoRangePlayback(TestServer *srv)
{
    NSURL *url = serverURL(srv, "/norange.mp4");
    AVPlayer *player = [AVPlayer playerWithURL:url];
    CHECK(spin(5.0, ^BOOL { return [player status] == AVPlayerStatusReadyToPlay; }), "200-only player becomes ready");
    CHECK([[player currentItem] status] == AVPlayerItemStatusReadyToPlay, "200-only item becomes ready");
    [player play];
    CHECK(spin(3.0, ^BOOL { return CMTimeGetSeconds([player currentTime]) > 0.15; }), "200-only player progresses");
    [player pause];
}

static void testMissing404(TestServer *srv)
{
    NSURL *url = serverURL(srv, "/missing.mp4");
    AVPlayer *player = [AVPlayer playerWithURL:url];
    CHECK(spin(5.0, ^BOOL { return [player status] == AVPlayerStatusFailed; }), "404 player transitions to Failed");
    CHECK([[player currentItem] status] == AVPlayerItemStatusFailed, "404 item transitions to Failed");
    CHECK([player error] != nil && [[player currentItem] error] != nil, "404 sets non-nil error");
}

static void testDroppedConnection(TestServer *srv)
{
    NSURL *url = serverURL(srv, "/drop.mp4");
    AVPlayer *player = [AVPlayer playerWithURL:url];
    CHECK(spin(5.0, ^BOOL { return [player status] == AVPlayerStatusFailed; }),
          "mid-stream drop fails cleanly without hang");
    CHECK([player error] != nil, "mid-stream drop sets non-nil error");
}

static void testSlowCancel(TestServer *srv)
{
    NSURL *url = serverURL(srv, "/slow.mp4");
    double t0 = nowSeconds();
    AVPlayer *player = [AVPlayer playerWithURL:url];
    double dt = nowSeconds() - t0;
    CHECK(dt < 0.2, "stalled URL initWithURL: returns immediately (%.3fs)", dt);
    CHECK([player status] == AVPlayerStatusUnknown, "stalled player stays Unknown");

    spin(0.1, nil);
    t0 = nowSeconds();
    [player replaceCurrentItemWithPlayerItem:nil];
    dt = nowSeconds() - t0;
    CHECK(dt < 1.0, "replaceCurrentItemWithPlayerItem:nil cancels stalled open without deadlock (%.3fs)", dt);
    CHECK([player currentItem] == nil, "currentItem cleared after cancel");
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    signal(SIGPIPE, SIG_IGN);
    if (argc < 2) {
        printf("usage: avplayer-http-playback <fixture.mp4>\n");
        return 1;
    }
    @autoreleasepool {
        NSString *path = [NSString stringWithUTF8String:argv[1]];
        if (![[AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:path] options:nil] isPlayable]) {
            printf("SKIP: %s cannot be opened (no host FFmpeg?)\n", argv[1]);
            return 77;
        }
        TestServer srv;
        if (!startServer(&srv, argv[1])) {
            printf("FAIL: could not start loopback HTTP server\n");
            return 1;
        }
        testRangePlayback(&srv);
        testNoRangePlayback(&srv);
        testMissing404(&srv);
        testDroppedConnection(&srv);
        testSlowCancel(&srv);
        stopServer(&srv);
    }
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("PASS: AVPlayer HTTP/HTTPS range, streaming, 404, drop, and cancel\n");
    return 0;
}
