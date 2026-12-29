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

// crashlog and watchdog: off unless DARLING_UIDEBUG_CRASHLOG / DARLING_UIDEBUG_WATCHDOG is set or the `crashlog` command is used.
//  - Fatal signals (SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE) and uncaught NSExceptions write a log with the backtrace of every
//    thread, the window/view state, and the recent trace lines. The signal handler itself only calls write(), open(), backtrace()
//    and nanosleep(); a helper thread, woken through a pipe, does the heavy part while the handler waits for it.
//  - The watchdog posts a heartbeat to the main queue and, when it is not answered within the threshold, writes a log (main thread
//    and all other thread backtraces, trace lines, window summary) and lets the application go on.
// Backtraces of other threads are taken by sending SIGURG to each thread (pthread_kill), whose handler calls backtrace().
#import "uidebug.h"
#import <signal.h>
#import <execinfo.h>
#import <pthread.h>
#import <unistd.h>
#import <fcntl.h>
#import <time.h>
#import <mach/mach.h>
#import <math.h>
#import <errno.h>

enum { kMaxFrames = 96, kMaxThreads = 256 };

static char gCrashPath[1100];
static int gWakePipe[2] = {-1, -1};
static volatile sig_atomic_t gCrashDone;
static volatile sig_atomic_t gCrashReported;
static void *gCrashFrames[kMaxFrames];
static volatile int gCrashFrameCount;
static volatile int gCrashSignal;
static void *volatile gCrashAddress;
static volatile pthread_t gCrashThread;
static pthread_t gMainThread;
static BOOL gSignalsInstalled, gExceptionInstalled;
static struct sigaction gOldActions[32];
static const int kFatalSignals[] = {SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE};
static NSUncaughtExceptionHandler *gPreviousExceptionHandler;

// Per-thread backtrace slots filled by the SIGURG handler.
static void *gThreadFrames[kMaxThreads][kMaxFrames];
static volatile int gThreadFrameCount[kMaxThreads];
static pthread_t gThreadIds[kMaxThreads];
static volatile int gThreadNext;
static volatile int gThreadDone;

// ---------------------------------------------------------------- async-signal-safe output

// Writes a C string to a descriptor without allocating, so it is safe in a signal handler; Example (#bybylang): discard write(fd, s, s.len)
static void UIDWriteStr(int fd, const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    // Writes the bytes to the descriptor; Example (#bybylang): fd.write(data)
    if (write(fd, s, n) < 0) return;
}

// Writes an unsigned number in the given base (10 or 16) without allocating; Example (#bybylang): var n = value; while n > 0: buf.add(digits[n mod base]); n = n div base
static void UIDWriteNum(int fd, unsigned long long value, unsigned base) {
    char buffer[32];
    int pos = (int) sizeof(buffer);
    if (value == 0) buffer[--pos] = '0';
    while (value > 0 && pos > 0) {
        buffer[--pos] = "0123456789abcdef"[value % base];
        value /= base;
    }
    // Writes the bytes to the descriptor; Example (#bybylang): fd.write(data)
    if (write(fd, buffer + pos, sizeof(buffer) - (size_t) pos) < 0) return;
}

// Name of a fatal signal for the log headline; Example (#bybylang): case sig: of SIGSEGV: "SIGSEGV" of SIGABRT: "SIGABRT" else: "signal"
static const char *UIDSignalName(int sig) {
    switch (sig) {
        case SIGSEGV: return "SIGSEGV"; case SIGBUS: return "SIGBUS"; case SIGILL: return "SIGILL";
        case SIGABRT: return "SIGABRT"; case SIGFPE: return "SIGFPE"; default: return "signal";
    }
}

// ---------------------------------------------------------------- thread backtraces

