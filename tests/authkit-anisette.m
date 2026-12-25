// Copyright (C) 2026 Lubos Dolezel
//
// Machine data in AuthKit's request headers: Darling's own feature, described in src/private-frameworks/AuthKit/README.md.
// The program starts an anisette server of its own on 127.0.0.1 and runs itself once per case, with the settings and the
// home directory of that case, so the user's settings are not touched. Tasks are created but never resumed: nothing is sent
// to the hosts in the URLs. With macOS's AuthKit there is nothing to test, and the program stops before it creates any object.
// Takes about a minute, as it waits for the end of the lifetime of the machine data.
#import <Foundation/Foundation.h>
#include <arpa/inet.h>
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

@interface NSObject (AuthKit)
+ (id)currentDevice;
- (NSString *)uniqueDeviceIdentifier;
- (NSString *)serverFriendlyDescription;
- (id)initWithIdentifier:(NSString *)identifier;
- (NSDictionary *)appleIDHeadersForRequest:(NSURLRequest *)request;
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task
    getAppleIDHeadersForResponse:(NSHTTPURLResponse *)response
    completionHandler:(void (^)(BOOL, NSDictionary *))handler;
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task
    getAppleIDRequestOrHeadersForResponse:(NSHTTPURLResponse *)response
    completionHandler:(void (^)(BOOL, NSDictionary *, NSURLRequest *))handler;
@end

// The identifier 00 01 ... 0f, and what the protocol derives from it.
static NSString *const kDevice = @"00010203-0405-0607-0809-0A0B0C0D0E0F";
static NSString *const kIdentifierBase64 = @"AAECAwQFBgcICQoLDA0ODw==";
static NSString *const kLocalUser = @"be45cb2605bf36bebde684841a28f0fd43c69850a3dce5fedba69928ee3a8991";
static NSString *const kProvisioningBase64 = @"cHJvdmlzaW9uaW5n"; // "provisioning"
static NSString *const kServerDescription = @"<Server1,1> <macOS;1.0;1A1> <com.apple.AuthKit/1 (server/1.0)>";

static int failures;
static const char *caseName = "";

static void check(BOOL condition, NSString *what)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s: %s\n", caseName, [what UTF8String]);
        failures++;
    }
}

#pragma mark Server

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int headerRequests, infoRequests, badRequests, port;

// The first part of the path selects the behaviour: /<mode>/v3/get_headers.
static NSString *replyBody(NSString *mode, int number, int *status, NSString **extra)
{
    NSString *good = [NSString stringWithFormat:@"{\"result\":\"Headers\",\"X-Apple-I-MD\":\"otp-%d\",\"X-Apple-I-MD-M\":\"machine\","
        "\"X-Apple-I-MD-RINFO\":\"17106176\",\"X-Unknown\":\"unwanted\"}", number];

    if ([mode isEqual:@"slow"]) {
        usleep(500000);
    } else if ([mode isEqual:@"hang"]) {
        sleep(30);
    } else if ([mode isEqual:@"status500"]) {
        *status = 500;
    } else if ([mode isEqual:@"redirect"]) {
        *status = 307;
        *extra = [NSString stringWithFormat:@"Location: http://127.0.0.1:%d/ok/v3/get_headers\r\n", port];
    } else if ([mode isEqual:@"empty"]) {
        return @"";
    } else if ([mode isEqual:@"html"]) {
        return @"<html></html>";
    } else if ([mode isEqual:@"array"]) {
        return @"[1]";
    } else if ([mode isEqual:@"noresult"]) {
        return [good stringByReplacingOccurrencesOfString:@"\"Headers\"" withString:@"7"];
    } else if ([mode isEqual:@"number"]) {
        return [good stringByReplacingOccurrencesOfString:@"\"machine\"" withString:@"7"];
    } else if ([mode isEqual:@"missing"]) {
        return [good stringByReplacingOccurrencesOfString:@"X-Apple-I-MD-M" withString:@"X-Other"];
    } else if ([mode isEqual:@"newline"]) {
        return [good stringByReplacingOccurrencesOfString:@"machine" withString:@"machine\\r\\nX-Injected: yes"];
    } else if ([mode isEqual:@"error"]) {
        return @"{\"result\":\"GetHeadersError\",\"message\":\"server-text\"}";
    } else if ([mode isEqual:@"unprovisioned"]) {
        return @"{\"result\":\"GetHeadersError\",\"message\":\"server-text -45061\"}";
    } else if ([mode isEqual:@"large"]) {
        return [good stringByAppendingString:[@"" stringByPaddingToLength:100000 withString:@" " startingAtIndex:0]];
    }
    return good;
}

