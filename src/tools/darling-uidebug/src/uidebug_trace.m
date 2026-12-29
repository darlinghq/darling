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

// The trace command: a time-ordered log of actions, events, window changes, display calls and chosen Objective-C calls.
// Everything is installed through the public Objective-C runtime (method_setImplementation) and notifications, and only
// after the trace is switched on with the command or DARLING_UIDEBUG_TRACE.
#import "uidebug.h"
#import <objc/runtime.h>
#import <objc/message.h>
#import <pthread.h>
#import <unistd.h>
#import <stdarg.h>

// ---------------------------------------------------------------- the log

static NSLock *gLock;
static NSMutableArray *gRing;
static NSMutableArray *gFollowers;     // NSNumber file descriptors
static int gLevel;
static FILE *gFile;
static BOOL gToStderr;
static NSMutableDictionary *gCounts;   // label -> NSNumber

// Opens the trace file or stderr as the sink; Example (#bybylang): sink = open(getEnv("DARLING_UIDEBUG_TRACE_FILE"), fmAppend)
static void UIDTraceSetup(void) {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        gLock = [[NSLock alloc] init];
        gRing = [[NSMutableArray alloc] init];
        gFollowers = [[NSMutableArray alloc] init];
        gCounts = [[NSMutableDictionary alloc] init];
    });
}

// Appends a line to the trace when the level is high enough; Example (#bybylang): if level <= traceLevel: sink.writeLine(uptime() & " " & text)
void UIDTraceLog(int level, NSString *format, ...) {
    UIDTraceSetup();
    if (level > gLevel || gLevel <= 0) return;
    va_list list;
    va_start(list, format);
    NSString *body = [[NSString alloc] initWithFormat: format arguments: list];
    va_end(list);
    uint64_t tid = 0;
    pthread_threadid_np(NULL, &tid);
    NSString *line = [NSString stringWithFormat: @"[+%9.3f %@] %@", UIDUptime(), pthread_main_np() ? @"main" : [NSString stringWithFormat: @"t%llu", tid], body];
    [body release];
    [gLock lock];
    [gRing addObject: line];
    if ([gRing count] > 5000) [gRing removeObjectsInRange: NSMakeRange(0, [gRing count] - 5000)];
    if (gFile) {
        fprintf(gFile, "%s\n", [line UTF8String]);
        fflush(gFile);
    }
    if (gToStderr) fprintf(stderr, "%s\n", [line UTF8String]);
    if ([gFollowers count]) {
        NSData *data = [[line stringByAppendingString: @"\n"] dataUsingEncoding: NSUTF8StringEncoding];
        for (NSNumber *fd in [[gFollowers copy] autorelease]) {
            // Writes the bytes to the descriptor; Example (#bybylang): fd.write(data)
            ssize_t written = write([fd intValue], [data bytes], [data length]);
            if (written != (ssize_t) [data length]) {
                // Closes the descriptor; Example (#bybylang): [fd intValue].close()
                close([fd intValue]);
                [gFollowers removeObject: fd];
            }
        }
    }
    [gLock unlock];
}

// The most recent trace lines, oldest first; Example (#bybylang): ring[^count..^1]
NSArray *UIDTraceRecent(NSUInteger count) {
    UIDTraceSetup();
    [gLock lock];
    NSUInteger n = [gRing count];
    NSArray *tail = [gRing subarrayWithRange: NSMakeRange(n > count ? n - count : 0, n > count ? count : n)];
    [gLock unlock];
    return tail;
}

// Adds a socket that receives every new trace line; Example (#bybylang): followers.add(fd)
void UIDTraceAddFollower(int fd) {
    UIDTraceSetup();
    [gLock lock];
    [gFollowers addObject: @(fd)];
    [gLock unlock];
}

// Counts one event kind; Example (#bybylang): counts[key] += 1
static void UIDCount(NSString *key) {
    UIDTraceSetup();
    [gLock lock];
    [gCounts setObject: @([[gCounts objectForKey: key] longValue] + 1) forKey: key];
    [gLock unlock];
}

