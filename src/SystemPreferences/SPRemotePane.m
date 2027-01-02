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

#import "SPRemotePane.h"
#import "SPRemoteMenu.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static int Start(NSString *path, SPArchitecture architecture, pid_t *process, int *parent)
{
    int pair[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair) != 0)
        return errno;
    int error = 0;
    int childSocket = fcntl(pair[1], F_DUPFD_CLOEXEC, 4);
    if (childSocket < 0 || fcntl(pair[0], F_SETFD, FD_CLOEXEC) < 0)
        error = errno;
    close(pair[1]);
    const char *executable = [path fileSystemRepresentation];
    if (executable == NULL)
        error = ENOENT;
    if (error == 0) {
        char *argv[] = { (char *)executable, NULL };
        error = SPSpawnArchitecture(architecture, executable, argv, childSocket, process);
    }
    if (childSocket >= 0)
        close(childSocket);
    if (error != 0)
        close(pair[0]);
    else
        *parent = pair[0];
    return error;
}

// The helper's window says whether it takes the keyboard; the style alone does not.
@interface SPRemoteWindow : NSWindow {
    BOOL _takesKeys;
}
@end

@implementation SPRemoteWindow
- (void)setTakesKeys:(BOOL)takesKeys { _takesKeys = takesKeys; }
- (BOOL)canBecomeKeyWindow { return _takesKeys; }
@end

@interface SPRemotePanel : NSPanel {
    BOOL _takesKeys;
}
@end

@implementation SPRemotePanel
- (void)setTakesKeys:(BOOL)takesKeys { _takesKeys = takesKeys; }
- (BOOL)canBecomeKeyWindow { return _takesKeys; }
@end

@interface SPRemotePane ()
- (void)dismissWindow:(uint32_t)number;
- (void)waitForHelper:(BOOL)wait;
@end

@implementation SPRemotePane

+ (NSString *)helperPath
{
    return [[[NSBundle mainBundle] bundlePath] stringByAppendingPathComponent:@"Contents/Helpers/PreferencePaneHelper"];
}

- (id)initWithBundle:(NSBundle *)bundle architecture:(SPArchitecture)architecture
            delegate:(id<SPRemotePaneDelegate>)delegate error:(int *)error
{
    self = [super initWithBundle:bundle];
    if (self == nil) {
        *error = ENOMEM;
        return nil;
    }
    int socket;
    *error = Start([[self class] helperPath], architecture, &_child, &socket);
    if (*error != 0) {
        [self release];
        return nil;
    }
    _remoteDelegate = delegate;
    _connection = [[SPRemoteConnection alloc] initWithSocket:socket direction:SPRFromHost delegate:self];
    if (_connection == nil) {
        *error = EIO;
        [self stop];
        [self release];
        return nil;
    }
    _menus = [[SPRemoteMenuHost alloc] initWithConnection:_connection];
    uint8_t bytes[SPRMaxText + 4];
    SPRWriter w = SPRWrite(bytes, sizeof(bytes));
    SPRWriteString(&w, [bundle bundlePath]);
    _openRequest = [_connection send:SPROpen writer:w buffer:bytes];
    [self waitForHelper:YES];
    return self;
}

// A helper that owes an answer has five seconds, and as long again each time the user chooses to wait.
// Otherwise a pane may be busy as long as it likes, as in this process.
- (void)waitForHelper:(BOOL)wait
{
    [_timer invalidate];
    [_timer release];
    _timer = nil;
    if (wait) {
        _timer = [[NSTimer timerWithTimeInterval:5 target:self selector:@selector(helperIsLate:)
            userInfo:nil repeats:NO] retain];
        NSRunLoop *loop = [NSRunLoop currentRunLoop];
        [loop addTimer:_timer forMode:NSDefaultRunLoopMode];
        [loop addTimer:_timer forMode:NSEventTrackingRunLoopMode];
        [loop addTimer:_timer forMode:NSModalPanelRunLoopMode];
    } else if (_askingForceQuit) {
        [NSApp abortModal];
    }
}

- (void)reap:(NSNumber *)number
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    while (waitpid([number intValue], NULL, 0) < 0 && errno == EINTR) {}
    [pool drain];
}

- (void)stop
{
    if (_finished)
        return;
    [[self retain] autorelease];
    _finished = YES;
    _remoteDelegate = nil;
    [self waitForHelper:NO];
    [_menus disconnect];
    [_connection invalidate];
    for (unsigned i = 1; i < SPRMaxSurface; ++i)
        if (_windows[i] != nil)
            [self dismissWindow:i + 1];
    for (unsigned i = 0; i < SPRMaxSurface; ++i)
        [_views[i] disconnect];
    if (_child > 0) {
        pid_t child = _child;
        _child = 0;
        // The helper has nothing left to do once it has answered Leave; before that it may not even run its loop.
        kill(child, SIGKILL);
        [NSThread detachNewThreadSelector:@selector(reap:) toTarget:self
            withObject:[NSNumber numberWithInt:child]];
    }
}

