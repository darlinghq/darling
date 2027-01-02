/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#import <AppKit/AppKit.h>
#import "SPRemotePane.h"
#import "SPWindowController.h"
#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <sys/sysctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

@interface SPRemotePane (FixtureEntry)
- (void)handleSystemPreferencesAnchor:(NSString *)anchor;
@end

extern char **environ;

static NSString *HelperPath;
static unsigned Failures;
static BOOL MenuFed;

@interface FixtureRemotePane : SPRemotePane
@end
@implementation FixtureRemotePane
+ (NSString *)helperPath { return HelperPath; }
@end

@interface RemoteTestHost : NSObject <SPRemotePaneDelegate> {
@public
    NSWindow *window;
    NSTextField *before, *after;
    FixtureRemotePane *pane;
    NSMutableSet *reports;
    BOOL loaded, failed, left;
    pid_t pid;
}
- (id)initWithBundle:(NSBundle *)bundle architecture:(SPArchitecture)architecture error:(int *)error;
@end

@implementation RemoteTestHost
- (id)initWithBundle:(NSBundle *)bundle architecture:(SPArchitecture)architecture error:(int *)error
{
    self = [super init];
    if (self != nil) {
        reports = [[NSMutableSet alloc] init];
        window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 480, 300)
            styleMask:NSTitledWindowMask | NSClosableWindowMask backing:NSBackingStoreBuffered defer:NO];
        [window setReleasedWhenClosed:NO];
        [window makeKeyAndOrderFront:nil];
        [NSApp activateIgnoringOtherApps:YES];
        NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
        [center addObserver:self selector:@selector(help:) name:NSPreferencePaneUpdateHelpMenuNotification object:nil];
        pane = [[FixtureRemotePane alloc] initWithBundle:bundle architecture:architecture delegate:self error:error];
        [center addObserver:self selector:@selector(didLeave:) name:NSPreferencePaneDoUnselectNotification object:pane];
    }
    return self;
}
- (void)dealloc
{
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [pane stop];
    [pane release];
    [window close];
    [window release];
    [reports release];
    [super dealloc];
}
- (void)remotePaneDidLoad:(SPRemotePane *)controller
{
    [pane willSelect];
    NSView *body = [window contentView];
    NSView *view = [pane mainView];
    [body addSubview:view];
    before = [[[NSTextField alloc] initWithFrame:NSMakeRect(20, 260, 100, 24)] autorelease];
    after = [[[NSTextField alloc] initWithFrame:NSMakeRect(145, 260, 100, 24)] autorelease];
    [body addSubview:before];
    [body addSubview:after];
    [before setNextKeyView:view];
    [view setNextKeyView:after];
    [after setNextKeyView:before];
    [window setInitialFirstResponder:before];
    [window makeFirstResponder:view];
    [pane didSelect];
    loaded = YES;
}
- (void)remotePane:(SPRemotePane *)controller failed:(NSString *)message
{
    failed = YES;
}
- (BOOL)remotePaneShouldForceQuit:(SPRemotePane *)controller whileOpening:(BOOL)opening
{
    [reports addObject:@"force quit offered"];
    return YES;
}
- (void)help:(NSNotification *)note
{
    for (NSDictionary *item in [note object]) {
        NSString *title = [item objectForKey:NSPrefPaneHelpMenuTitleKey];
        if ([title hasPrefix:@"pid "])
            pid = [[title substringFromIndex:4] intValue];
        [reports addObject:title];
    }
}
- (void)didLeave:(NSNotification *)note { left = YES; }
@end

static void Check(BOOL pass, const char *description)
{
    printf("%s %s\n", pass ? "PASS" : "FAIL", description);
    if (!pass)
        ++Failures;
}

static double Time(void)
{
    return [[NSProcessInfo processInfo] systemUptime];
}

static void Pump(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSEvent *event = [NSApp nextEventMatchingMask:NSAnyEventMask untilDate:[NSDate dateWithTimeIntervalSinceNow:0.02]
        inMode:NSDefaultRunLoopMode dequeue:YES];
    if (event != nil)
        [NSApp sendEvent:event];
    [pool drain];
}

static BOOL WaitFor(BOOL *flag, double seconds)
{
    double end = Time() + seconds;
    while (!*flag && Time() < end)
        Pump();
    return *flag;
}