// ---------------------------------------------------------------- hooks

// Name of an event type for the trace; Example (#bybylang): case type: of 1: "LeftMouseDown" else: $type
static NSString *UIDEventTypeName(NSInteger type) {
    switch (type) {
        case 1: return @"leftMouseDown"; case 2: return @"leftMouseUp"; case 3: return @"rightMouseDown"; case 4: return @"rightMouseUp";
        case 5: return @"mouseMoved"; case 6: return @"leftMouseDragged"; case 7: return @"rightMouseDragged"; case 8: return @"mouseEntered";
        case 9: return @"mouseExited"; case 10: return @"keyDown"; case 11: return @"keyUp"; case 12: return @"flagsChanged";
        case 13: return @"appKitDefined"; case 14: return @"systemDefined"; case 15: return @"applicationDefined"; case 16: return @"periodic";
        case 17: return @"cursorUpdate"; case 22: return @"scrollWheel"; case 25: return @"otherMouseDown"; case 26: return @"otherMouseUp";
        case 27: return @"otherMouseDragged"; case 30: return @"magnify"; case 31: return @"swipe"; case 18: return @"rotate";
        default: return [NSString stringWithFormat: @"type%ld", (long) type];
    }
}

// Events that arrive in large numbers and are only logged at level 3; Example (#bybylang): type in {mouseMoved, mouseDragged}
static BOOL UIDEventIsNoisy(NSInteger type) {
    return type == 5 || type == 6 || type == 7 || type == 27 || type == 22 || type == 12 || type == 16 || type == 17 || type == 8 || type == 9;
}

static IMP gOrigSendAction, gOrigSendEvent, gOrigOrderWindow, gOrigReportException;
static BOOL gHooksInstalled;

// Short label of a window for the trace; Example (#bybylang): w.title & "#" & w.windowNumber
static NSString *UIDWindowLabel(NSWindow *window) {
    if (window == nil) return @"none";
    return [NSString stringWithFormat: @"window[%ld] #%ld \"%@\"", (long) UIDWindowIndex(window), (long) [window windowNumber], [window title]];
}

// Hooks a void, argument-less method that is a display call; calls are counted per window and logged at level 3; Example (#bybylang): swizzle(cls, sel, proc (self) = count(self); orig(self))
static void UIDHookDisplay(Class cls, SEL sel, BOOL isView) {
    Method method = class_getInstanceMethod(cls, sel);
    if (!method) return;
    IMP original = method_getImplementation(method);
    NSString *selName = NSStringFromSelector(sel);
    IMP replacement = imp_implementationWithBlock(^(id self) {
        NSWindow *window = isView ? [(NSView *) self window] : (NSWindow *) self;
        NSString *key = [NSString stringWithFormat: @"-[%@ %@] %@", isView ? @"NSView" : @"NSWindow", selName,
                         window ? [NSString stringWithFormat: @"window[%ld]", (long) UIDWindowIndex(window)] : @"no window"];
        if (gLevel > 0) {
            UIDCount(key);
            UIDTraceLog(3, @"%@ %@ on %@", selName, isView ? @"view" : @"window", isView ? [NSString stringWithFormat: @"<%@ %@>", UIDClassName(self), UIDViewID(self)] : UIDWindowLabel(window));
        }
        ((void (*)(id, SEL))original)(self, sel);
    });
    method_setImplementation(method, replacement);
}