static void *serveConnection(void *argument)
{
    int fd = (int)(intptr_t)argument;

    @autoreleasepool {
        NSMutableData *request = [NSMutableData data];
        NSString *head = nil;
        NSUInteger length = 0, bodyStart = 0;

        for (;;) {
            char buffer[4096];
            ssize_t count = read(fd, buffer, sizeof buffer);

            if (count <= 0) {
                break;
            }
            [request appendBytes:buffer length:count];
            if (head == nil) {
                NSRange end = [request rangeOfData:[NSData dataWithBytes:"\r\n\r\n" length:4] options:0
                                             range:NSMakeRange(0, [request length])];
                if (end.location == NSNotFound) {
                    continue;
                }
                bodyStart = NSMaxRange(end);
                head = [[[NSString alloc] initWithBytes:[request bytes] length:bodyStart encoding:NSUTF8StringEncoding] autorelease];
                for (NSString *line in [head componentsSeparatedByString:@"\r\n"]) {
                    if ([[line lowercaseString] hasPrefix:@"content-length:"]) {
                        length = [[line substringFromIndex:15] integerValue];
                    }
                }
            }
            if ([request length] >= bodyStart + length) {
                break;
            }
        }
        if (head) {
            NSArray *words = [head componentsSeparatedByString:@" "];
            NSArray *path = [[words objectAtIndex:1] componentsSeparatedByString:@"/"];
            NSString *mode = [path count] > 1 ? [path objectAtIndex:1] : @"";
            NSString *body = @"", *extra = @"", *route = [NSString stringWithFormat:@"%@ %@", [words objectAtIndex:0], [path lastObject]];
            int status = 200, number;

            if ([route isEqual:@"POST get_headers"]) {
                NSData *data = [request subdataWithRange:NSMakeRange(bodyStart, length)];
                NSDictionary *expected = [NSDictionary dictionaryWithObjectsAndKeys:kIdentifierBase64, @"identifier",
                    kProvisioningBase64, @"adi_pb", nil];

                pthread_mutex_lock(&lock);
                number = ++headerRequests;
                if (![[NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] isEqual:expected]
                    || [[head lowercaseString] rangeOfString:@"x-apple"].location != NSNotFound) {
                    badRequests++;
                }
                pthread_mutex_unlock(&lock);
                body = replyBody(mode, number, &status, &extra);
            } else if ([route isEqual:@"GET client_info"]) {
                pthread_mutex_lock(&lock);
                infoRequests++;
                pthread_mutex_unlock(&lock);
                body = [mode isEqual:@"newline"] ? @"{\"client_info\":\"a\\nb\"}"
                    : [NSString stringWithFormat:@"{\"client_info\":\"%@\",\"user_agent\":\"x\"}", kServerDescription];
            } else {
                pthread_mutex_lock(&lock);
                badRequests++;
                pthread_mutex_unlock(&lock);
                status = 404;
            }

            NSString *reply = [NSString stringWithFormat:@"HTTP/1.1 %d X\r\nContent-Type: application/json\r\n%@Content-Length: %lu\r\n"
                "Connection: close\r\n\r\n%@", status, extra, (unsigned long)[body lengthOfBytesUsingEncoding:NSUTF8StringEncoding], body];
            const char *bytes = [reply UTF8String];
            size_t left = strlen(bytes);

            while (left > 0) {
                ssize_t count = write(fd, bytes, left);
                if (count <= 0) {
                    break;
                }
                bytes += count;
                left -= count;
            }
        }
    }
    close(fd);
    return NULL;
}