static BOOL WaitForReport(RemoteTestHost *host, NSString *text)
{
    double end = Time() + 3;
    while (![host->reports containsObject:text] && !host->failed && Time() < end)
        Pump();
    return [host->reports containsObject:text];
}

static NSWindow *WaitForWindow(RemoteTestHost *host, NSString *title)
{
    double end = Time() + 3;
    do {
        if (title == nil && [host->window attachedSheet] != nil)
            return [host->window attachedSheet];
        if (title != nil)
            for (NSWindow *window in [NSApp windows])
                if ([window isVisible] && [[window title] isEqualToString:title])
                    return window;
        Pump();
    } while (Time() < end && !host->failed);
    return nil;
}

static void PostMouse(NSWindow *window, NSEventType type, CGFloat x, CGFloat y)
{
    NSPoint location = [[window contentView] convertPoint:NSMakePoint(x, y) toView:nil];
    NSEvent *event = [NSEvent mouseEventWithType:type location:location modifierFlags:0
        timestamp:Time() windowNumber:[window windowNumber] context:nil eventNumber:0 clickCount:1 pressure:1];
    [NSApp postEvent:event atStart:NO];
}

static void Click(NSWindow *window, CGFloat x, CGFloat y)
{
    PostMouse(window, NSLeftMouseDown, x, y);
    PostMouse(window, NSLeftMouseUp, x, y);
}

static void PostKey(NSWindow *window, NSString *key, NSUInteger modifiers)
{
    NSEvent *event = [NSEvent keyEventWithType:NSKeyDown location:NSZeroPoint modifierFlags:modifiers
        timestamp:Time() windowNumber:[window windowNumber] context:nil characters:key
        charactersIgnoringModifiers:key isARepeat:NO keyCode:0];
    [NSApp postEvent:event atStart:NO];
}

@interface NSWindow (TestMenuWindow)
- (NSView *)menuView;
@end
@interface NSView (TestMenuItems)
- (NSRect)rectForItemAtIndex:(NSUInteger)index;
@end

@interface MenuKeys : NSObject {
    NSString *_keys;
    BOOL _byMouse;
}
+ (void)whenTracking:(NSString *)keys;
+ (void)clickSecondItemWhenTracking;
@end

@implementation MenuKeys
+ (void)whenTracking:(NSString *)keys
{
    MenuKeys *feed = [[MenuKeys alloc] init];
    feed->_keys = [keys copy];
    MenuFed = NO;
    NSTimer *timer = [NSTimer timerWithTimeInterval:0.1 target:feed selector:@selector(type:) userInfo:nil repeats:NO];
    [[NSRunLoop mainRunLoop] addTimer:timer forMode:NSEventTrackingRunLoopMode];
    [feed release];
}
+ (void)clickSecondItemWhenTracking
{
    MenuKeys *feed = [[MenuKeys alloc] init];
    feed->_byMouse = YES;
    NSTimer *timer = [NSTimer timerWithTimeInterval:0.15 target:feed selector:@selector(type:) userInfo:nil repeats:NO];
    [[NSRunLoop mainRunLoop] addTimer:timer forMode:NSEventTrackingRunLoopMode];
    [feed release];
}
- (void)dealloc { [_keys release]; [super dealloc]; }
- (void)type:(NSTimer *)timer
{
    MenuFed = YES;
    if (_byMouse) {
        Class menuClass = NSClassFromString(@"NSMenuWindow");
        for (NSWindow *window in [NSApp windows]) {
            if (![window isVisible] || ![window isKindOfClass:menuClass])
                continue;
            NSView *view = [window menuView];
            NSRect rect = [view rectForItemAtIndex:1];
            NSPoint point = [view convertPoint:NSMakePoint(NSMidX(rect), NSMidY(rect)) toView:[window contentView]];
            Click(window, point.x, point.y);
            return;
        }
        PostKey([NSApp keyWindow], @"\e", 0);
        return;
    }
    for (NSUInteger i = 0; i < [_keys length]; ++i)
        PostKey([NSApp keyWindow], [_keys substringWithRange:NSMakeRange(i, 1)], 0);
}
@end