// Installs every hook once; needs NSApp to find the application class that is really in use; Example (#bybylang): for cls, sel in hooks: hookDisplay(cls, sel)
static BOOL UIDInstallHooks(NSString **err) {
    if (gHooksInstalled) return YES;
    if (!UIDRequireApp(err)) return NO;
    UIDTraceSetup();
    Class appClass = object_getClass(NSApp);

    Method m = class_getInstanceMethod(appClass, @selector(sendAction:to:from:));
    if (m) {
        gOrigSendAction = method_getImplementation(m);
        method_setImplementation(m, imp_implementationWithBlock(^BOOL(id self, SEL action, id target, id sender) {
            NSString *senderDesc = sender ? [NSString stringWithFormat: @"<%@ %@>", UIDClassName(sender), UIDViewID(sender)] : @"nil";
            if ([sender isKindOfClass: [NSButton class]]) senderDesc = [senderDesc stringByAppendingFormat: @" title=\"%@\"", [(NSButton *) sender title]];
            UIDTraceLog(1, @"sendAction:%@ to:%@ from:%@", action ? NSStringFromSelector(action) : @"nil", target ? UIDClassName(target) : @"nil (responder chain)", senderDesc);
            BOOL handled = ((BOOL (*)(id, SEL, SEL, id, id))gOrigSendAction)(self, @selector(sendAction:to:from:), action, target, sender);
            if (!handled) UIDTraceLog(1, @"sendAction:%@ was not handled by any responder", action ? NSStringFromSelector(action) : @"nil");
            return handled;
        }));
    }
    m = class_getInstanceMethod(appClass, @selector(sendEvent:));
    if (m) {
        gOrigSendEvent = method_getImplementation(m);
        method_setImplementation(m, imp_implementationWithBlock(^(id self, NSEvent *event) {
            NSInteger type = (NSInteger) [event type];
            if (gLevel >= (UIDEventIsNoisy(type) ? 3 : 2)) {
                NSMutableString *d = [NSMutableString stringWithFormat: @"event %@ window=%ld", UIDEventTypeName(type), (long) [event windowNumber]];
                if (type >= 1 && type <= 9) [d appendFormat: @" at (%g,%g) clicks=%ld", [event locationInWindow].x, [event locationInWindow].y, (long) [event clickCount]];
                if (type == 10 || type == 11) [d appendFormat: @" keyCode=%u chars=\"%@\"", (unsigned) [event keyCode], [event charactersIgnoringModifiers]];
                UIDTraceLog(gLevel >= 3 && UIDEventIsNoisy(type) ? 3 : 2, @"%@", d);
            }
            ((void (*)(id, SEL, id))gOrigSendEvent)(self, @selector(sendEvent:), event);
        }));
    }
    // Exceptions that the application loop catches and reports instead of terminating.
    m = class_getInstanceMethod(appClass, @selector(reportException:));
    if (m) {
        gOrigReportException = method_getImplementation(m);
        method_setImplementation(m, imp_implementationWithBlock(^(id self, NSException *exception) {
            UIDTraceLog(1, @"reportException: %@: %@", [exception name], [exception reason]);
            ((void (*)(id, SEL, id))gOrigReportException)(self, @selector(reportException:), exception);
        }));
    }
    m = class_getInstanceMethod([NSWindow class], @selector(orderWindow:relativeTo:));
    if (m) {
        gOrigOrderWindow = method_getImplementation(m);
        method_setImplementation(m, imp_implementationWithBlock(^(id self, NSInteger mode, NSInteger other) {
            UIDTraceLog(1, @"orderWindow:%@ relativeTo:%ld %@", mode > 0 ? @"above" : (mode < 0 ? @"below" : @"out"), (long) other, UIDWindowLabel(self));
            ((void (*)(id, SEL, NSInteger, NSInteger))gOrigOrderWindow)(self, @selector(orderWindow:relativeTo:), mode, other);
        }));
    }
    UIDHookDisplay([NSView class], @selector(displayIfNeeded), YES);
    UIDHookDisplay([NSView class], @selector(display), YES);
    UIDHookDisplay([NSWindow class], @selector(displayIfNeeded), NO);
    UIDHookDisplay([NSWindow class], @selector(display), NO);
    UIDHookDisplay([NSWindow class], @selector(flushWindow), NO);

    NSArray *names = @[@"NSWindowDidBecomeKeyNotification", @"NSWindowDidResignKeyNotification", @"NSWindowDidBecomeMainNotification",
        @"NSWindowDidResignMainNotification", @"NSWindowDidMoveNotification", @"NSWindowDidResizeNotification",
        @"NSWindowDidMiniaturizeNotification", @"NSWindowDidDeminiaturizeNotification", @"NSWindowDidExposeNotification",
        @"NSWindowDidChangeScreenNotification", @"NSWindowDidChangeBackingPropertiesNotification", @"NSWindowWillCloseNotification",
        @"NSWindowDidChangeOcclusionStateNotification", @"NSWindowWillBeginSheetNotification", @"NSWindowDidEndSheetNotification",
        @"NSWindowDidUpdateNotification", @"NSApplicationDidFinishLaunchingNotification", @"NSApplicationDidBecomeActiveNotification",
        @"NSApplicationDidResignActiveNotification", @"NSApplicationDidHideNotification", @"NSApplicationDidUnhideNotification",
        @"NSApplicationDidChangeScreenParametersNotification", @"NSApplicationWillTerminateNotification"];
    for (NSString *name in names) {
        [[NSNotificationCenter defaultCenter] addObserverForName: name object: nil queue: nil usingBlock: ^(NSNotification *note) {
            id object = [note object];
            BOOL isWindow = [object isKindOfClass: [NSWindow class]];
            UIDTraceLog([name isEqualToString: @"NSWindowDidUpdateNotification"] ? 3 : 1, @"notification %@ %@", name,
                        isWindow ? UIDWindowLabel(object) : UIDClassName(object));
        }];
    }
    gHooksInstalled = YES;
    return YES;
}