// Signal handler run on each thread when all backtraces are collected; Example (#bybylang): frames = backtrace(); store(frames)
static void UIDThreadBacktraceHandler(int sig) {
    int slot = __sync_fetch_and_add(&gThreadNext, 1);
    if (slot < kMaxThreads) {
        gThreadIds[slot] = pthread_self();
        gThreadFrameCount[slot] = backtrace(gThreadFrames[slot], kMaxFrames);
    }
    __sync_fetch_and_add(&gThreadDone, 1);
}

// Formats raw return addresses into lines of text; Example (#bybylang): for i, f in frames: lines.add(i & " " & symbolize(f))
static NSString *UIDFormatFrames(void *const *frames, int count) {
    NSMutableString *out = [NSMutableString string];
    char **symbols = backtrace_symbols((void *const *) frames, count);
    // Loops i over the items; Example (#bybylang): for i in 0 ..< n
    for (int i = 0; i < count; i++) [out appendFormat: @"    %2d  %p  %s\n", i, frames[i], symbols ? symbols[i] : "?"];
    // Releases the buffer symbols; Example (#bybylang): dealloc(symbols)
    free(symbols);
    return out;
}

// Backtraces of every thread of the process except `skip`. Threads that cannot be enumerated or do not answer are said so; Example (#bybylang): for t in threads: if t != skip: out.add(backtrace(t))
static NSString *UIDAllThreadBacktraces(pthread_t skip) {
    NSMutableString *out = [NSMutableString string];
    thread_act_array_t threads = NULL;
    mach_msg_type_number_t count = 0;
    if (task_threads(mach_task_self(), &threads, &count) != KERN_SUCCESS) {
        return [NSString stringWithFormat: @"  thread enumeration (task_threads) failed; only the calling thread can be shown\n"];
    }
    struct sigaction action, old;
    // Zeroes action before it is used; Example (#bybylang): zeroMem(action)
    memset(&action, 0, sizeof(action));
    action.sa_handler = UIDThreadBacktraceHandler;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    // Installs or restores the signal action; Example (#bybylang): sigaction(sig, action, old)
    sigaction(SIGURG, &action, &old);
    gThreadNext = 0;
    gThreadDone = 0;
    int sent = 0;
    int unknown = 0;
    for (mach_msg_type_number_t i = 0; i < count; i++) {
        pthread_t thread = pthread_from_mach_thread_np(threads[i]);
        if (thread == NULL) { unknown++; continue; }
        if (pthread_equal(thread, pthread_self()) || (skip && pthread_equal(thread, skip))) continue;
        if (pthread_kill(thread, SIGURG) == 0) sent++;
    }
    // Loops waited over the items; Example (#bybylang): for waited in 0 ..< n
    for (int waited = 0; waited < 200 && gThreadDone < sent; waited++) usleep(10000);
    int answered = gThreadDone < kMaxThreads ? gThreadDone : kMaxThreads;
    [out appendFormat: @"%u thread(s) in the process; backtraces for %d of %d signalled thread(s)%@\n", count, answered, sent,
        unknown ? [NSString stringWithFormat: @"; %d thread(s) have no pthread and are not shown", unknown] : @""];
    // Loops i over the items; Example (#bybylang): for i in 0 ..< n
    for (int i = 0; i < answered && i < gThreadNext; i++) {
        char name[64] = "";
        // Reads the name of a thread; Example (#bybylang): name = thread.name
        pthread_getname_np(gThreadIds[i], name, sizeof(name));
        uint64_t tid = 0;
        pthread_threadid_np(gThreadIds[i], &tid);
        [out appendFormat: @"  thread %llu%@ \"%s\":\n%@", tid, pthread_equal(gThreadIds[i], gMainThread) ? @" (MAIN)" : @"", name,
            UIDFormatFrames(gThreadFrames[i], gThreadFrameCount[i])];
    }
    if (answered < sent) [out appendFormat: @"  %d thread(s) did not answer (signal blocked or thread stuck in the kernel)\n", sent - answered];
    // Installs or restores the signal action; Example (#bybylang): sigaction(sig, action, old)
    sigaction(SIGURG, &old, NULL);
    for (mach_msg_type_number_t i = 0; i < count; i++) mach_port_deallocate(mach_task_self(), threads[i]);
    // Gives the thread list back to the kernel; Example (#bybylang): vmDeallocate(threads)
    vm_deallocate(mach_task_self(), (vm_address_t) threads, count * sizeof(thread_act_t));
    return out;
}