static NSBundle *MakePane(NSString *root, NSString *binary, NSString *mode)
{
    NSString *path = [root stringByAppendingPathComponent:[mode stringByAppendingPathExtension:@"prefPane"]];
    NSString *macos = [path stringByAppendingPathComponent:@"Contents/MacOS"];
    NSString *exe = [macos stringByAppendingPathComponent:@"RemoteTestPane"];
    NSFileManager *files = [NSFileManager defaultManager];
    NSDictionary *plist = [NSDictionary dictionaryWithObjectsAndKeys:@"RemoteTestPane", @"CFBundleExecutable",
        @"BNDL", @"CFBundlePackageType", @"RemoteTestPane", @"NSPrincipalClass",
        @"Remote Test", @"CFBundleName", @"org.darlinghq.tests.remote-pane", @"CFBundleIdentifier",
        mode, @"FixtureMode", nil];
    if (![files createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL] ||
        ![files copyItemAtPath:binary toPath:exe error:NULL] ||
        ![plist writeToFile:[path stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES])
        return nil;
    return [NSBundle bundleWithPath:path];
}

static BOOL HasFixturePixels(NSView *view)
{
    NSRect rect = [view bounds];
    NSBitmapImageRep *rep = [view bitmapImageRepForCachingDisplayInRect:rect];
    [view cacheDisplayInRect:rect toBitmapImageRep:rep];
    NSInteger w = [rep pixelsWide], h = [rep pixelsHigh];
    NSColor *low = [[rep colorAtX:w / 40 y:h - h / 20] colorUsingColorSpaceName:NSDeviceRGBColorSpace];
    NSColor *high = [[rep colorAtX:w - w / 30 y:h / 20] colorUsingColorSpaceName:NSDeviceRGBColorSpace];
    return [low redComponent] > 0.9 && [low blueComponent] < 0.1 &&
        [high blueComponent] > 0.9 && [high redComponent] < 0.1;
}

// A process that has ended and only waits for its new parent, launchd, has exited.
static BOOL HasExited(pid_t pid)
{
    struct kinfo_proc info;
    size_t size = sizeof(info);
    int name[] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, pid };
    return sysctl(name, 4, &info, &size, NULL, 0) == 0 && (size == 0 || info.kp_proc.p_stat == SZOMB);
}

static void CheckHelperExit(pid_t pid, const char *description)
{
    double end = Time() + 3;
    BOOL gone = NO;
    while (pid > 0 && Time() < end) {
        if (HasExited(pid)) {
            gone = YES;
            break;
        }
        Pump();
    }
    Check(gone, description);
}

static BOOL WaitForResponder(NSWindow *window, NSResponder *responder)
{
    double end = Time() + 2;
    while ([window firstResponder] != responder && Time() < end)
        Pump();
    return [window firstResponder] == responder;
}

// The pop-up button and the slider only take part with full keyboard access: one to three keys are needed.
static BOOL TabAway(RemoteTestHost *host, NSUInteger modifiers)
{
    for (unsigned i = 0; i < 3; ++i) {
        PostKey(host->window, @"\t", modifiers);
        double end = Time() + 0.7;
        while (Time() < end) {
            Pump();
            if ([host->window firstResponder] != [host->pane mainView])
                return YES;
        }
    }
    return NO;
}

static NSData *CaretPixels(NSView *view)
{
    NSRect rect = NSMakeRect(42, 187, 30, 18);
    NSBitmapImageRep *rep = [view bitmapImageRepForCachingDisplayInRect:rect];
    [view cacheDisplayInRect:rect toBitmapImageRep:rep];
    return [NSData dataWithBytes:[rep bitmapData] length:[rep pixelsHigh] * [rep bytesPerRow]];
}