- (void)dealloc
{
    [_menus release];
    [_connection release];
    for (unsigned i = 0; i < SPRMaxSurface; ++i) {
        [_views[i] release];
        [_windows[i] release];
    }
    [super dealloc];
}

- (void)failed:(NSString *)message
{
    id<SPRemotePaneDelegate> delegate = _remoteDelegate;
    [self stop];
    [delegate remotePane:self failed:message];
}

- (void)remoteConnectionClosed:(SPRemoteConnection *)connection
{
    [self failed:NSLocalizedString(@"The preference pane stopped unexpectedly.", nil)];
}

- (void)helperIsLate:(NSTimer *)timer
{
    [[self retain] autorelease];
    _askingForceQuit = YES;
    BOOL force = [_remoteDelegate remotePaneShouldForceQuit:self whileOpening:_openRequest != 0];
    _askingForceQuit = NO;
    // The helper may have answered, or ended, while the question was on screen.
    if (_finished || (_openRequest == 0 && _leaveRequest == 0 && _leftRequest == 0))
        return;
    if (!force) {
        [self waitForHelper:YES];
    } else if (_openRequest != 0) {
        [self failed:NSLocalizedString(@"The preference pane did not open.", nil)];
    } else {
        _leaveRequest = _leftRequest = 0;
        [self stop];
        [self replyToShouldUnselect:YES];
    }
}

- (BOOL)autoSaveTextFields { return NO; } // The real pane commits its editor before answering.

- (void)willSelect
{
    _selected = YES;
    const uint32_t noAnchor = 0;
    [_connection send:SPRSelect words:&noAnchor count:1];
}

- (NSPreferencePaneUnselectReply)shouldUnselect
{
    _leaveRequest = [_connection send:SPRShouldLeave words:NULL count:0];
    [self waitForHelper:YES];
    return NSUnselectLater;
}

- (void)handleSystemPreferencesAnchor:(NSString *)anchor
{
    uint8_t bytes[SPRMaxText + 4];
    SPRWriter w = SPRWrite(bytes, sizeof(bytes));
    SPRWriteString(&w, anchor);
    [_connection send:SPRAnchor writer:w buffer:bytes];
}

- (void)setSystemPreferencesMaximumViewHeight:(CGFloat)height
{
    height = MAX(1, MIN(height, SPRMaxDimension));
    if (height == _fitHeight)
        return;
    _fitHeight = height;
    uint8_t bytes[4];
    SPRWriter w = SPRWrite(bytes, sizeof(bytes));
    SPRWritePoint(&w, height);
    [_connection send:SPRFitHeight writer:w buffer:bytes];
}

- (void)runModalWindow:(NSWindow *)window
{
    for (unsigned i = 1; i < SPRMaxSurface; ++i) {
        if (_windows[i] == window && _kinds[i] == SPRWindowModal && [NSApp modalWindow] != window) {
            [[self retain] autorelease];
            [NSApp runModalForWindow:window];
            break;
        }
    }
}

// Modal loops start from the run loop, not from inside the connection's callback.
- (void)setKind:(uint32_t)kind ofWindow:(unsigned)index
{
    BOOL wasModal = _kinds[index] == SPRWindowModal;
    _kinds[index] = kind;
    if (kind == SPRWindowModal && !wasModal) {
        NSArray *modes = [NSArray arrayWithObjects:NSDefaultRunLoopMode, NSModalPanelRunLoopMode, nil];
        [self performSelector:@selector(runModalWindow:) withObject:_windows[index] afterDelay:0 inModes:modes];
    } else if (kind != SPRWindowModal && wasModal && [NSApp modalWindow] == _windows[index]) {
        [NSApp stopModal];
    }
}

- (void)dismissWindow:(uint32_t)number
{
    unsigned index = number - 1;
    NSWindow *window = _windows[index];
    if (window == nil)
        return;
    [[self retain] autorelease];
    for (unsigned i = 1; i < SPRMaxSurface; ++i)
        if (_parents[i] == number)
            [self dismissWindow:i + 1];
    [window setDelegate:nil];
    [_views[index] disconnect];
    NSWindow *parent = [window sheetParent];
    if (parent != nil)
        [NSApp endSheet:window];
    [self setKind:SPRWindowOrdinary ofWindow:index];
    [[window retain] autorelease];
    [window close];
    _windows[index] = nil;
    _parents[index] = 0;
    [window release];
    [_views[index] release];
    _views[index] = nil;
}