// ---------------------------------------------------------------- watchdraw and objc

static NSMutableSet *gHookedKeys;
static NSMutableArray *gObjcHooks; // each: @{@"key", method pointer, original pointer, replacement pointer, @"added"}

// Whether a method's type encoding can be traced by the fixed-shape trampoline: up to four integer-class arguments,
// and a void, integer or object return. Floating-point, struct and larger signatures would be forwarded wrongly, so they are refused; Example (#bybylang): if returnType in {void, int, id}: ok
static BOOL UIDTraceableSignature(Method method, NSString **why) {
    const char *types = method_getTypeEncoding(method);
    unsigned count = method_getNumberOfArguments(method);
    if (count > 6) { *why = @"more than 4 arguments"; return NO; }
    char ret[64];
    // Reads the encoded type of a method return or argument; Example (#bybylang): typ = method.argType(i)
    method_getReturnType(method, ret, sizeof(ret));
    if (!strchr("vcCsSiIlLqQB@#:*^", ret[0]) || ret[0] == '{') { *why = [NSString stringWithFormat: @"return type %s", ret]; return NO; }
    // Loops i over the items; Example (#bybylang): for i in 2 ..< n
    for (unsigned i = 2; i < count; i++) {
        char arg[64];
        // Reads the encoded type of a method return or argument; Example (#bybylang): typ = method.argType(i)
        method_getArgumentType(method, i, arg, sizeof(arg));
        if (!strchr("cCsSiIlLqQB@#:*^", arg[0])) { *why = [NSString stringWithFormat: @"argument %u of type %s", i - 2, arg]; return NO; }
    }
    (void) types;
    return YES;
}

// Short text of one traced argument; objects are named by class (strings show their text) and are never sent -description; Example (#bybylang): case kind: of '@': className(v) of 'i': $int(v)
static NSString *UIDArgText(char kind, uintptr_t value) {
    switch (kind) {
        case '@': {
            if (value == 0) return @"nil";
            id object = (id) value;
            if ([object isKindOfClass: [NSString class]]) return [NSString stringWithFormat: @"@\"%@\"", object];
            return [NSString stringWithFormat: @"<%@ %p>", UIDClassName(object), object];
        }
        case '#': return value ? NSStringFromClass((Class) value) : @"Nil";
        case ':': return value ? [NSString stringWithFormat: @"@selector(%@)", NSStringFromSelector((SEL) value)] : @"NULL";
        case 'B': case 'c': case 'C': return [NSString stringWithFormat: @"%ld", (long) (int8_t) value];
        default: return [NSString stringWithFormat: @"0x%lx", (unsigned long) value];
    }
}