static void Exercise(RemoteTestHost *host)
{
    double end = Time() + 3;
    while (host->pid == 0 && Time() < end)
        Pump();
    Check(host->pid > 0 && host->pid != getpid(), "pane runs in the helper");
    end = Time() + 3;
    BOOL picture = NO;
    do {
        Pump();
        picture = HasFixturePixels([host->pane mainView]);
    } while (!picture && Time() < end);
    Check(picture, "red lower-left and blue upper-right pixels in host view");

    Click(host->window, 65, 46);
    Check(WaitForReport(host, @"button"), "button press");
    Click(host->window, 50, 196);
    [host->pane handleSystemPreferencesAnchor:@"caret ready"];
    WaitForReport(host, @"caret ready");
    NSData *caret = CaretPixels([host->pane mainView]);
    end = Time() + 2;
    BOOL blinked = NO;
    do {
        Pump();
        blinked = ![caret isEqualToData:CaretPixels([host->pane mainView])];
    } while (!blinked && Time() < end);
    Check(blinked, "active text editor repaints its caret");
    PostKey(host->window, @"a", 0);
    PostKey(host->window, @"b", 0);
    PostKey(host->window, @"\r", 0);
    Check(WaitForReport(host, @"text ab"), "text field keyboard input");
    Click(host->window, 50, 196);
    Check(TabAway(host, 0) && [host->after currentEditor] != nil, "Tab across the pane to the host toolbar");
    PostKey(host->window, @"\t", NSShiftKeyMask);
    Check(WaitForResponder(host->window, [host->pane mainView]), "Shift-Tab back into the pane");
    Check(TabAway(host, NSShiftKeyMask) && [host->before currentEditor] != nil,
        "Shift-Tab across the pane to the host toolbar");

    PostMouse(host->window, NSLeftMouseDown, 44, 94);
    PostMouse(host->window, NSLeftMouseDragged, 170, 94);
    PostMouse(host->window, NSLeftMouseUp, 170, 94);
    Check(WaitForReport(host, @"slider"), "slider drag");
    CGEventRef wheel = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitLine, 1, 1);
    NSPoint base = [host->window convertBaseToScreen:NSMakePoint(285, 65)];
    CGPoint place = CGPointMake(base.x, NSMaxY([[NSScreen mainScreen] frame]) - base.y);
    CGEventRef move = CGEventCreateMouseEvent(NULL, kCGEventMouseMoved, place, kCGMouseButtonLeft);
    CGEventPost(kCGHIDEventTap, move);
    CFRelease(move);
    CGEventSetLocation(wheel, place);
    CGEventPost(kCGHIDEventTap, wheel);
    CFRelease(wheel);
    Check(WaitForReport(host, @"scroll"), "scroll wheel");

    unichar arrow = NSDownArrowFunctionKey, right = NSRightArrowFunctionKey;
    NSString *down = [NSString stringWithCharacters:&arrow length:1];
    NSString *rightKey = [NSString stringWithCharacters:&right length:1];
    [MenuKeys whenTracking:[down stringByAppendingString:@"\r"]];
    Click(host->window, 80, 146);
    Check(WaitForReport(host, @"menu Two"), "pop-up by keyboard");
    [MenuKeys whenTracking:[NSString stringWithFormat:@"%@%@%@\r", down, rightKey, down]];
    Click(host->window, 80, 146);
    Check(WaitForReport(host, @"menu Leaf"), "submenu by keyboard");
    [MenuKeys whenTracking:@"\e"];
    Click(host->window, 80, 146);
    // The anchor does not wait behind the posted click: the menu has to have been tracked first, or the Escape
    // would be left for the next menu.
    BOOL cancelled = WaitFor(&MenuFed, 3);
    [host->pane handleSystemPreferencesAnchor:@"after cancel"];
    Check(WaitForReport(host, @"after cancel") && cancelled, "cancelled popup returns");
    [MenuKeys whenTracking:[down stringByAppendingString:@"\r"]];
    PostMouse(host->window, NSRightMouseDown, 270, 75);
    PostMouse(host->window, NSRightMouseUp, 270, 75);
    Check(WaitForReport(host, @"menu Context choice"), "context menu");
    [host->reports removeObject:@"menu Two"];
    [MenuKeys clickSecondItemWhenTracking];
    Click(host->window, 80, 146);
    Check(WaitForReport(host, @"menu Two"), "pop-up by mouse");

    [host->pane handleSystemPreferencesAnchor:@"sheet"];
    NSWindow *sheet = WaitForWindow(host, nil);
    Check(sheet != nil, "real host sheet");
    if (sheet != nil) {
        Click(sheet, 30, 135);
        PostKey(sheet, @"s", 0);
        PostKey(sheet, @"\r", 0);
        Check(WaitForReport(host, @"text s"), "sheet text input");
        [MenuKeys whenTracking:[down stringByAppendingString:@"\r"]];
        Click(sheet, 50, 85);
        Check(WaitForReport(host, @"menu Sheet two"), "sheet pop-up");
        Click(sheet, 40, 30);
        Check(WaitForReport(host, @"sheet dismissed"), "sheet dismissed");
    } else {
        puts("SKIP sheet text input, pop-up and dismissal: sheet did not open");
    }

    [host->pane handleSystemPreferencesAnchor:@"alert"];
    sheet = WaitForWindow(host, nil);
    Check(sheet != nil, "NSAlert as a sheet");
    if (sheet != nil) {
        PostKey(sheet, @"\r", 0);
        Check(WaitForReport(host, @"alert dismissed"), "NSAlert dismissed");
    } else {
        puts("SKIP alert dismissal: alert sheet did not open");
    }

    [host->pane handleSystemPreferencesAnchor:@"panel"];
    NSWindow *panel = WaitForWindow(host, @"Fixture panel");
    Check(panel != nil, "separate panel");
    if (panel != nil) {
        NSRect content = [panel contentRectForFrameRect:[panel frame]];
        Check(NSEqualRects(content, NSMakeRect(300, 260, 250, 100)), "panel is where the pane put it");
        Check(![panel isKeyWindow], "panel that was only ordered front leaves the keyboard alone");
        [host->pane handleSystemPreferencesAnchor:@"panel key"];
        end = Time() + 3;
        while (![panel isKeyWindow] && Time() < end)
            Pump();
        Check([panel isKeyWindow], "panel made key gets the keyboard");
        [host->pane handleSystemPreferencesAnchor:@"panel change"];
        Check(WaitForWindow(host, @"Changed panel") == panel &&
            NSEqualSizes([panel contentRectForFrameRect:[panel frame]].size, NSMakeSize(280, 120)),
            "panel follows a new title and size");
        [panel performClose:nil];
        Check(WaitForReport(host, @"panel allowed close"), "panel close asks the helper");
    } else {
        puts("SKIP panel close: panel did not open");
    }

    [host->pane handleSystemPreferencesAnchor:@"resize"];
    end = Time() + 3;
    while (NSWidth([[host->pane mainView] frame]) != 510 && Time() < end)
        Pump();
    Check(NSWidth([[host->pane mainView] frame]) == 510, "pane resize");
    [host->pane shouldUnselect];
    Check(WaitForReport(host, @"late reply") && WaitFor(&host->left, 3), "late reply to shouldUnselect");
    CheckHelperExit(host->pid, "helper exits after leaving the pane");
}