static void *acceptConnections(void *argument)
{
    for (;;) {
        int fd = accept((int)(intptr_t)argument, NULL, NULL);
        pthread_t thread;

        if (fd >= 0 && pthread_create(&thread, NULL, serveConnection, (void *)(intptr_t)fd) == 0) {
            pthread_detach(thread);
        }
    }
    return NULL;
}

// Returns a socket bound to 127.0.0.1 and its port.
static int bindLoopback(int *boundPort)
{
    struct sockaddr_in address = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    socklen_t length = sizeof address;
    int fd = socket(AF_INET, SOCK_STREAM, 0);

    if (fd < 0 || bind(fd, (struct sockaddr *)&address, sizeof address) != 0
        || getsockname(fd, (struct sockaddr *)&address, &length) != 0) {
        perror("FAIL: socket on 127.0.0.1");
        exit(1);
    }
    *boundPort = ntohs(address.sin_port);
    return fd;
}

#pragma mark Cases (in the child process)

static id appleIDSession;
static NSURLSession *urlSession;

static NSDictionary *headersFor(NSString *url)
{
    return [appleIDSession appleIDHeadersForRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:url]]];
}

static NSURLSessionTask *taskFor(NSString *url)
{
    return [urlSession dataTaskWithURL:[NSURL URLWithString:url]];
}

static void checkNoMachineData(NSDictionary *headers, NSString *what)
{
    NSSet *names = [NSSet setWithObjects:@"X-Apple-I-Client-Time", @"X-Apple-I-Locale", @"X-Apple-I-TimeZone", nil];

    check([[NSSet setWithArray:[headers allKeys]] isEqual:names], [@"only time, locale and time zone: " stringByAppendingString:what]);
}

static void checkMachineData(NSDictionary *headers, NSString *password, NSString *what)
{
    NSMutableDictionary *rest = [[headers mutableCopy] autorelease];

    [rest removeObjectsForKeys:[NSArray arrayWithObjects:@"X-Apple-I-Client-Time", @"X-Apple-I-Locale", @"X-Apple-I-TimeZone", nil]];
    check([headers count] == [rest count] + 3, [@"time, locale and time zone are there: " stringByAppendingString:what]);
    check([rest isEqual:[NSDictionary dictionaryWithObjectsAndKeys:password, @"X-Apple-I-MD", @"machine", @"X-Apple-I-MD-M",
        @"17106176", @"X-Apple-I-MD-RINFO", kLocalUser, @"X-Apple-I-MD-LU", kDevice, @"X-Mme-Device-Id", nil]],
        [@"machine data: " stringByAppendingString:what]);
}

// Asks as a session does and waits for the answer.
static BOOL ask(NSString *url, NSHTTPURLResponse *response, BOOL requestVariant, NSDictionary **headers)
{
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block BOOL answer = NO;
    __block NSDictionary *result = nil;
    NSDate *start = [NSDate date];

    if (requestVariant) {
        [appleIDSession URLSession:urlSession task:taskFor(url) getAppleIDRequestOrHeadersForResponse:response
            completionHandler:^(BOOL yes, NSDictionary *fields, NSURLRequest *request) {
                check(request == nil, @"the request is not replaced");
                answer = yes;
                result = [fields retain];
                dispatch_semaphore_signal(done);
            }];
    } else {
        [appleIDSession URLSession:urlSession task:taskFor(url) getAppleIDHeadersForResponse:response
            completionHandler:^(BOOL yes, NSDictionary *fields) {
                answer = yes;
                result = [fields retain];
                dispatch_semaphore_signal(done);
            }];
    }
    check(-[start timeIntervalSinceNow] < 0.4, @"asking does not wait for the server");
    check(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_SEC)) == 0, @"an answer arrives");
    *headers = [result autorelease];
    return answer;
}