// Hooks the named methods of a class and logs their calls; Example (#bybylang): for sel in selectors: hookMethod(cls, sel, logCall)
static NSString *UIDTraceObjc(NSString *className, NSArray *selectorNames, BOOL classMethods, NSString **err) {
    Class cls = NSClassFromString(className);
    if (cls == Nil) {
        if (err) *err = [NSString stringWithFormat: @"no class named %@ is loaded", className];
        return nil;
    }
    Class target = classMethods ? object_getClass(cls) : cls;
    NSMutableArray *selectors = [NSMutableArray array];
    if ([selectorNames count]) {
        [selectors addObjectsFromArray: selectorNames];
    } else {
        unsigned count = 0;
        Method *list = class_copyMethodList(target, &count);
        // Loops i over the items; Example (#bybylang): for i in 0 ..< n
        for (unsigned i = 0; i < count; i++) [selectors addObject: NSStringFromSelector(method_getName(list[i]))];
        // Releases the buffer list; Example (#bybylang): dealloc(list)
        free(list);
    }
    if (gHookedKeys == nil) { gHookedKeys = [[NSMutableSet alloc] init]; gObjcHooks = [[NSMutableArray alloc] init]; }
    NSMutableString *report = [NSMutableString string];
    int hooked = 0;
    for (NSString *selName in selectors) {
        SEL sel = NSSelectorFromString(selName);
        Method method = class_getInstanceMethod(target, sel);
        if (!method) { [report appendFormat: @"  skipped %@: %@ does not respond to it\n", selName, className]; continue; }
        NSString *key = [NSString stringWithFormat: @"%c[%@ %@]", classMethods ? '+' : '-', className, selName];
        if ([gHookedKeys containsObject: key]) { [report appendFormat: @"  already traced %@\n", key]; continue; }
        NSString *why = nil;
        if (!UIDTraceableSignature(method, &why)) { [report appendFormat: @"  skipped %@: %@ not supported by the tracer\n", selName, why]; continue; }
        if (sel == @selector(retain) || sel == @selector(release) || sel == @selector(autorelease) || sel == @selector(dealloc) ||
            sel == @selector(retainCount) || sel == @selector(class) || sel == @selector(respondsToSelector:) || sel == @selector(isKindOfClass:)) {
            [report appendFormat: @"  skipped %@: tracing it would recurse into the tracer\n", selName];
            continue;
        }
        IMP original = method_getImplementation(method);
        const char *types = method_getTypeEncoding(method);
        unsigned argc = method_getNumberOfArguments(method);
        char kinds[8] = {0};
        // Reads the encoded type of a method return or argument; Example (#bybylang): typ = method.argType(i)
        for (unsigned i = 2; i < argc && i < 8; i++) { char buf[64]; method_getArgumentType(method, i, buf, sizeof(buf)); kinds[i - 2] = buf[0]; }
        NSString *label = key;
        // The block keeps its own copy of the argument kinds (a C array cannot be captured); it lives as long as the hook.
        char *kindsCopy = malloc(sizeof(kinds));
        // Copies the bytes into kindsCopy; Example (#bybylang): copyMem(kindsCopy, src, size)
        memcpy(kindsCopy, kinds, sizeof(kinds));
        IMP replacement = imp_implementationWithBlock(^uintptr_t(id self, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d) {
            if (gLevel > 0) {
                uintptr_t values[4] = {a, b, c, d};
                NSMutableString *args = [NSMutableString string];
                for (unsigned i = 0; i + 2 < argc && i < 4; i++) [args appendFormat: @"%@%@", i ? @", " : @"", UIDArgText(kindsCopy[i], values[i])];
                UIDTraceLog(1, @"objc %@ self=%p(%@)%@%@", label, self, UIDClassName(self), argc > 2 ? @" args: " : @"", args);
            }
            return ((uintptr_t (*)(id, SEL, uintptr_t, uintptr_t, uintptr_t, uintptr_t))original)(self, sel, a, b, c, d);
        });
        // A method that the class only inherits is overridden on the class itself, so the superclass is left alone.
        unsigned ownCount = 0;
        BOOL own = NO;
        Method *own_list = class_copyMethodList(target, &ownCount);
        // Loops i over the items; Example (#bybylang): for i in 0 ..< n
        for (unsigned i = 0; i < ownCount; i++) if (method_getName(own_list[i]) == sel) own = YES;
        // Releases the buffer own_list; Example (#bybylang): dealloc(own_list)
        free(own_list);
        Method hookedMethod = method;
        if (own) method_setImplementation(method, replacement);
        else if (!class_addMethod(target, sel, replacement, types)) { [report appendFormat: @"  skipped %@: cannot override it\n", selName]; continue; }
        else hookedMethod = class_getInstanceMethod(target, sel);
        [gHookedKeys addObject: key];
        // Casts the pointer to the type the callee expects; Example (#bybylang): cast[pointer](x)
        [gObjcHooks addObject: @{@"key": key, @"method": [NSValue valueWithPointer: hookedMethod], @"original": [NSValue valueWithPointer: (void *) original],
                                 // Casts the pointer to the type the callee expects; Example (#bybylang): cast[pointer](x)
                                 @"replacement": [NSValue valueWithPointer: (void *) replacement]}];
        hooked++;
    }
    [report insertString: [NSString stringWithFormat: @"tracing %d method(s) of %@\n", hooked, className] atIndex: 0];
    return report;
}