// ---------------------------------------------------------------- state and logs

// Process name with characters that are unsafe in a path replaced; Example (#bybylang): name.replace(unsafe, "_")
NSString *UIDSafeProcessName(void) {
    NSMutableString *name = [NSMutableString stringWithString: [[NSProcessInfo processInfo] processName] ?: @"process"];
    // Loops i over the items; Example (#bybylang): for i in 0 ..< n
    for (NSUInteger i = 0; i < [name length]; i++) {
        unichar c = [name characterAtIndex: i];
        BOOL ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_';
        if (!ok) [name replaceCharactersInRange: NSMakeRange(i, 1) withString: @"_"];
    }
    return name;
}

// Directory for the logs, created when missing; Example (#bybylang): createDir(dir)
NSString *UIDLogDirectory(void) {
    const char *dir = getenv("DARLING_UIDEBUG_LOG_DIR");
    NSString *path;
    if (dir && *dir) {
        path = [NSString stringWithUTF8String: dir];
    } else {
        const char *tmp = getenv("TMPDIR");
        path = [[tmp && *tmp ? [NSString stringWithUTF8String: tmp] : @"/tmp" stringByAppendingPathComponent: @"darling-uidebug-logs"] copy];
    }
    [[NSFileManager defaultManager] createDirectoryAtPath: path withIntermediateDirectories: YES attributes: nil error: NULL];
    return path;
}

// Plain-text dump of every window and view; Example (#bybylang): for w in windows: out.add(describe(w))
NSString *UIDStateText(void) {
    NSString *err = nil;
    UIDArgs *args = [UIDArgs argsFromWords: @[]];
    NSString *tree = UIDCmdTree(args, &err);
    return tree ?: [NSString stringWithFormat: @"(window state unavailable: %@)\n", err];
}

typedef NSString *(^UIDGuardedBlock)(void);
@interface UIDGuard : NSObject {
@public
    UIDGuardedBlock block;
    dispatch_semaphore_t done;
    NSString *result;
}
@end
@implementation UIDGuard
// Releases the instance variables; Example (#bybylang): release(self.field)
- (void) dealloc {
    [block release];
    [result release];
    dispatch_release(done);
    [super dealloc];
}
@end

// Thread entry of a guarded block; Example (#bybylang): block(); done = true
static void *UIDGuardMain(void *arg) {
    UIDGuard *guard = (UIDGuard *) arg;
    @autoreleasepool {
        NSString *r = guard->block();
        guard->result = [r retain];
    }
    dispatch_semaphore_signal(guard->done);
    [guard release];
    return NULL;
}

// Runs a block on a fresh thread and waits for it for a limited time; a block that hangs is left behind; Example (#bybylang): spawn(thread, block); wait(done, seconds)
static NSString *UIDGuardedRun(double seconds, UIDGuardedBlock block) {
    UIDGuard *guard = [[UIDGuard alloc] init];
    guard->block = [block copy];
    guard->done = dispatch_semaphore_create(0);
    [guard retain];
    pthread_t thread;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&thread, &attr, UIDGuardMain, guard) != 0) {
        [guard release];
        [guard release];
        return @"(could not start a thread for the state dump)\n";
    }
    pthread_attr_destroy(&attr);
    NSString *result = nil;
    if (dispatch_semaphore_wait(guard->done, dispatch_time(DISPATCH_TIME_NOW, (int64_t) (seconds * NSEC_PER_SEC))) == 0) result = [[guard->result retain] autorelease];
    [guard release];
    return result ?: @"(state dump timed out; the UI state could not be read)\n";
}