static void runCase(NSString *name, NSString *identity)
{
    NSString *const apple = @"https://service.apple.com/x";
    id device = [NSClassFromString(@"AKDevice") currentDevice];
    NSDictionary *headers;

    if ([name isEqual:@"ok"]) {
        checkMachineData(headersFor(apple), @"otp-1", @"first request");
        checkMachineData(headersFor(@"https://APPLE.com:443/"), @"otp-1", @"apple.com itself, from the cache");
        checkMachineData([[[appleIDSession copy] autorelease] appleIDHeadersForRequest:
            [NSURLRequest requestWithURL:[NSURL URLWithString:apple]]], @"otp-1", @"a copy of the session");
        check(ask(apple, nil, NO, &headers), @"YES before a request");
        checkMachineData(headers, @"otp-1", @"for a task");
        check(ask(apple, nil, YES, &headers), @"YES before a request, request variant");
        checkMachineData(headers, @"otp-1", @"for a task, request variant");

        for (NSString *url in [NSArray arrayWithObjects:@"http://service.apple.com/", @"https://notapple.com/",
                 @"https://apple.com.evil.example/", @"https://evil.example/apple.com", @"https://apple.com@evil.example/",
                 @"https://evil.example/?x=.apple.com", @"https://apple.com.:443/", @"https://xapple.com/", @"https://apple.co/",
                 @"https://service.apple.com.evil.example/", @"https://127.0.0.1/", @"file:///apple.com", @"ftp://apple.com/", nil]) {
            checkNoMachineData(headersFor(url), url);
            check(ask(url, nil, YES, &headers), @"YES before a request to any URL");
            checkNoMachineData(headers, [@"task for " stringByAppendingString:url]);
        }
        checkNoMachineData([appleIDSession appleIDHeadersForRequest:nil], @"no request");

        // A response is never answered with YES, which would send the request again without end.
        for (int status = 431; status <= 444; status++) {
            NSHTTPURLResponse *response = [[[NSHTTPURLResponse alloc] initWithURL:[NSURL URLWithString:apple] statusCode:status
                HTTPVersion:@"HTTP/1.1" headerFields:nil] autorelease];

            check(!ask(apple, response, NO, &headers) && headers == nil, @"NO for a response");
            check(!ask(apple, response, YES, &headers) && headers == nil, @"NO for a response, request variant");
        }
        check([[device uniqueDeviceIdentifier] isEqual:kDevice], @"uniqueDeviceIdentifier is that of the identity");
        check([[device serverFriendlyDescription] isEqual:kServerDescription], @"serverFriendlyDescription is that of the server");
        check([[device serverFriendlyDescription] isEqual:kServerDescription], @"serverFriendlyDescription from the cache");
    } else if ([name isEqual:@"slow"]) {
        // Many tasks at the same time share one request to the server.
        dispatch_group_t group = dispatch_group_create();

        for (int i = 0; i < 40; i++) {
            dispatch_group_enter(group);
            if (i % 2) {
                [appleIDSession URLSession:urlSession task:taskFor(apple) getAppleIDHeadersForResponse:nil
                    completionHandler:^(BOOL answer, NSDictionary *fields) {
                        check(answer, @"YES before a request");
                        // Asking again from the handler must not deadlock.
                        checkMachineData(headersFor(apple), @"otp-1", @"from the handler");
                        checkMachineData(fields, @"otp-1", @"concurrent task");
                        dispatch_group_leave(group);
                    }];
            } else {
                dispatch_async(dispatch_get_global_queue(0, 0), ^{
                    checkMachineData(headersFor(apple), @"otp-1", @"concurrent call");
                    dispatch_group_leave(group);
                });
            }
        }
        check(dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 15 * NSEC_PER_SEC)) == 0, @"all answers arrive");
    } else if ([name isEqual:@"expiry"]) {
        checkMachineData(headersFor(apple), @"otp-1", @"first request");
        sleep(47);
        checkMachineData(headersFor(apple), @"otp-2", @"after the lifetime");
    } else if ([name isEqual:@"hang"]) {
        NSDate *start = [NSDate date];

        check(ask(apple, nil, NO, &headers), @"YES before a request");
        checkNoMachineData(headers, @"server that does not answer");
        check(-[start timeIntervalSinceNow] < 14, @"the waiting time is limited");
        start = [NSDate date];
        checkNoMachineData(headersFor(apple), @"soon after a failure");
        check(-[start timeIntervalSinceNow] < 1, @"no second wait soon after a failure");
    } else if ([name isEqual:@"description"]) {
        check([[device serverFriendlyDescription] isEqual:@"<Own1,1> <a> <b>"], @"client_info of the identity");
        checkMachineData(headersFor(apple), @"otp-1", @"adi_pb as a string");
    } else {
        // All other cases are failures, or there is no configuration.
        BOOL hasIdentity = [identity isEqual:@"yes"] && ![name hasPrefix:@"no-"] && ![name hasPrefix:@"bad-url"];
        NSString *description = [device serverFriendlyDescription];

        checkNoMachineData(headersFor(apple), @"failure");
        checkNoMachineData(headersFor(apple), @"failure, second request");
        check(ask(apple, nil, NO, &headers), @"YES before a request");
        checkNoMachineData(headers, @"failure, for a task");
        check([[device uniqueDeviceIdentifier] isEqual:kDevice] == hasIdentity, @"uniqueDeviceIdentifier");
        if (!hasIdentity || [name isEqual:@"dead"] || [name isEqual:@"newline"]) {
            check([description rangeOfString:@" <macOS;"].location != NSNotFound && ![description isEqual:kServerDescription],
                  @"serverFriendlyDescription is that of the system");
        }
    }
}