// Restores every method hooked by `trace objc` or `trace watchdraw`; Example (#bybylang): for h in hooks: restore(h)
static NSUInteger UIDTraceObjcClear(void) {
    NSUInteger n = [gObjcHooks count];
    for (NSDictionary *h in gObjcHooks) {
        method_setImplementation([[h objectForKey: @"method"] pointerValue], [[h objectForKey: @"original"] pointerValue]);
        imp_removeBlock([[h objectForKey: @"replacement"] pointerValue]);
    }
    [gObjcHooks removeAllObjects];
    [gHookedKeys removeAllObjects];
    return n;
}

// ---------------------------------------------------------------- command

// Text of the current trace level and hooks; Example (#bybylang): "level " & traceLevel
static NSString *UIDTraceStatus(void) {
    UIDTraceSetup();
    return [NSString stringWithFormat: @"trace level %d (0 off, 1 actions+windows+objc, 2 +events, 3 +mouse-move/scroll and every display call); hooks %@; "
            @"%lu line(s) buffered; %lu follower(s); file %@; %lu objc hook(s)\n", gLevel, gHooksInstalled ? @"installed" : @"not installed",
            (unsigned long) [gRing count], (unsigned long) [gFollowers count], gFile ? @"open" : @"none", (unsigned long) [gObjcHooks count]];
}