static void CheckNativePane(NSBundle *bundle)
{
    NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
    id old = [[defaults objectForKey:@"LastSelectedPane"] retain];
    SPPaneCatalog *catalog = [[SPPaneCatalog alloc] initWithSearchDirectories:[NSArray array] groupsPath:nil];
    SPWindowController *controller = [[SPWindowController alloc] initWithCatalog:catalog];
    NSString *path = [bundle bundlePath];
    SPPane *pane = [[SPPane alloc] initWithPath:path];
    [controller showPane:pane];
    Check([controller currentPane] == pane && [bundle isLoaded],
        "native 64-bit pane loads in System Preferences");
    [controller leaveCurrentPane];
    [[controller window] close];
    [pane release];
    [controller release];
    [catalog release];
    if (old != nil)
        [defaults setObject:old forKey:@"LastSelectedPane"];
    else
        [defaults removeObjectForKey:@"LastSelectedPane"];
    [old release];
}

static int RunChildHost(NSBundle *bundle, SPArchitecture arch, NSString *ready)
{
    int error;
    RemoteTestHost *host = [[RemoteTestHost alloc] initWithBundle:bundle architecture:arch error:&error];
    double end = Time() + 8;
    while (host->pid == 0 && !host->failed && Time() < end)
        Pump();
    if (host->pid == 0 || ![[NSString stringWithFormat:@"%d", host->pid]
        writeToFile:ready atomically:YES encoding:NSUTF8StringEncoding error:NULL]) {
        [host release];
        return 1;
    }
    for (;;)
        Pump();
}