// The latest trace lines joined for the log; Example (#bybylang): recent(50).join("\n")
static NSString *UIDRecentTraceText(void) {
    NSArray *lines = UIDTraceRecent(200);
    return [lines count] ? [[lines componentsJoinedByString: @"\n"] stringByAppendingString: @"\n"] :
        @"(trace buffer is empty; enable it with DARLING_UIDEBUG_TRACE=1 or the trace command to have the last actions here)\n";
}

// Current time as text for the log file name and header; Example (#bybylang): now().format("yyyyMMdd-HHmmss")
static NSString *UIDTimestamp(void) {
    time_t now = time(NULL);
    struct tm parts;
    char buffer[64];
    localtime_r(&now, &parts);
    // Formats the time as text; Example (#bybylang): now().format("yyyy-MM-dd HH:mm:ss")
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &parts);
    return [NSString stringWithUTF8String: buffer];
}

// Optional pictures of the windows next to the log (DARLING_UIDEBUG_CRASH_SNAP=1), as the list of files written; Example (#bybylang): for w in windows: writePNG(snap(w), base & i & ".png")
static NSString *UIDCrashSnaps(NSString *basePath) {
    const char *want = getenv("DARLING_UIDEBUG_CRASH_SNAP");
    // Compares text; Example (#bybylang): a == b
    if (!want || !*want || strcmp(want, "0") == 0) return @"(window snapshots not requested; set DARLING_UIDEBUG_CRASH_SNAP=1)\n";
    NSMutableString *out = [NSMutableString string];
    for (NSWindow *window in UIDAllWindows()) {
        if (![window isVisible]) continue;
        NSString *file = [NSString stringWithFormat: @"%@.window%ld.png", basePath, (long) UIDWindowIndex(window)];
        NSString *err = nil;
        UIDArgs *args = [UIDArgs argsFromWords: @[[NSString stringWithFormat: @"%ld", (long) UIDWindowIndex(window)], file]];
        NSString *r = UIDCmdSnap(args, &err);
        [out appendFormat: @"%@\n", r ?: [NSString stringWithFormat: @"window[%ld] snapshot failed: %@", (long) UIDWindowIndex(window), err]];
    }
    return out;
}

// Assembles the complete text log. `crashBacktrace` is the already captured backtrace text of the faulting thread, if any; Example (#bybylang): log = kind & headline & backtraces & state & trace
static NSString *UIDBuildLog(NSString *kind, NSString *headline, NSString *crashBacktrace, pthread_t skip, BOOL withState, NSString *snapBase) {
    NSMutableString *out = [NSMutableString string];
    [out appendFormat: @"darling-uidebug %@ log\n  time: %@\n  process: %@ (pid %d)\n  %@\n\n", kind, UIDTimestamp(),
        [[NSProcessInfo processInfo] processName], getpid(), headline];
    if (crashBacktrace) [out appendFormat: @"== faulting thread ==\n%@\n", crashBacktrace];
    [out appendFormat: @"== all threads ==\n%@\n", UIDAllThreadBacktraces(skip)];
    [out appendFormat: @"== recent trace (oldest first) ==\n%@\n", UIDRecentTraceText()];
    if (withState) {
        [out appendFormat: @"== window and view state ==\n%@\n", UIDGuardedRun(4.0, ^NSString *{ return UIDStateText(); })];
        if (snapBase) [out appendFormat: @"== window snapshots ==\n%@\n", UIDGuardedRun(8.0, ^NSString *{ return UIDCrashSnaps(snapBase); })];
    }
    return out;
}

// Appends text to a file, creating it when needed; Example (#bybylang): f.open(path, fmAppend); f.write(text)
static BOOL UIDAppendFile(NSString *path, NSString *text) {
    FILE *f = fopen([path fileSystemRepresentation], "a");
    if (!f) return NO;
    fputs([text UTF8String], f);
    fclose(f);
    return YES;
}