#pragma mark Parent process

// identity: "yes" (valid), "string" (adi_pb as a string, with client_info), "none", or a kind of invalid identity
static void writeIdentity(NSString *home, NSString *kind)
{
    NSString *directory = [home stringByAppendingPathComponent:@"Library/Application Support/org.darlinghq.AuthKit"];
    NSString *path = [directory stringByAppendingPathComponent:@"identity.plist"];
    NSMutableData *identifier = [NSMutableData data];
    NSMutableDictionary *identity = [NSMutableDictionary dictionary];
    id contents = identity;

    for (unsigned char i = 0; i < 16; i++) {
        [identifier appendBytes:&i length:1];
    }
    [identity setObject:identifier forKey:@"identifier"];
    [identity setObject:[@"provisioning" dataUsingEncoding:NSUTF8StringEncoding] forKey:@"adi_pb"];
    if ([kind isEqual:@"string"]) {
        [identity setObject:@"cHJvdmlz\n  aW9uaW5n\n" forKey:@"adi_pb"];
        [identity setObject:@"<Own1,1> <a> <b>" forKey:@"client_info"];
    } else if ([kind isEqual:@"short"]) {
        [identifier setLength:15];
    } else if ([kind isEqual:@"identifier-string"]) {
        [identity setObject:kDevice forKey:@"identifier"];
    } else if ([kind isEqual:@"no-adi"]) {
        [identity removeObjectForKey:@"adi_pb"];
    } else if ([kind isEqual:@"bad-adi"]) {
        [identity setObject:@"not base64!" forKey:@"adi_pb"];
    } else if ([kind isEqual:@"bad-info"]) {
        [identity setObject:@"a\r\nX-Injected: yes" forKey:@"client_info"];
    } else if ([kind isEqual:@"array"]) {
        contents = [NSArray array];
    }
    [[NSFileManager defaultManager] createDirectoryAtPath:directory withIntermediateDirectories:YES attributes:nil error:NULL];
    if ([kind isEqual:@"none"]) {
        [[NSFileManager defaultManager] removeItemAtPath:path error:NULL];
    } else if ([kind isEqual:@"garbage"]) {
        [@"garbage" writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:NULL];
    } else {
        [contents writeToFile:path atomically:YES];
    }
}