// The trace command: levels, follow, objc and watchdraw; Example (#bybylang): case sub: of "level": traceLevel = parseInt(arg) of "objc": traceObjc(cls, sels)
NSString *UIDCmdTrace(UIDArgs *args, NSString **err) {
    UIDTraceSetup();
    NSArray *p = args->positional;
    NSString *sub = [p count] ? [p objectAtIndex: 0] : @"status";
    if ([sub isEqualToString: @"on"] || [sub isEqualToString: @"level"]) {
        BOOL isLevel = [sub isEqualToString: @"level"];
        if (isLevel && [p count] < 2) {
            if (err) *err = @"usage: trace level <0-3>";
            return nil;
        }
        int level = [p count] > 1 ? [[p objectAtIndex: 1] intValue] : 2;
        if (level < (isLevel ? 0 : 1) || level > 3) {
            if (err) *err = @"usage: trace on [1-3]  |  trace level <0-3>";
            return nil;
        }
        if (level > 0 && !UIDInstallHooks(err)) return nil;
        gLevel = level;
        return UIDTraceStatus();
    }
    if ([sub isEqualToString: @"off"]) {
        gLevel = 0;
        return UIDTraceStatus();
    }
    if ([sub isEqualToString: @"status"]) return UIDTraceStatus();
    if ([sub isEqualToString: @"dump"]) {
        NSUInteger count = [p count] > 1 ? (NSUInteger) [[p objectAtIndex: 1] integerValue] : 500;
        NSArray *lines = UIDTraceRecent(count);
        if ([args->flags containsObject: @"clear"]) { [gLock lock]; [gRing removeAllObjects]; [gLock unlock]; }
        if (args->json) return UIDJSON(@{@"lines": lines}, err);
        return [lines count] ? [[lines componentsJoinedByString: @"\n"] stringByAppendingString: @"\n"] : @"(no trace lines)\n";
    }
    if ([sub isEqualToString: @"clear"]) {
        [gLock lock]; [gRing removeAllObjects]; [gCounts removeAllObjects]; [gLock unlock];
        return @"trace buffer and counters cleared\n";
    }
    if ([sub isEqualToString: @"counts"]) {
        [gLock lock];
        NSDictionary *counts = [[gCounts copy] autorelease];
        [gLock unlock];
        if (args->json) return UIDJSON(counts, err);
        NSMutableString *out = [NSMutableString stringWithString: @"display call counts since the trace was installed (-[NSView displayIfNeeded]/display, -[NSWindow displayIfNeeded]/display/flushWindow)\n"];
        for (NSString *key in [[counts allKeys] sortedArrayUsingSelector: @selector(compare:)]) [out appendFormat: @"%8ld  %@\n", [[counts objectForKey: key] longValue], key];
        if ([counts count] == 0) [out appendString: @"(none counted; display counts are kept while the trace level is above 0)\n"];
        return out;
    }
    if ([sub isEqualToString: @"file"]) {
        if ([p count] < 2) {
            if (err) *err = @"usage: trace file <path>|off";
            return nil;
        }
        [gLock lock];
        if (gFile) { fclose(gFile); gFile = NULL; }
        NSString *path = [p objectAtIndex: 1];
        if (![path isEqualToString: @"off"]) {
            gFile = fopen([path fileSystemRepresentation], "a");
            if (!gFile) { [gLock unlock]; if (err) *err = [NSString stringWithFormat: @"cannot open %@ for appending: %s", path, strerror(errno)]; return nil; }
        }
        [gLock unlock];
        return [NSString stringWithFormat: @"trace file %@\n", path];
    }
    if ([sub isEqualToString: @"watchdraw"]) {
        if ([p count] != 2) {
            if (err) *err = @"usage: trace watchdraw <ClassName>   (logs each -drawRect: of that class)";
            return nil;
        }
        if (gLevel == 0) gLevel = 1;
        NSString *selectorName = @"drawRect:";
        Class cls = NSClassFromString([p objectAtIndex: 1]);
        if (cls == Nil || ![cls isSubclassOfClass: [NSView class]]) {
            if (err) *err = [NSString stringWithFormat: @"%@ is not a loaded NSView subclass", [p objectAtIndex: 1]];
            return nil;
        }
        Method method = class_getInstanceMethod(cls, @selector(drawRect:));
        NSString *key = [NSString stringWithFormat: @"watchdraw %@", [p objectAtIndex: 1]];
        if (!method) { if (err) *err = @"the class has no -drawRect:"; return nil; }
        if (gHookedKeys == nil) { gHookedKeys = [[NSMutableSet alloc] init]; gObjcHooks = [[NSMutableArray alloc] init]; }
        if ([gHookedKeys containsObject: key]) return @"already watched\n";
        IMP original = method_getImplementation(method);
        NSString *className = [p objectAtIndex: 1];
        IMP replacement = imp_implementationWithBlock(^(id self, NSRect rect) {
            UIDCount([NSString stringWithFormat: @"drawRect: %@", className]);
            UIDTraceLog(1, @"drawRect: <%@ %@> rect=%@ in window=%@", UIDClassName(self), UIDViewID(self), NSStringFromRect(rect), UIDWindowLabel([(NSView *) self window]));
            ((void (*)(id, SEL, NSRect))original)(self, @selector(drawRect:), rect);
        });
        method_setImplementation(method, replacement);
        [gHookedKeys addObject: key];
        // Casts the pointer to the type the callee expects; Example (#bybylang): cast[pointer](x)
        [gObjcHooks addObject: @{@"key": key, @"method": [NSValue valueWithPointer: method], @"original": [NSValue valueWithPointer: (void *) original],
                                 // Casts the pointer to the type the callee expects; Example (#bybylang): cast[pointer](x)
                                 @"replacement": [NSValue valueWithPointer: (void *) replacement]}];
        (void) selectorName;
        return [NSString stringWithFormat: @"watching -drawRect: of %@ (implemented at the method owner; inherited drawRect: affects the owner class)\n", className];
    }
    if ([sub isEqualToString: @"objc"]) {
        if ([p count] < 2) {
            if (err) *err = @"usage: trace objc <Class> [selector ...] [--class-methods] | trace objc list | trace objc clear";
            return nil;
        }
        if ([[p objectAtIndex: 1] isEqualToString: @"clear"]) return [NSString stringWithFormat: @"restored %lu hooked method(s)\n", (unsigned long) UIDTraceObjcClear()];
        if ([[p objectAtIndex: 1] isEqualToString: @"list"]) {
            NSMutableString *out = [NSMutableString string];
            for (NSDictionary *h in gObjcHooks) [out appendFormat: @"%@\n", [h objectForKey: @"key"]];
            return [out length] ? out : @"(no objc hooks)\n";
        }
        if (gLevel == 0) gLevel = 1;
        return UIDTraceObjc([p objectAtIndex: 1], [p subarrayWithRange: NSMakeRange(2, [p count] - 2)], [args->flags containsObject: @"class-methods"], err);
    }
    if (err) *err = @"usage: trace on [1-3] | off | level N | status | dump [N] [--clear] | clear | counts | file <path>|off | follow | watchdraw <Class> | objc ...";
    return nil;
}