// ---------------------------------------------------------------- fatal signals

// Runs in the faulting thread: only async-signal-safe calls, then waits for the helper thread; Example (#bybylang): write(fd, name(sig)); wake(helper); sleep()
static void UIDFatalHandler(int sig, siginfo_t *info, void *context) {
    if (!gCrashReported) {
        gCrashReported = 1;
        // Opens the file for writing; Example (#bybylang): f = open(path, fmWrite)
        int fd = open(gCrashPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) {
            UIDWriteStr(fd, "darling-uidebug fatal signal ");
            UIDWriteNum(fd, (unsigned) sig, 10);
            UIDWriteStr(fd, " (");
            UIDWriteStr(fd, UIDSignalName(sig));
            UIDWriteStr(fd, ") in pid ");
            UIDWriteNum(fd, (unsigned) getpid(), 10);
            UIDWriteStr(fd, ", fault address 0x");
            UIDWriteNum(fd, (unsigned long long) (uintptr_t) (info ? info->si_addr : NULL), 16);
            UIDWriteStr(fd, "\nfaulting thread raw frames (symbolised below when the helper thread could run):\n");
            gCrashFrameCount = backtrace(gCrashFrames, kMaxFrames);
            // Loops i over the items; Example (#bybylang): for i in 0 ..< n
            for (int i = 0; i < gCrashFrameCount; i++) {
                UIDWriteStr(fd, "  0x");
                UIDWriteNum(fd, (unsigned long long) (uintptr_t) gCrashFrames[i], 16);
                UIDWriteStr(fd, "\n");
            }
            // Closes the descriptor; Example (#bybylang): fd.close()
            close(fd);
        }
        gCrashSignal = sig;
        gCrashAddress = info ? info->si_addr : NULL;
        gCrashThread = pthread_self();
        // Writes the bytes to the descriptor; Example (#bybylang): fd.write(data)
        if (gWakePipe[1] >= 0 && write(gWakePipe[1], "c", 1) == 1) {
            struct timespec pause = {0, 50 * 1000 * 1000};
            // Loops i over the items; Example (#bybylang): for i in 0 ..< n
            for (int i = 0; i < 160 && !gCrashDone; i++) nanosleep(&pause, NULL);
        }
    }
    // The action was reset by SA_RESETHAND: returning re-runs the fault (or finishes abort()) with the default behaviour.
}

// Helper thread that writes the log while the faulting thread waits; Example (#bybylang): wait(signalled); log = buildLog(); append(path, log)
static void *UIDCrashHelper(void *unused) {
    pthread_setname_np("darling-uidebug-crash");
    for (;;) {
        char byte;
        // Reads bytes from the descriptor; Example (#bybylang): n = fd.read(buf)
        ssize_t n = read(gWakePipe[0], &byte, 1);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return NULL;
        @autoreleasepool {
            NSString *frames = UIDFormatFrames(gCrashFrames, gCrashFrameCount);
            uint64_t faultingTid = 0;
            pthread_threadid_np(gCrashThread, &faultingTid);
            NSString *headline = [NSString stringWithFormat: @"fatal %s, fault address %p, faulting thread %llu%@", UIDSignalName(gCrashSignal), gCrashAddress, faultingTid,
                                  pthread_equal(gCrashThread, gMainThread) ? @" (main thread)" : @""];
            NSString *base = [NSString stringWithUTF8String: gCrashPath];
            NSString *log = UIDBuildLog(@"crash", headline, frames, gCrashThread, YES, [base stringByDeletingPathExtension]);
            UIDAppendFile(base, [@"\n---- symbolised report ----\n" stringByAppendingString: log]);
            fprintf(stderr, "darling-uidebug: crash log written to %s\n", gCrashPath);
        }
        gCrashDone = 1;
    }
    return NULL;
}