static void spawnCase(const char *program, NSString *home, NSString *name, NSString *url, NSString *identity,
                      int expectedHeaders, int expectedInfo, int expectedMessages)
{
    const char *arguments[] = { program, "--case", [name UTF8String], [identity UTF8String], "-AnisetteServerURL", [url UTF8String], NULL };
    posix_spawn_file_actions_t actions;
    NSMutableData *output = [NSMutableData data];
    char buffer[4096];
    int fds[2], status = -1, messages = 0;
    ssize_t count;
    pid_t pid;

    caseName = [name UTF8String];
    writeIdentity(home, identity);
    pthread_mutex_lock(&lock);
    headerRequests = infoRequests = badRequests = 0;
    pthread_mutex_unlock(&lock);
    if (url == nil) {
        arguments[4] = NULL;
    }
    pipe(fds);
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, fds[1], 2);
    posix_spawn_file_actions_addclose(&actions, fds[0]);
    posix_spawn_file_actions_addclose(&actions, fds[1]);
    if (posix_spawn(&pid, program, &actions, NULL, (char *const *)arguments, environ) != 0) {
        perror("FAIL: posix_spawn");
        exit(1);
    }
    posix_spawn_file_actions_destroy(&actions);
    close(fds[1]);
    while ((count = read(fds[0], buffer, sizeof buffer)) > 0) {
        [output appendBytes:buffer length:count];
    }
    close(fds[0]);
    waitpid(pid, &status, 0);

    NSString *text = [[[NSString alloc] initWithData:output encoding:NSUTF8StringEncoding] autorelease];
    for (NSString *line in [text componentsSeparatedByString:@"\n"]) {
        messages += [line rangeOfString:@"AuthKit: "].location != NSNotFound;
        if ([line hasPrefix:@"FAIL: "]) {
            fprintf(stderr, "%s\n", [line UTF8String]);
        }
    }
    check(status == 0, @"the case succeeds");
    check(messages == expectedMessages, [NSString stringWithFormat:@"%d messages instead of %d:\n%@", messages, expectedMessages, text]);
    for (NSString *secret in [NSArray arrayWithObjects:kDevice, kIdentifierBase64, kProvisioningBase64, kLocalUser, @"otp-",
             @"server-text", @"127.0.0.1", @"password", nil]) {
        check([text rangeOfString:secret options:NSCaseInsensitiveSearch].location == NSNotFound, @"messages do not contain private data");
    }
    pthread_mutex_lock(&lock);
    check(headerRequests == expectedHeaders && infoRequests == expectedInfo && badRequests == 0,
          [NSString stringWithFormat:@"%d, %d and %d requests instead of %d, %d and 0", headerRequests, infoRequests, badRequests,
              expectedHeaders, expectedInfo]);
    pthread_mutex_unlock(&lock);
    printf("%s (identity: %s) done\n", caseName, [identity UTF8String]);
    fflush(stdout);
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (!dlopen("/System/Library/PrivateFrameworks/AuthKit.framework/AuthKit", RTLD_NOW)) {
            fprintf(stderr, "FAIL: cannot load AuthKit: %s\n", dlerror());
            return 1;
        }

        Class client = NSClassFromString(@"DarlingAnisetteClient");
        if (client == Nil) {
            fprintf(stderr, "SKIP: this AuthKit has no anisette client\n");
            return 77;
        }

        if (argc > 3 && strcmp(argv[1], "--case") == 0) {
            caseName = argv[2];
            appleIDSession = [[NSClassFromString(@"AKAppleIDSession") alloc] initWithIdentifier:@"org.example.test"];
            urlSession = [NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration ephemeralSessionConfiguration]];
            runCase([NSString stringWithUTF8String:argv[2]], [NSString stringWithUTF8String:argv[3]]);
            return failures ? 1 : 0;
        }

        signal(SIGPIPE, SIG_IGN);
        int listener = bindLoopback(&port), deadPort;
        bindLoopback(&deadPort); // bound but not listening: connections are refused
        pthread_t thread;
        listen(listener, 64);
        pthread_create(&thread, NULL, acceptConnections, (void *)(intptr_t)listener);

        char program[4096], directory[] = "/tmp/authkit-anisette.XXXXXX";
        uint32_t size = sizeof program;
        _NSGetExecutablePath(program, &size);
        NSString *home = [NSString stringWithUTF8String:mkdtemp(directory)];
        setenv("CFFIXED_USER_HOME", directory, 1);

        NSString *base = [NSString stringWithFormat:@"http://127.0.0.1:%d/", port];