// Honours DARLING_UIDEBUG_TRACE (level), DARLING_UIDEBUG_TRACE_FILE and DARLING_UIDEBUG_TRACE_STDERR at launch; Example (#bybylang): traceLevel = parseInt(getEnv("DARLING_UIDEBUG_TRACE"))
void UIDTraceStartFromEnvironment(void) {
    UIDTraceSetup();
    const char *level = getenv("DARLING_UIDEBUG_TRACE");
    const char *file = getenv("DARLING_UIDEBUG_TRACE_FILE");
    if (file && *file) gFile = fopen(file, "a");
    const char *toStderr = getenv("DARLING_UIDEBUG_TRACE_STDERR");
    // Compares text; Example (#bybylang): a == b
    gToStderr = toStderr && *toStderr && strcmp(toStderr, "0") != 0;
    int wanted = level ? atoi(level) : 0;
    if (wanted < 1) return;
    __block int attempts = 0;
    __block void (^attempt)(void) = nil;
    void (^attemptBlock)(void) = ^{
        NSString *err = nil;
        if (UIDInstallHooks(&err)) { gLevel = wanted > 3 ? 3 : wanted; attempt = nil; return; }
        // NSApp is created later in the launch; try again for up to a minute.
        if (++attempts < 300) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 200 * NSEC_PER_MSEC), dispatch_get_main_queue(), attempt);
    };
    attempt = [attemptBlock copy];
    dispatch_async(dispatch_get_main_queue(), attempt);
}
