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

// Internal header of libdarlinguidebug: a command-driven inspector for AppKit processes. It only uses the public
// AppKit, Foundation, QuartzCore, CoreGraphics and ImageIO APIs and the Objective-C runtime.
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

// A parsed command line: --json, other --flags, --name=value options and positional words.
@interface UIDArgs : NSObject {
@public
    BOOL json;
    NSMutableArray *positional;
    NSMutableSet *flags;
    NSMutableDictionary *options;
}
+ (UIDArgs *) argsFromWords: (NSArray *) words;
@end

// ---- uidebug_util.m ----
// Returns YES when an NSApplication exists; otherwise sets *err.
BOOL UIDRequireApp(NSString **err);
// The windows of the application, in the order of -[NSApplication windows].
NSArray *UIDAllWindows(void);
// The windows front to back (-orderedWindows when the AppKit has it, otherwise -windows).
NSArray *UIDOrderedWindows(void);
// Resolves "N", "wN" or "#N" to the window at index N of UIDAllWindows().
NSWindow *UIDWindowArg(NSString *arg, NSString **err);
// Index of a window inside UIDAllWindows().
NSInteger UIDWindowIndex(NSWindow *window);
// Identifier used for a view in output: its address in hex.
NSString *UIDViewID(id object);
// Finds the live view (inside any window's content view tree) whose UIDViewID equals the argument.
NSView *UIDFindViewByID(NSString *identifier, NSString **err);
// The frame of a view in screen coordinates (AppKit orientation: origin at the bottom left of the primary screen).
NSRect UIDViewScreenRect(NSView *view);
// Converts a screen point to the window's base coordinates (plain frame arithmetic).
NSPoint UIDScreenToWindow(NSWindow *window, NSPoint screenPoint);
// Depth-first walk of a view tree; stops after a node limit and returns NO when it had to stop.
BOOL UIDWalkViews(NSView *root, void (^visit)(NSView *view, NSView *parent, int depth));
// Model helpers: numbers that are always valid JSON, rect arrays and their text form.
id UIDNumber(double value);
NSArray *UIDRectModel(NSRect rect);
NSString *UIDRectText(NSArray *rect);
// Class name of an object, "nil" for nil.
NSString *UIDClassName(id object);
// Serialises a model to pretty JSON; sets *err on failure.
NSString *UIDJSON(id model, NSString **err);
// Runs a block on the main run loop (in all common modes) and waits; returns NO on timeout.
BOOL UIDRunOnMain(double timeoutSeconds, void (^work)(void));
// Seconds since the first call, used as the timestamp of trace lines.
double UIDUptime(void);

// ---- command implementations; each returns the output text or nil with *err set ----
NSString *UIDCmdTree(UIDArgs *args, NSString **err);
NSString *UIDCmdButtons(UIDArgs *args, NSString **err);
NSString *UIDCmdHit(UIDArgs *args, NSString **err);
NSString *UIDCmdLayers(UIDArgs *args, NSString **err);
NSString *UIDCmdSnap(UIDArgs *args, NSString **err);
NSString *UIDCmdClick(UIDArgs *args, NSString **err);
NSString *UIDCmdPerform(UIDArgs *args, NSString **err);
NSString *UIDCmdSendAction(UIDArgs *args, NSString **err);
NSString *UIDCmdTrace(UIDArgs *args, NSString **err);
// Starts tracing at launch when DARLING_UIDEBUG_TRACE is set.
void UIDTraceStartFromEnvironment(void);

// ---- uidebug_trace.m ----
// Appends a line to the trace when the trace level is at least `level` (1 = actions and windows, 2 = also events, 3 = everything).
void UIDTraceLog(int level, NSString *format, ...) NS_FORMAT_FUNCTION(2, 3);
// The most recent trace lines, oldest first (up to `count`).
NSArray *UIDTraceRecent(NSUInteger count);
// Registers a connected socket that receives every new trace line until it fails; the trace takes over the descriptor.
void UIDTraceAddFollower(int fd);

// ---- uidebug_highlight.m ----
NSString *UIDCmdHighlight(UIDArgs *args, NSString **err);

// ---- uidebug_crash.m ----
// Plain-text dump of every window and view (the `tree` text), usable without a command line.
NSString *UIDStateText(void);
NSString *UIDCmdCrashlog(UIDArgs *args, NSString **err);
// Installs the fatal-signal, uncaught-exception and watchdog machinery that the environment asks for.
void UIDCrashStartFromEnvironment(void);
// Directory that receives crash and watchdog logs, created on demand.
NSString *UIDLogDirectory(void);
// Suffix-free file name part of the process, safe for use in paths.
NSString *UIDSafeProcessName(void);