// Uncaught Objective-C exception handler: logs the exception and its stack; Example (#bybylang): log(e.name, e.reason, e.callStack)
static void UIDExceptionHandler(NSException *exception) {
    if (!gCrashReported) {
        gCrashReported = 1;
        NSString *path = [UIDLogDirectory() stringByAppendingPathComponent: [NSString stringWithFormat: @"crash-%@-%d-exception.log", UIDSafeProcessName(), getpid()]];
        NSString *headline = [NSString stringWithFormat: @"uncaught exception %@: %@", [exception name], [exception reason]];
        NSString *stack = [[exception callStackSymbols] componentsJoinedByString: @"\n    "];
        NSString *log = UIDBuildLog(@"uncaught-exception", headline, [NSString stringWithFormat: @"    %@\n", stack], pthread_self(), YES,
                                    [path stringByDeletingPathExtension]);
        [log writeToFile: path atomically: NO encoding: NSUTF8StringEncoding error: NULL];
        fprintf(stderr, "darling-uidebug: exception log written to %s\n", [path fileSystemRepresentation]);
    }
    if (gPreviousExceptionHandler) gPreviousExceptionHandler(exception);
}

// Installs the signal and exception handlers; Example (#bybylang): for s in fatalSignals: sigaction(s, handler)
static void UIDInstallCrash(void) {
    if (gSignalsInstalled) return;
    // Warm up backtrace() so that its first call does not need to load code inside a signal handler.
    void *warm[4];
    backtrace(warm, 4);
    gMainThread = gMainThread ?: pthread_self();
    NSString *path = [UIDLogDirectory() stringByAppendingPathComponent: [NSString stringWithFormat: @"crash-%@-%d.log", UIDSafeProcessName(), getpid()]];
    // Copies the text with a length limit; Example (#bybylang): path = src[0 ..< limit]
    strlcpy(gCrashPath, [path fileSystemRepresentation], sizeof(gCrashPath));
    if (pipe(gWakePipe) != 0) return;
    pthread_t helper;
    pthread_create(&helper, NULL, UIDCrashHelper, NULL);
    pthread_detach(helper);
    // An alternate stack lets the handler run after a stack overflow of the installing thread.
    static char altStack[64 * 1024];
    stack_t ss = {.ss_sp = altStack, .ss_size = sizeof(altStack), .ss_flags = 0};
    sigaltstack(&ss, NULL);
    // Loops i over the items; Example (#bybylang): for i in 0 ..< n
    for (size_t i = 0; i < sizeof(kFatalSignals) / sizeof(kFatalSignals[0]); i++) {
        struct sigaction action;
        // Zeroes action before it is used; Example (#bybylang): zeroMem(action)
        memset(&action, 0, sizeof(action));
        action.sa_sigaction = UIDFatalHandler;
        sigemptyset(&action.sa_mask);
        action.sa_flags = SA_SIGINFO | SA_RESETHAND | SA_ONSTACK;
        // Installs or restores the signal action; Example (#bybylang): sigaction(sig, action, old)
        sigaction(kFatalSignals[i], &action, &gOldActions[kFatalSignals[i]]);
    }
    gSignalsInstalled = YES;
    gPreviousExceptionHandler = NSGetUncaughtExceptionHandler();
    NSSetUncaughtExceptionHandler(UIDExceptionHandler);
    gExceptionInstalled = YES;
}

// Restores the previous handlers; Example (#bybylang): for s in fatalSignals: sigaction(s, old[s])
static void UIDUninstallCrash(void) {
    if (!gSignalsInstalled) return;
    // Installs or restores the signal action; Example (#bybylang): sigaction(sig, action, old)
    for (size_t i = 0; i < sizeof(kFatalSignals) / sizeof(kFatalSignals[0]); i++) sigaction(kFatalSignals[i], &gOldActions[kFatalSignals[i]], NULL);
    if (gExceptionInstalled) NSSetUncaughtExceptionHandler(gPreviousExceptionHandler);
    gSignalsInstalled = gExceptionInstalled = NO;
    gCrashReported = 0;
    gCrashDone = 0;
}