#define URL_FOR(mode) [base stringByAppendingString:mode]

        // The columns at the end: requests for headers, requests for client_info, messages.
        spawnCase(program, home, @"ok", URL_FOR(@"ok"), @"yes", 1, 1, 0);
        spawnCase(program, home, @"ok", URL_FOR(@"ok//"), @"yes", 1, 1, 0);
        spawnCase(program, home, @"ok", [NSString stringWithFormat:@"HTTP://LocalHost:%d/ok/", port], @"yes", 1, 1, 0);
        spawnCase(program, home, @"description", URL_FOR(@"ok"), @"string", 1, 0, 0);
        spawnCase(program, home, @"slow", URL_FOR(@"slow"), @"yes", 1, 0, 0);

        // Nothing is contacted and nothing is logged without the setting.
        spawnCase(program, home, @"no-setting", nil, @"yes", 0, 0, 0);
        spawnCase(program, home, @"no-identity", URL_FOR(@"ok"), @"none", 0, 0, 1);
        for (NSString *kind in [NSArray arrayWithObjects:@"short", @"identifier-string", @"no-adi", @"bad-adi", @"bad-info", @"array",
                 @"garbage", nil]) {
            spawnCase(program, home, @"bad-identity", URL_FOR(@"ok"), kind, 0, 0, 1);
        }
        for (NSString *url in [NSArray arrayWithObjects:@"", @"127.0.0.1", @"https://", @"ftp://127.0.0.1/", @"http://example.invalid/",
                 @"http://localhost.example.invalid/", @"http://127.0.0.1.example.invalid/",
                 [NSString stringWithFormat:@"http://user:password@127.0.0.1:%d/ok", port],
                 [NSString stringWithFormat:@"http://127.0.0.1:%d/ok?a=b", port],
                 [NSString stringWithFormat:@"http://127.0.0.1:%d/ok#a", port], nil]) {
            spawnCase(program, home, @"bad-url", url, @"yes", 0, 0, 1);
        }

        // The server fails: one attempt, then a pause, and one message per cause.
        spawnCase(program, home, @"dead", [NSString stringWithFormat:@"http://127.0.0.1:%d", deadPort], @"yes", 0, 0, 2);
        for (NSString *mode in [NSArray arrayWithObjects:@"status500", @"redirect", @"empty", @"html", @"array", @"noresult", @"number",
                 @"missing", @"error", @"unprovisioned", @"large", nil]) {
            spawnCase(program, home, mode, URL_FOR(mode), @"yes", 1, 1, 1);
        }
        spawnCase(program, home, @"newline", URL_FOR(@"newline"), @"yes", 1, 1, 2);
        spawnCase(program, home, @"hang", URL_FOR(@"hang"), @"yes", 1, 0, 1);
        spawnCase(program, home, @"expiry", URL_FOR(@"ok"), @"yes", 2, 0, 0);

        [[NSFileManager defaultManager] removeItemAtPath:home error:NULL];
        if (failures == 0) {
            printf("PASS: authkit-anisette\n");
        }
    }
    return failures ? 1 : 0;
}