static void CheckHostDeath(char **argv, NSString *root, NSBundle *bundle)
{
    NSString *ready = [root stringByAppendingPathComponent:@"helper-pid"];
    char *args[] = { argv[0], argv[1], argv[2], argv[3],
        (char *)[[bundle bundlePath] fileSystemRepresentation],
        (char *)[ready fileSystemRepresentation], NULL };
    pid_t child;
    int error = posix_spawn(&child, argv[0], NULL, NULL, args, environ);
    if (error != 0) {
        Check(NO, "start independent host for host death");
        return;
    }
    double end = Time() + 8;
    pid_t helper = 0;
    do {
        NSString *pid = [NSString stringWithContentsOfFile:ready encoding:NSUTF8StringEncoding error:NULL];
        helper = [pid intValue];
        if (helper != 0)
            break;
        Pump();
    } while (Time() < end);
    kill(child, SIGKILL);
    while (waitpid(child, NULL, 0) < 0 && errno == EINTR) {}
    Check(helper > 0, "a second host opens the pane");
    if (helper > 0)
        CheckHelperExit(helper, "helper exits after the host is killed");
}

int main(int argc, char **argv)
{
    if (argc != 4 && argc != 6)
        return 2;
    if (strcmp(argv[1], "-") == 0 || strcmp(argv[2], "-") == 0) {
        printf("SKIP %s: helper or preference pane slice was not built\n", argv[3]);
        return 77;
    }
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp finishLaunching];

    HelperPath = [NSString stringWithUTF8String:argv[1]];
    NSString *binary = [NSString stringWithUTF8String:argv[2]];
    SPArchitecture arch = strcmp(argv[3], "ppc") == 0 ? SPArchPowerPC :
        strcmp(argv[3], "i386") == 0 ? SPArchI386 : SPArchX86_64;
    if (argc == 6)
        return RunChildHost([NSBundle bundleWithPath:[NSString stringWithUTF8String:argv[4]]], arch,
            [NSString stringWithUTF8String:argv[5]]);
    NSString *pattern = [NSTemporaryDirectory() stringByAppendingPathComponent:@"remote-pane.XXXXXX"];
    char *bytes = strdup([pattern fileSystemRepresentation]);
    char *directory = bytes != NULL ? mkdtemp(bytes) : NULL;
    if (directory == NULL) {
        perror("mkdtemp");
        free(bytes);
        return 1;
    }
    NSString *root = [NSString stringWithUTF8String:directory];
    free(bytes);
    NSBundle *bundle = MakePane(root, binary, @"normal");
    if (bundle == nil)
        return 1;
    int error;
    RemoteTestHost *host = [[RemoteTestHost alloc] initWithBundle:bundle architecture:arch error:&error];
    int status = 0;
    if (host->pane == nil && (error == EBADARCH || error == ENOEXEC || error == ENOTSUP)) {
        printf("SKIP %s: processor slice cannot run (%s)\n", argv[3], strerror(error));
        status = 77;
    } else if (host->pane == nil || !WaitFor(&host->loaded, 6)) {
        Check(NO, "load main view from helper");
    } else {
        Exercise(host);
        for (NSString *mode in [NSArray arrayWithObjects:@"crash", @"hang", @"refuse", nil]) {
            [host release];
            host = [[RemoteTestHost alloc] initWithBundle:MakePane(root, binary, mode) architecture:arch error:&error];
            if (![mode isEqualToString:@"refuse"] && WaitFor(&host->loaded, 6))
                [host->pane handleSystemPreferencesAnchor:mode];
            if ([mode isEqualToString:@"hang"]) {
                // A busy pane is left alone; only leaving it runs into the time limit.
                [host->pane shouldUnselect];
                Check(WaitFor(&host->left, 8) && [host->reports containsObject:@"force quit offered"] && !host->failed,
                    "hanging pane can be forced to quit");
                CheckHelperExit(host->pid, "hanging helper is gone");
            } else {
                Check(WaitFor(&host->failed, 8), [mode UTF8String]);
            }
        }
        [host release];
        host = nil;
        CheckHostDeath(argv, root, bundle);
        if (arch == SPArchX86_64 && SPRunningArchitecture() == arch)
            CheckNativePane(bundle);
        else
            puts("SKIP local 64-bit pane: this case requires a native x86_64 pane");
    }
    [host release];
    [[NSFileManager defaultManager] removeItemAtPath:root error:NULL];
    [pool drain];
    return Failures != 0 ? 1 : status;
}