// ---------------------------------------------------------------- watchdog

static volatile double gWatchdogThreshold;     // seconds; 0 = off
static volatile int gWatchdogGeneration;
static BOOL gWatchdogRunning;

// Watchdog thread: logs when the main thread stops answering; Example (#bybylang): while true: sleep(1); if now - lastPing > limit: log()
static void *UIDWatchdogMain(void *unused) {
    pthread_setname_np("darling-uidebug-watchdog");
    __block volatile int pending = 0;
    __block volatile double sentAt = 0;
    BOOL reported = NO;
    NSString *reportPath = nil;
    double reportedAt = 0;
    for (;;) {
        double threshold = gWatchdogThreshold;
        if (threshold <= 0) { gWatchdogRunning = NO; return NULL; }
        usleep((useconds_t) (fmax(0.1, threshold / 5.0) * 1000000));
        double now = UIDUptime();
        @autoreleasepool {
            if (!pending) {
                if (reported) {
                    UIDAppendFile(reportPath, [NSString stringWithFormat: @"\n[%@] main thread responded again after about %.1f s\n", UIDTimestamp(), now - reportedAt]);
                    fprintf(stderr, "darling-uidebug: main thread responding again (was frozen about %.1fs)\n", now - reportedAt);
                    reported = NO;
                }
                pending = 1;
                sentAt = now;
                dispatch_async(dispatch_get_main_queue(), ^{ pending = 0; });
            } else if (!reported && now - sentAt > threshold) {
                reported = YES;
                reportedAt = sentAt;
                // Kept (retained) because the recovery note is appended to this file in a later pass of the loop.
                [reportPath release];
                reportPath = [[UIDLogDirectory() stringByAppendingPathComponent: [NSString stringWithFormat: @"watchdog-%@-%d-%ld.log", UIDSafeProcessName(), getpid(), (long) time(NULL)]] retain];
                NSString *headline = [NSString stringWithFormat: @"the main thread did not run a queued block for %.1f s (threshold %.1f s)", now - sentAt, threshold];
                NSString *log = UIDBuildLog(@"watchdog", headline, nil, 0, NO, nil);
                log = [log stringByAppendingFormat: @"== window summary (best effort, read from the watchdog thread) ==\n%@\n", UIDGuardedRun(2.0, ^NSString *{
                    NSMutableString *s = [NSMutableString string];
                    for (NSWindow *w in UIDAllWindows()) [s appendFormat: @"  window[%ld] \"%@\" visible=%d frame=%@\n", (long) UIDWindowIndex(w), [w title], [w isVisible], NSStringFromRect([w frame])];
                    return s;
                })];
                [log writeToFile: reportPath atomically: NO encoding: NSUTF8StringEncoding error: NULL];
                fprintf(stderr, "darling-uidebug: main thread frozen for %.1fs; watchdog log written to %s\n", now - sentAt, [reportPath fileSystemRepresentation]);
            }
        }
    }
}

// Starts the watchdog thread with the given limit in seconds; Example (#bybylang): createThread(watchdogMain, limit)
static void UIDStartWatchdog(double seconds) {
    gWatchdogThreshold = seconds;
    if (seconds <= 0 || gWatchdogRunning) return;
    gWatchdogRunning = YES;
    pthread_t thread;
    pthread_create(&thread, NULL, UIDWatchdogMain, NULL);
    pthread_detach(thread);
}

// ---------------------------------------------------------------- command and environment