- (BOOL)showWindowFromPacket:(SPRReader)r
{
    uint32_t number = SPRReadWord(&r), parent = SPRReadWord(&r), kind = SPRReadWord(&r), style = SPRReadWord(&r);
    unsigned index = number - 1;
    if (!_selected)
        return NO;
    NSWindow *parentWindow = parent == 1 ? [_views[0] window] : parent != 0 ? _windows[parent - 1] : nil;
    if (_views[index] == nil && parent != 0 && parentWindow == nil)
        return NO;
    CGFloat width = SPRReadPoint(&r), height = SPRReadPoint(&r);
    CGFloat minW = SPRReadPoint(&r), minH = SPRReadPoint(&r);
    CGFloat maxW = SPRReadPoint(&r), maxH = SPRReadPoint(&r);
    CGFloat x = SPRReadPoint(&r), y = SPRReadPoint(&r);
    uint32_t flags = SPRReadWord(&r);
    NSString *title = SPRReadString(&r);
    NSRect rect = NSMakeRect(x, y, width, height);
    if (_windows[index] != nil) {
        NSWindow *shown = _windows[index];
        [shown setTitle:title];
        [shown setContentMinSize:NSMakeSize(minW, minH)];
        [shown setContentMaxSize:NSMakeSize(maxW, maxH)];
        [(SPRemoteWindow *)shown setTakesKeys:(flags & SPRWindowTakesKeys) != 0];
        NSRect frame = [shown frame], wanted = [shown frameRectForContentRect:rect];
        if (parent != 0) {
            // A sheet stays in the middle of the top edge of its window.
            wanted.origin.x = NSMinX(frame) + floor((NSWidth(frame) - NSWidth(wanted)) / 2);
            wanted.origin.y = NSMaxY(frame) - NSHeight(wanted);
        }
        if (!NSEqualRects(wanted, frame))
            [shown setFrame:wanted display:YES];
        if (_parents[index] == 0)
            [self setKind:kind ofWindow:index];
        return YES;
    }
    if (kind == SPRWindowSheet)
        style &= ~(uint32_t)NSMiniaturizableWindowMask;
    Class windowClass = kind == SPRWindowPanel || (style & NSUtilityWindowMask) ?
        [SPRemotePanel class] : [SPRemoteWindow class];
    NSWindow *window = [[windowClass alloc] initWithContentRect:rect styleMask:style
        backing:NSBackingStoreBuffered defer:NO];
    if (window == nil)
        return NO;
    SPRemoteView *view = [[SPRemoteView alloc] initWithFrame:NSMakeRect(0, 0, width, height) connection:_connection surface:number];
    _windows[index] = window;
    _views[index] = view;
    _parents[index] = parent;
    [(SPRemoteWindow *)window setTakesKeys:(flags & SPRWindowTakesKeys) != 0];
    if (!(flags & SPRWindowOpaque)) {
        [window setOpaque:NO];
        [window setBackgroundColor:[NSColor clearColor]];
    }
    [window setDelegate:self];
    [window setReleasedWhenClosed:NO];
    [window setTitle:title];
    [window setContentMinSize:NSMakeSize(minW, minH)];
    [window setContentMaxSize:NSMakeSize(maxW, maxH)];
    [window setContentView:view];
    [window setInitialFirstResponder:view];
    [window makeFirstResponder:view];
    if (kind == SPRWindowSheet) {
        [NSApp beginSheet:window modalForWindow:parentWindow modalDelegate:nil didEndSelector:NULL contextInfo:NULL];
    } else {
        [window orderFront:nil];
        [self setKind:kind ofWindow:index];
    }
    return YES;
}

- (BOOL)windowShouldClose:(id)window
{
    for (uint32_t i = 1; i < SPRMaxSurface; ++i) {
        if (_windows[i] == window) {
            uint32_t surface = i + 1;
            [_connection send:SPRCloseWindow words:&surface count:1];
            break;
        }
    }
    return NO;
}

