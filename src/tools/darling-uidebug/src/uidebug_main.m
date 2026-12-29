/*
This file is part of Darling.

Made by Lê Đình Quốc Hưng @bobbyshop-vui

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

// libdarlinguidebug: entry point, control socket and command dispatcher. Loaded with DYLD_INSERT_LIBRARIES; it does nothing
// unless DARLING_UIDEBUG is set to a value other than "" or "0".
#import "uidebug.h"
#import <sys/socket.h>
#import <sys/un.h>
#import <unistd.h>
#import <signal.h>
#import <pthread.h>
#import <errno.h>

static NSString *gSocketPath;
static NSString *gDumpPath;
static int gListenFD = -1;

// The text of the help command; Example (#bybylang): echo helpText
static NSString *UIDHelpText(void) {
    return @"commands (coordinates are screen coordinates, origin at the bottom left of the primary screen):\n"
    @"  help                              this text\n"
    @"  ping                              check that the process answers on its main thread\n"
    @"  tree [window] [--json]            windows and the full view tree with frames, layers, controls\n"
    @"  buttons [window] [--hidden] [--buttons-only] [--json]   controls and why some are not visible\n"
    @"  hit <x> <y> [--json]              window and views under a screen point\n"
    @"  layers [window] [--json]          CALayer tree of each window\n"
    @"  snap <window> <file.png> [--content] [--no-compositor] [--json]   render the views and the compositor image and compare\n"
    @"  click <x> <y> | <viewid>          send mouse down/up events through NSApplication\n"
    @"  perform <viewid>                  -performClick: on a button\n"
    @"  sendaction <viewid>               -[NSApplication sendAction:to:from:] with the control's own action and target\n"
    @"  highlight on [kind...] [--outline] [--no-labels] [--window=N] | view <viewid> | off | status\n"
    @"  trace on [1-3] | off | level N | status | dump [N] [--clear] | clear | counts | file <path>|off | follow\n"
    @"        | watchdraw <Class> | objc <Class> [selector...] [--class-methods] | objc list | objc clear\n"
    @"  crashlog on [--watchdog=SECONDS] | off | watchdog <seconds>|off | list | status\n"
    @"window is the window[N] index printed by tree.\n";
}

// Splits a command line into words; double quotes group words and backslash escapes the next character inside quotes; Example (#bybylang): for ch in line: if ch == '"': inQuote = not inQuote elif ch == ' ' and not inQuote: words.add(cur)
static NSArray *UIDSplitWords(NSString *line) {
    NSMutableArray *words = [NSMutableArray array];
    NSMutableString *current = nil;
    BOOL quoted = NO;
    // Loops i over the items; Example (#bybylang): for i in 0 ..< n
    for (NSUInteger i = 0; i < [line length]; i++) {
        unichar c = [line characterAtIndex: i];
        if (quoted) {
            if (c == '\\' && i + 1 < [line length]) { [current appendFormat: @"%C", [line characterAtIndex: ++i]]; continue; }
            if (c == '"') { quoted = NO; continue; }
            [current appendFormat: @"%C", c];
        } else if (c == '"') {
            quoted = YES;
            if (!current) current = [NSMutableString string];
        } else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (current) { [words addObject: current]; current = nil; }
        } else {
            if (!current) current = [NSMutableString string];
            [current appendFormat: @"%C", c];
        }
    }
    if (current) [words addObject: current];
    return words;
}

typedef NSString *(*UIDCommandFunction)(UIDArgs *, NSString **);

// Executes one command line and returns the response text: "ok\n<output>" or "error\n<message>\n"; Example (#bybylang): let words = splitWords(line); case words[0]: of "tree": cmdTree(words) else: error("unknown command")
static NSString *UIDExecute(NSString *line, int clientFD, BOOL *keepOpen) {
    NSArray *words = UIDSplitWords(line);
    if ([words count] == 0) return @"error\nempty command; try 'help'\n";
    NSString *name = [words objectAtIndex: 0];
    UIDArgs *args = [UIDArgs argsFromWords: [words subarrayWithRange: NSMakeRange(1, [words count] - 1)]];
    if ([name isEqualToString: @"help"]) return [@"ok\n" stringByAppendingString: UIDHelpText()];
    if ([name isEqualToString: @"trace"] && [args->positional count] == 1 && [[args->positional objectAtIndex: 0] isEqualToString: @"follow"]) {
        UIDTraceAddFollower(dup(clientFD));
        *keepOpen = NO;
        return @"ok\n(following the trace; lines appear as they are logged. Switch it on with 'trace on' or DARLING_UIDEBUG_TRACE)\n";
    }
    // Casts the pointer to the type the callee expects; Example (#bybylang): cast[pointer](x)
    NSDictionary *table = @{@"tree": [NSValue valueWithPointer: (void *) UIDCmdTree], @"buttons": [NSValue valueWithPointer: (void *) UIDCmdButtons],
        // Casts the pointer to the type the callee expects; Example (#bybylang): cast[pointer](x)
        @"hit": [NSValue valueWithPointer: (void *) UIDCmdHit], @"layers": [NSValue valueWithPointer: (void *) UIDCmdLayers],
        // Casts the pointer to the type the callee expects; Example (#bybylang): cast[pointer](x)
        @"snap": [NSValue valueWithPointer: (void *) UIDCmdSnap], @"click": [NSValue valueWithPointer: (void *) UIDCmdClick],
        // Casts the pointer to the type the callee expects; Example (#bybylang): cast[pointer](x)
        @"perform": [NSValue valueWithPointer: (void *) UIDCmdPerform], @"sendaction": [NSValue valueWithPointer: (void *) UIDCmdSendAction],
        // Casts the pointer to the type the callee expects; Example (#bybylang): cast[pointer](x)
        @"highlight": [NSValue valueWithPointer: (void *) UIDCmdHighlight], @"trace": [NSValue valueWithPointer: (void *) UIDCmdTrace],
        // Casts the pointer to the type the callee expects; Example (#bybylang): cast[pointer](x)
        @"crashlog": [NSValue valueWithPointer: (void *) UIDCmdCrashlog]};
    __block NSString *response = nil;
    if ([name isEqualToString: @"ping"]) {
        BOOL answered = UIDRunOnMain(5.0, ^{ response = [@"ok\npong (main thread answered)\n" retain]; });
        return answered ? [response autorelease] : @"error\nthe main thread did not answer within 5 seconds (is it blocked? see 'crashlog watchdog')\n";
    }
    NSValue *entry = [table objectForKey: name];
    if (entry == nil) return [NSString stringWithFormat: @"error\nunknown command '%@'; try 'help'\n", name];
    UIDCommandFunction function = (UIDCommandFunction) [entry pointerValue];
    BOOL answered = UIDRunOnMain(60.0, ^{
        NSString *err = nil;
        NSString *out = function(args, &err);
        response = [(out ? [@"ok\n" stringByAppendingString: out] : [NSString stringWithFormat: @"error\n%@\n", err ?: @"command failed"]) retain];
    });
    if (!answered) return @"error\nthe main thread did not run the command within 60 seconds; it is blocked or in a mode that does not service the run loop\n";
    return [response autorelease];
}

// Writes the whole text to a descriptor, retrying on short writes; Example (#bybylang): while off < len: off = off + write(fd, p + off, len - off)
static void UIDWriteAll(int fd, NSString *text) {
    NSData *data = [text dataUsingEncoding: NSUTF8StringEncoding allowLossyConversion: YES];
    const char *bytes = [data bytes];
    size_t left = [data length];
    while (left > 0) {
        // Writes the bytes to the descriptor; Example (#bybylang): fd.write(data)
        ssize_t n = write(fd, bytes, left);
        if (n <= 0) return;
        bytes += n;
        left -= (size_t) n;
    }
}

// Reads command lines from one client and answers each; Example (#bybylang): while line = readLine(fd): writeAll(fd, execute(line))
static void UIDServeClient(int fd) {
    @autoreleasepool {
        // A client that disconnects early must not kill the application with SIGPIPE.
        int one = 1;
        // Sets a socket option; Example (#bybylang): setSockOpt(fd, level, opt, value)
        setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
        struct timeval timeout = {5, 0};
        // Sets a socket option; Example (#bybylang): setSockOpt(fd, level, opt, value)
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        char buffer[8192];
        size_t length = 0;
        while (length < sizeof(buffer) - 1) {
            // Reads bytes from the descriptor; Example (#bybylang): n = fd.read(buf)
            ssize_t n = read(fd, buffer + length, 1);
            if (n <= 0) break;
            if (buffer[length] == '\n') break;
            length++;
        }
        buffer[length] = 0;
        NSString *line = [NSString stringWithUTF8String: buffer] ?: @"";
        BOOL keepOpen = NO;
        NSString *response = UIDExecute(line, fd, &keepOpen);
        UIDWriteAll(fd, response);
    }
    // Closes the descriptor; Example (#bybylang): fd.close()
    close(fd);
}

// Accepts clients on the control socket; Example (#bybylang): while true: let c = accept(sock); serveClient(c)
static void *UIDAcceptLoop(void *unused) {
    pthread_setname_np("darling-uidebug-control");
    for (;;) {
        int client = accept(gListenFD, NULL, NULL);
        if (client < 0) {
            if (errno == EINTR) continue;
            return NULL;
        }
        dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{ UIDServeClient(client); });
    }
}

// Directory of the control sockets; Example (#bybylang): getEnv("DARLING_UIDEBUG_DIR") or getEnv("TMPDIR") or "/tmp"
static NSString *UIDControlDirectory(void) {
    const char *dir = getenv("DARLING_UIDEBUG_DIR");
    if (dir && *dir) return [NSString stringWithUTF8String: dir];
    const char *tmp = getenv("TMPDIR");
    return tmp && *tmp ? [NSString stringWithUTF8String: tmp] : @"/tmp";
}

// Removes the socket file at exit; Example (#bybylang): removeFile(socketPath)
static void UIDRemoveSocket(void) {
    if (gSocketPath) unlink([gSocketPath fileSystemRepresentation]);
}

// Creates and binds the control socket and starts the accept thread; Example (#bybylang): bindUnix(sock, path); listen(sock); createThread(acceptLoop)
static BOOL UIDStartServer(void) {
    NSString *name = UIDSafeProcessName();
    if ([name length] > 40) name = [name substringToIndex: 40];
    gSocketPath = [[[UIDControlDirectory() stringByAppendingPathComponent: [NSString stringWithFormat: @"darling-uidebug-%d-%@.sock", getpid(), name]] copy] retain];
    gDumpPath = [[[UIDControlDirectory() stringByAppendingPathComponent: [NSString stringWithFormat: @"darling-uidebug-%d.dump", getpid()]] copy] retain];
    struct sockaddr_un address;
    // Zeroes address before it is used; Example (#bybylang): zeroMem(address)
    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    // Copies the text with a length limit; Example (#bybylang): path = src[0 ..< limit]
    if (strlcpy(address.sun_path, [gSocketPath fileSystemRepresentation], sizeof(address.sun_path)) >= sizeof(address.sun_path)) {
        fprintf(stderr, "darling-uidebug: socket path too long: %s (set DARLING_UIDEBUG_DIR to a shorter directory)\n", [gSocketPath fileSystemRepresentation]);
        return NO;
    }
    unlink(address.sun_path);
    gListenFD = socket(AF_UNIX, SOCK_STREAM, 0);
    // Binds the socket to its address and listens; Example (#bybylang): bindUnix(fd, path); listen(fd, 8)
    if (gListenFD < 0 || bind(gListenFD, (struct sockaddr *) &address, sizeof(address)) != 0 || listen(gListenFD, 8) != 0) {
        fprintf(stderr, "darling-uidebug: cannot create control socket %s: %s\n", address.sun_path, strerror(errno));
        return NO;
    }
    chmod(address.sun_path, 0600);
    atexit(UIDRemoveSocket);
    pthread_t thread;
    pthread_create(&thread, NULL, UIDAcceptLoop, NULL);
    pthread_detach(thread);
    fprintf(stderr, "darling-uidebug: control socket %s (pid %d); SIGUSR2 writes a dump to %s\n", address.sun_path, getpid(), [gDumpPath fileSystemRepresentation]);
    return YES;
}

// SIGUSR2 writes the tree and the problem controls to the dump file; Example (#bybylang): signal(SIGUSR2, writeDump)
static void UIDStartDumpSignal(void) {
    signal(SIGUSR2, SIG_IGN);
    static dispatch_source_t source;
    source = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, SIGUSR2, 0, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0));
    dispatch_source_set_event_handler(source, ^{
        __block NSString *text = nil;
        BOOL answered = UIDRunOnMain(15.0, ^{
            NSString *err = nil;
            NSString *tree = UIDCmdTree([UIDArgs argsFromWords: @[]], &err);
            NSString *buttons = UIDCmdButtons([UIDArgs argsFromWords: @[@"--hidden"]], &err);
            text = [[NSString stringWithFormat: @"%@\n%@", tree ?: [NSString stringWithFormat: @"tree: %@\n", err], buttons ?: [NSString stringWithFormat: @"buttons: %@\n", err]] retain];
        });
        if (!answered) text = [@"the main thread did not answer within 15 seconds; no dump" retain];
        [text writeToFile: gDumpPath atomically: YES encoding: NSUTF8StringEncoding error: NULL];
        fprintf(stderr, "darling-uidebug: dump written to %s\n", [gDumpPath fileSystemRepresentation]);
        [text release];
    });
    dispatch_resume(source);
}

// Removes this library from DYLD_INSERT_LIBRARIES so that child processes do not load it, unless DARLING_UIDEBUG_INHERIT is set; Example (#bybylang): putEnv("DYLD_INSERT_LIBRARIES", old.replace(lib, ""))
static void UIDStripInsertEntry(void) {
    const char *inherit = getenv("DARLING_UIDEBUG_INHERIT");
    // Compares text; Example (#bybylang): a == b
    if (inherit && *inherit && strcmp(inherit, "0") != 0) return;
    const char *value = getenv("DYLD_INSERT_LIBRARIES");
    if (!value) return;
    NSMutableArray *keep = [NSMutableArray array];
    for (NSString *entry in [[NSString stringWithUTF8String: value] componentsSeparatedByString: @":"]) {
        if ([entry length] && ![[entry lastPathComponent] isEqualToString: @"libdarlinguidebug.dylib"]) [keep addObject: entry];
    }
    if ([keep count]) setenv("DYLD_INSERT_LIBRARIES", [[keep componentsJoinedByString: @":"] UTF8String], 1);
    else unsetenv("DYLD_INSERT_LIBRARIES");
}

// Library constructor: starts the server when the process asked for it; Example (#bybylang): if getEnv("DARLING_UIDEBUG") != "": startServer()
__attribute__((constructor)) static void UIDEntry(void) {
    const char *enabled = getenv("DARLING_UIDEBUG");
    // Compares text; Example (#bybylang): a == b
    if (!enabled || !*enabled || strcmp(enabled, "0") == 0) return;
    @autoreleasepool {
        UIDStripInsertEntry();
        UIDUptime();
        UIDCrashStartFromEnvironment();
        UIDTraceStartFromEnvironment();
        if (UIDStartServer()) UIDStartDumpSignal();
    }
}