// The crashlog command: switches the crash and watchdog logs on or off; Example (#bybylang): case sub: of "on": installCrash() of "off": uninstallCrash()
NSString *UIDCmdCrashlog(UIDArgs *args, NSString **err) {
    NSArray *p = args->positional;
    NSString *sub = [p count] ? [p objectAtIndex: 0] : @"status";
    if ([sub isEqualToString: @"on"]) {
        UIDInstallCrash();
        if (!gSignalsInstalled) {
            if (err) *err = @"could not install the crash handlers (pipe creation failed)";
            return nil;
        }
        NSString *w = [args->options objectForKey: @"watchdog"];
        if (w) UIDStartWatchdog([w doubleValue]);
        return [NSString stringWithFormat: @"crash handlers installed; logs go to %@%@\n", UIDLogDirectory(), w ? [NSString stringWithFormat: @"; watchdog %.1fs", [w doubleValue]] : @""];
    }
    if ([sub isEqualToString: @"off"]) {
        UIDUninstallCrash();
        gWatchdogThreshold = 0;
        return @"crash handlers removed, watchdog stopped\n";
    }
    if ([sub isEqualToString: @"watchdog"]) {
        if ([p count] != 2) {
            if (err) *err = @"usage: crashlog watchdog <seconds>|off";
            return nil;
        }
        double s = [[p objectAtIndex: 1] isEqualToString: @"off"] ? 0 : [[p objectAtIndex: 1] doubleValue];
        if (s < 0.5 && s != 0) {
            if (err) *err = @"the watchdog threshold must be at least 0.5 seconds";
            return nil;
        }
        UIDStartWatchdog(s);
        return s > 0 ? [NSString stringWithFormat: @"watchdog on, threshold %.1fs, logs in %@\n", s, UIDLogDirectory()] : @"watchdog off\n";
    }
    if ([sub isEqualToString: @"list"]) {
        NSArray *files = [[NSFileManager defaultManager] contentsOfDirectoryAtPath: UIDLogDirectory() error: NULL];
        NSMutableString *out = [NSMutableString stringWithFormat: @"%@\n", UIDLogDirectory()];
        for (NSString *f in [files sortedArrayUsingSelector: @selector(compare:)]) [out appendFormat: @"  %@\n", f];
        return out;
    }
    if ([sub isEqualToString: @"status"]) {
        return [NSString stringWithFormat: @"crash handlers %@, uncaught-exception handler %@, watchdog %@; log directory %@\n", gSignalsInstalled ? @"installed" : @"off",
                gExceptionInstalled ? @"installed" : @"off", gWatchdogThreshold > 0 ? [NSString stringWithFormat: @"%.1fs", gWatchdogThreshold] : @"off", UIDLogDirectory()];
    }
    if (err) *err = @"usage: crashlog on [--watchdog=SECONDS] | off | watchdog <seconds>|off | list | status";
    return nil;
}

// Starts the logging that DARLING_UIDEBUG_CRASH and DARLING_UIDEBUG_WATCHDOG ask for; Example (#bybylang): if getEnv("DARLING_UIDEBUG_CRASH") != "": installCrash()
void UIDCrashStartFromEnvironment(void) {
    gMainThread = pthread_self();
    const char *crash = getenv("DARLING_UIDEBUG_CRASHLOG");
    // Compares text; Example (#bybylang): a == b
    if (crash && *crash && strcmp(crash, "0") != 0) {
        UIDInstallCrash();
        fprintf(stderr, "darling-uidebug: crash logging on; logs in %s\n", [UIDLogDirectory() fileSystemRepresentation]);
    }
    const char *watchdog = getenv("DARLING_UIDEBUG_WATCHDOG");
    // Compares text; Example (#bybylang): a == b
    if (watchdog && *watchdog && strcmp(watchdog, "0") != 0) {
        double seconds = atof(watchdog);
        if (seconds < 0.5) seconds = 5.0;
        UIDStartWatchdog(seconds);
        fprintf(stderr, "darling-uidebug: watchdog on (%.1fs); logs in %s\n", seconds, [UIDLogDirectory() fileSystemRepresentation]);
    }
}
