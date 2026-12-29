// Copyright (C) 2026 Lubos Dolezel
//
// Runs parts of darling-appleid (src/private-frameworks/AuthKit/tool) for authkit-appleid.py, which builds this program:
//   authkit-appleid-harness command HOME BASE-URL SERVER-SETTING ARGUMENT...   the program with a server of the test's own;
//                                                                              answers are lines of the standard input
//   authkit-appleid-harness terminal ...                                       the same with the program's own terminal
//   authkit-appleid-harness tls URL [CERTIFICATES]                             one request with the program's own transport
// The requests to Apple are sent to BASE-URL/apple/<host>/<path> instead. That is done here and not by the program, which
// has no way to be pointed at other servers.
#import "DAICommand.h"
#import "DAICrypto.h"
#import "DAIError.h"
#import "DAITerminal.h"
#include <mach-o/dyld.h>
#include <stdio.h>
#include <unistd.h>

@interface RewritingTransport : NSObject <DAITransport>
{
@public
    NSString *_base;
}
@end

@implementation RewritingTransport

- (DAIReply *)replyForRequest:(NSURLRequest *)request error:(NSError **)error
{
    NSString *address = [[request URL] absoluteString];

    if (![address hasPrefix:@"https://"]) {
        fprintf(stderr, "HARNESS: a request to Apple without https\n");
        exit(99);
    }

    NSMutableURLRequest *rewritten = [[request mutableCopy] autorelease];
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block DAIReply *reply = nil;

    [rewritten setURL:[NSURL URLWithString:[NSString stringWithFormat:@"%@/apple/%@", _base, [address substringFromIndex:8]]]];
    [[[NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration ephemeralSessionConfiguration]]
        dataTaskWithRequest:rewritten completionHandler:^(NSData *data, NSURLResponse *response, NSError *problem) {
            if (problem == nil) {
                reply = [[DAIReply alloc] initWithStatusCode:[(NSHTTPURLResponse *)response statusCode] body:data];
            }
            dispatch_semaphore_signal(done);
        }] resume];
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    dispatch_release(done);
    return [reply autorelease] ?: DAIFail(error, DAIMakeError(DAIErrorNetwork, @"The harness has no connection."));
}

@end

@interface PlainConsole : DAITerminal
@end

@implementation PlainConsole

- (NSString *)readLineWithPrompt:(NSString *)prompt
{
    char line[2048];

    fprintf(stderr, "%s\n", [prompt UTF8String]);
    return fgets(line, sizeof line, stdin) ? [NSString stringWithUTF8String:line] : nil;
}

- (DAISecret *)readSecretWithPrompt:(NSString *)prompt
{
    NSString *line = [self readLineWithPrompt:prompt];

    if (line == nil) {
        return nil;
    }
    line = [line substringToIndex:[line length] - 1]; // the line break
    return [DAISecret secretWithBytes:[line UTF8String] length:strlen([line UTF8String])];
}

@end

static int tryTransport(int argc, char **argv)
{
    NSData *certificates = argc > 3 ? [NSData dataWithContentsOfFile:[NSString stringWithUTF8String:argv[3]]] : nil;
    DAICurlTransport *transport = certificates ? [[DAICurlTransport alloc] initWithAdditionalCertificates:certificates]
        : [[DAICurlTransport alloc] init];
    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:[NSString stringWithUTF8String:argv[2]]]];
    NSError *error = nil;

    [request setHTTPMethod:@"POST"];
    [request setHTTPBody:[@"body" dataUsingEncoding:NSUTF8StringEncoding]];
    [request setValue:@"value" forHTTPHeaderField:@"X-Test"];

    DAIReply *reply = [transport replyForRequest:request error:&error];

    [transport release];
    if (reply == nil) {
        printf("error %s\n", [[error localizedDescription] UTF8String]);
        return 1;
    }
    printf("status %ld, %lu bytes: %.40s\n", (long)[reply statusCode], (unsigned long)[[reply body] length],
        [[[[NSString alloc] initWithData:[reply body] encoding:NSUTF8StringEncoding] autorelease] UTF8String]);
    return 0;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc > 2 && strcmp(argv[1], "tls") == 0) {
            return tryTransport(argc, argv);
        }
        BOOL terminal = argc > 1 && strcmp(argv[1], "terminal") == 0;

        if (argc < 5 || (!terminal && strcmp(argv[1], "command") != 0)) {
            return 98;
        }
        // The home directory has to be known before Foundation starts, and the setting has to be an argument of the process.
        const char *home = getenv("CFFIXED_USER_HOME");

        if (home == NULL || strcmp(home, argv[2]) != 0) {
            char path[4096];
            uint32_t size = sizeof path;
            char **arguments = calloc(argc + 3, sizeof *arguments);

            _NSGetExecutablePath(path, &size);
            memcpy(arguments, argv, argc * sizeof *argv);
            if (argv[4][0]) {
                arguments[argc] = "-AnisetteServerURL";
                arguments[argc + 1] = argv[4];
            }
            setenv("CFFIXED_USER_HOME", argv[2], 1);
            execv(path, arguments);
            perror("execv");
            return 98;
        }
        if (argv[4][0]) {
            argc -= 2;
        }

        NSMutableArray *arguments = [NSMutableArray array];
        RewritingTransport *transport = [[[RewritingTransport alloc] init] autorelease];

        for (int i = 5; i < argc; i++) {
            [arguments addObject:[NSString stringWithUTF8String:argv[i]]];
        }
        transport->_base = [[NSString alloc] initWithUTF8String:argv[3]];

        DAITerminal *console = [[[(terminal ? [DAITerminal class] : [PlainConsole class]) alloc] init] autorelease];

        return [[[[DAICommand alloc] initWithTransport:transport console:console] autorelease] runWithArguments:arguments];
    }
}