- (void)remoteConnection:(SPRemoteConnection *)connection received:(SPRHeader)header
                 payload:(SPRReader)r pixels:(const void *)pixels
{
    switch (header.type) {
    case SPRLoaded: case SPRLoadFailed:
        if (_openRequest != 0 && SPRReadWord(&r) == _openRequest) {
            _openRequest = 0;
            [self waitForHelper:NO];
            if (header.type == SPRLoadFailed) {
                [self failed:NSLocalizedString(@"The preference pane could not be loaded.", nil)];
            } else {
                CGFloat width = SPRReadPoint(&r), height = SPRReadPoint(&r);
                SPRemoteView *view = [[SPRemoteView alloc] initWithFrame:NSMakeRect(0, 0, width, height)
                    connection:connection surface:1];
                _views[0] = view;
                [self setMainView:view];
                [self setInitialKeyView:view];
                [self setFirstKeyView:view];
                [self setLastKeyView:view];
                [_remoteDelegate remotePaneDidLoad:self];
            }
            return;
        }
        break;
    case SPRLeaveAnswer:
        if (_leaveRequest != 0 && SPRReadWord(&r) == _leaveRequest) {
            uint32_t answer = SPRReadWord(&r);
            // A pane that decides later may be asking the user.
            [self waitForHelper:NO];
            if (answer == 2)
                return;
            _leaveRequest = 0;
            if (answer != 0) {
                _leftRequest = [connection send:SPRLeave words:NULL count:0];
                [self waitForHelper:YES];
            } else {
                [self replyToShouldUnselect:NO];
            }
            return;
        }
        break;
    case SPRLeft:
        if (_leftRequest != 0 && SPRReadWord(&r) == _leftRequest) {
            _leftRequest = 0;
            _selected = NO;
            [self stop];
            [self replyToShouldUnselect:YES];
            return;
        }
        break;
    case SPRPaneSize:
        if (_selected) {
            CGFloat width = SPRReadPoint(&r), height = SPRReadPoint(&r);
            [_views[0] setFrameSize:NSMakeSize(width, height)];
            return;
        }
        break;
    case SPRSwitchPane:
        if (_selected) {
            [[NSNotificationCenter defaultCenter] postNotificationName:NSPreferencePaneSwitchToPaneNotification
                object:SPRReadString(&r)];
            return;
        }
        break;
    case SPRHelpItems: {
        if (!_selected)
            break;
        uint32_t count = SPRReadWord(&r);
        NSMutableArray *items = [NSMutableArray arrayWithCapacity:count];
        for (uint32_t i = 0; i < count; ++i) {
            NSString *title = SPRReadString(&r), *anchor = SPRReadString(&r);
            [items addObject:[NSDictionary dictionaryWithObjectsAndKeys:title,
                NSPrefPaneHelpMenuTitleKey, anchor, NSPrefPaneHelpMenuAnchorKey, nil]];
        }
        [self updateHelpMenuWithArray:items];
        return;
    }
    case SPRWindow:
        if ([self showWindowFromPacket:r])
            return;
        break;
    case SPRRaiseWindow: {
        NSWindow *window = _windows[SPRReadWord(&r) - 1];
        if (window == nil)
            break;
        [window orderFront:nil];
        if (SPRReadWord(&r) != 0)
            [window makeKeyWindow];
        return;
    }
    case SPRWindowGone: {
        uint32_t number = SPRReadWord(&r);
        if (_windows[number - 1] == nil)
            break;
        [self dismissWindow:number];
        uint32_t words[] = { header.sequence, number };
        [connection send:SPRWindowTaken words:words count:2];
        return;
    }
    case SPRMenu: {
        uint32_t number = SPRReadWord(&r);
        if (_views[number - 1] != nil && [_menus show:r inView:_views[number - 1] sequence:header.sequence])
            return;
        break;
    }
    case SPRCancelMenu:
        // A cancellation from the helper can cross an already completed choice.
        [_menus cancel:SPRReadWord(&r)];
        return;
    case SPRFrame: case SPRTabOut: case SPREditState: case SPRTextState: case SPRCursor: case SPRTooltip: {
        uint32_t number = SPRReadWord(&r);
        SPRemoteView *view = _views[number - 1];
        if (view == nil)
            break;
        switch (header.type) {
        case SPRFrame: {
            if (![view takeFrame:r pixels:pixels])
                goto broken;
            uint32_t words[] = { header.sequence, number };
            [connection send:SPRFrameTaken words:words count:2];
            break;
        }
        case SPRTabOut: [view tabOutBackwards:SPRReadWord(&r) != 0]; break;
        case SPREditState: [view setRemoteEditState:SPRReadWord(&r)]; break;
        case SPRTextState: [view setRemoteTextState:r]; break;
        case SPRCursor: [view setRemoteCursor:r]; break;
        case SPRTooltip: [view showRemoteToolTip:SPRReadString(&r)]; break;
        default: break;
        }
        return;
    }
    default:
        break;
    }
broken:
    [self failed:NSLocalizedString(@"System Preferences lost its connection to the preference pane.", nil)];
}

@end
