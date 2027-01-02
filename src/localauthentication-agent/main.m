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

#include <LocalAuthentication/LAPublicDefines.h>
#include <libproc.h>
#include <signal.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <xpc/xpc.h>
#include <xpc/launchd.h>
#import <AppKit/AppKit.h>

#include "LAAgentProtocol.h"
#include "LAHost.h"

@interface LADarlingFingerprintView : NSView
@end

@class LADarlingAuthenticationAgent;

@interface LADarlingRequest : NSObject <NSWindowDelegate>
{
@public
	LADarlingAuthenticationAgent *agent; // lives as long as the process
	xpc_connection_t peer;
	xpc_object_t response;
	int policy;
	int choice;
	pid_t pid;
	audit_token_t auditToken;
	uint64_t deadline;
	uint64_t setupDeadline;
	uint64_t probeDeadline;
	BOOL offeredFallback;
	NSString *reason;
	NSString *cancelTitle;
	NSString *fallbackTitle;
	NSString *name;
	NSString *iconPath;
	NSPanel *panel;
	NSView *fingerprintView;
	NSTextField *statusLabel;
	NSButton *fallbackButton;
}
- (void)resolveIdentity;
- (void)show:(enum la_prompt)prompt fallback:(BOOL)offer;
- (void)hide;
@end

@interface LADarlingAuthenticationAgent : NSObject <NSApplicationDelegate>
{
	NSMutableDictionary *_peers;
	NSMutableArray *_waiting;
	LADarlingRequest *_active;
	dispatch_queue_t _evaluationQueue;
	dispatch_queue_t _probeQueue;
	dispatch_source_t _timer;
	dispatch_source_t _termination;
	xpc_connection_t _listener;
	BOOL _hasDisplay;
	BOOL _workerBusy;
	BOOL _stopping;
	unsigned _probes;
	unsigned _connections;
	uint64_t _lastUse;
}
- (id)initWithDisplay:(BOOL)hasDisplay;
- (BOOL)listen;
- (void)endRequest:(LADarlingRequest *)request code:(int)code;
@end

static uint64_t monotonicMilliseconds(void)
{
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (uint64_t)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

static int unavailableCode(int policy)
{
	return policy == kLAPolicyDeviceOwnerAuthentication ? kLAErrorPasscodeNotSet : kLAErrorTouchIDNotAvailable;
}

@implementation LADarlingFingerprintView

- (void)drawRect:(NSRect)dirty
{
	[[NSColor controlTextColor] setStroke];
	NSBezierPath *path = [NSBezierPath bezierPath];
	[path setLineWidth:2];
	[path setLineCapStyle:NSRoundLineCapStyle];
	for (NSUInteger ridge = 0; ridge < 5; ridge++) {
		CGFloat offset = ridge * 5;
		[path moveToPoint:NSMakePoint(7 + offset, 13 + offset / 4)];
		[path curveToPoint:NSMakePoint(31, 51 - offset)
		     controlPoint1:NSMakePoint(1 + offset, 36)
		     controlPoint2:NSMakePoint(14 + offset / 2, 51 - offset)];
		[path curveToPoint:NSMakePoint(55 - offset, 17)
		     controlPoint1:NSMakePoint(49 - offset / 2, 51 - offset)
		     controlPoint2:NSMakePoint(55 - offset, 38)];
		[path lineToPoint:NSMakePoint(51 - offset, 7 + offset / 3)];
	}
	[path stroke];
}

@end

static NSTextField *label(NSRect frame, NSString *text)
{
	NSTextField *field = [[[NSTextField alloc] initWithFrame:frame] autorelease];
	[field setEditable:NO];
	[field setSelectable:NO];
	[field setBezeled:NO];
	[field setDrawsBackground:NO];
	[field setStringValue:text];
	return field;
}

static NSString *promptText(enum la_prompt prompt)
{
	switch (prompt) {
	case LA_PROMPT_PREPARING: return @"Preparing the fingerprint reader…";
	case LA_PROMPT_FINGER: return @"Use the fingerprint reader to continue.";
	case LA_PROMPT_BUSY: return @"The fingerprint reader is busy. Waiting to try again…";
	case LA_PROMPT_NO_MATCH: return @"Fingerprint did not match. Try again.";
	case LA_PROMPT_RETRY: return @"The reader could not scan your finger. Try again.";
	case LA_PROMPT_SHORT: return @"Swipe your finger across the entire reader.";
	case LA_PROMPT_CENTER: return @"Center your finger on the reader.";
	case LA_PROMPT_REMOVE: return @"Lift your finger and try again.";
	case LA_PROMPT_PASSWORD: return @"Complete authentication in the system password dialog.";
	}
	return @"";
}

@implementation LADarlingRequest

- (void)dealloc
{
	[self hide];
	[reason release];
	[cancelTitle release];
	[fallbackTitle release];
	[name release];
	[iconPath release];
	if (response)
		xpc_release(response);
	if (peer)
		xpc_release(peer);
	[super dealloc];
}

- (void)hide
{
	[panel setDelegate:nil];
	[panel close];
	[panel release];
	panel = nil;
	fingerprintView = nil;
	statusLabel = nil;
	fallbackButton = nil;
}

- (void)cancel:(id)sender
{
	// The worker still has to release the reader, which the program need not wait for.
	__atomic_store_n(&choice, LA_CHOICE_CANCEL, __ATOMIC_RELEASE);
	[agent endRequest:self code:kLAErrorUserCancel];
}

- (BOOL)windowShouldClose:(id)sender
{
	[self cancel:sender];
	return NO;
}

- (void)fallback:(id)sender
{
	int expected = LA_CHOICE_NONE;
	if (__atomic_compare_exchange_n(&choice, &expected, LA_CHOICE_FALLBACK, false,
	                                __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
		if (policy != kLAPolicyDeviceOwnerAuthentication) {
			[agent endRequest:self code:kLAErrorUserFallback];
			return;
		}
		[fallbackButton setEnabled:NO];
		[statusLabel setStringValue:@"Opening the system password dialog…"];
	}
}

- (void)resolveIdentity
{
	char path[PROC_PIDPATHINFO_MAXSIZE];
	if (proc_pidpath_audittoken(&auditToken, path, sizeof(path)) <= 0 &&
	    proc_pidpath(pid, path, sizeof(path)) <= 0)
		return;

	NSString *executable = [NSString stringWithUTF8String:path];
	NSString *directory = [executable stringByDeletingLastPathComponent];
	NSString *contents = [directory stringByDeletingLastPathComponent];
	NSString *bundlePath = [contents stringByDeletingLastPathComponent];
	NSBundle *bundle = nil;
	if ([[directory lastPathComponent] isEqualToString:@"MacOS"] &&
	    [[contents lastPathComponent] isEqualToString:@"Contents"] &&
	    [[bundlePath pathExtension] isEqualToString:@"app"])
		bundle = [NSBundle bundleWithPath:bundlePath];

	id displayName = [bundle objectForInfoDictionaryKey:@"CFBundleDisplayName"];
	if (![displayName isKindOfClass:[NSString class]] || ![displayName length])
		displayName = [bundle objectForInfoDictionaryKey:@"CFBundleName"];
	if (![displayName isKindOfClass:[NSString class]] || ![displayName length])
		displayName = [executable lastPathComponent];

	name = [displayName copy];
	iconPath = [(bundle ? bundlePath : executable) copy];
}

- (void)makePanel
{
	panel = [[NSPanel alloc] initWithContentRect:NSMakeRect(0, 0, 460, 228)
		styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
		backing:NSBackingStoreBuffered defer:NO];
	[panel setDelegate:self];
	[panel setReleasedWhenClosed:NO];
	[panel setHidesOnDeactivate:NO];
	[panel setFloatingPanel:NO];
	[panel setTitle:[NSString stringWithFormat:@"Authenticate for %@", name ?: @"Application"]];

	NSView *content = [panel contentView];
	NSImage *icon = iconPath ? [[NSWorkspace sharedWorkspace] iconForFile:iconPath] : nil;
	if (icon) {
		NSImageView *image = [[[NSImageView alloc] initWithFrame:NSMakeRect(22, 158, 36, 36)] autorelease];
		[image setImage:icon];
		[content addSubview:image];
	}
	NSTextField *reasonLabel = label(NSMakeRect(73, 123, 364, 80), reason);
	[[reasonLabel cell] setWraps:YES];
	[content addSubview:reasonLabel];

	fingerprintView = [[[LADarlingFingerprintView alloc]
		initWithFrame:NSMakeRect(14, 53, 62, 60)] autorelease];
	[content addSubview:fingerprintView];
	statusLabel = label(NSMakeRect(73, 55, 364, 50), @"");
	[[statusLabel cell] setWraps:YES];
	[content addSubview:statusLabel];

	NSButton *cancel = [[[NSButton alloc] initWithFrame:NSMakeRect(320, 17, 120, 29)] autorelease];
	[cancel setTitle:[cancelTitle length] ? cancelTitle : @"Cancel"];
	[cancel setBezelStyle:NSRoundedBezelStyle];
	[cancel setTarget:self];
	[cancel setAction:@selector(cancel:)];
	[cancel setKeyEquivalent:@"\033"];
	[content addSubview:cancel];

	if (!fallbackTitle || [fallbackTitle length]) {
		fallbackButton = [[[NSButton alloc] initWithFrame:NSMakeRect(145, 17, 170, 29)] autorelease];
		[fallbackButton setTitle:fallbackTitle ?: @"Use Password"];
		[fallbackButton setBezelStyle:NSRoundedBezelStyle];
		[fallbackButton setTarget:self];
		[fallbackButton setAction:@selector(fallback:)];
		[content addSubview:fallbackButton];
	}

	[panel center];
}

- (void)show:(enum la_prompt)prompt fallback:(BOOL)offer
{
	enum la_choice selected = __atomic_load_n(&choice, __ATOMIC_ACQUIRE);
	if (selected == LA_CHOICE_CANCEL || selected == LA_CHOICE_GONE)
		return;
	BOOL first = panel == nil;
	if (first)
		[self makePanel];
	BOOL showingPassword = prompt == LA_PROMPT_PASSWORD;
	if (showingPassword) {
		// Leave room near the center for the desktop's authentication dialog.
		NSScreen *screen = [panel screen] ?: [NSScreen mainScreen];
		NSRect area = [screen visibleFrame];
		[panel setFrameTopLeftPoint:NSMakePoint(NSMaxX(area) - NSWidth([panel frame]) - 24,
		                                      NSMaxY(area) - 38)];
	}
	[fingerprintView setHidden:showingPassword];
	[statusLabel setStringValue:promptText(prompt)];
	// The biometrics-only policy offers the application's fallback after a
	// failed match. Owner authentication can switch to the password up front.
	if (prompt == LA_PROMPT_NO_MATCH || policy == kLAPolicyDeviceOwnerAuthentication)
		offeredFallback = YES;
	[fallbackButton setHidden:!offer || !offeredFallback];
	if (first) {
		[panel makeKeyAndOrderFront:nil];
		if (!showingPassword)
			[NSApp activateIgnoringOtherApps:YES];
	}
}

@end

static NSString *getString(xpc_object_t message, const char *key)
{
	const char *text = xpc_dictionary_get_string(message, key);
	if (!text)
		return nil;
	// Bound the amount of display text retained for each queued request.
	NSString *value = [NSString stringWithUTF8String:text];
	return [value length] > 4096 ? [value substringToIndex:4096] : value;
}

static void sendResult(LADarlingRequest *request, struct la_host_result result)
{
	if (!request->response)
		return;
	xpc_dictionary_set_int64(request->response, LA_AGENT_RESULT, result.code);
	xpc_dictionary_set_bool(request->response, LA_AGENT_READER, result.reader);
	if (result.domain)
		xpc_dictionary_set_data(request->response, LA_AGENT_DOMAIN_STATE, [result.domain bytes], [result.domain length]);
	xpc_connection_send_message(request->peer, request->response);
	xpc_release(request->response);
	request->response = NULL;
}

@implementation LADarlingAuthenticationAgent

- (id)initWithDisplay:(BOOL)hasDisplay
{
	if ((self = [super init])) {
		_hasDisplay = hasDisplay;
		_peers = [[NSMutableDictionary alloc] init];
		_waiting = [[NSMutableArray alloc] init];
		_evaluationQueue = dispatch_queue_create("org.darlinghq.LocalAuthentication.host", DISPATCH_QUEUE_SERIAL);
		// Concurrent, so that a program does not wait for the answer to another one.
		_probeQueue = dispatch_queue_create("org.darlinghq.LocalAuthentication.probe", DISPATCH_QUEUE_CONCURRENT);
		_lastUse = monotonicMilliseconds();
	}
	return self;
}

- (BOOL)isIdle
{
	return !_connections && !_active && !_workerBusy && !_probes && ![_waiting count];
}

// The timer watches the deadlines of requests, or else the time until the agent ends unused.
- (void)scheduleTimer
{
	uint64_t interval = (_active || [_waiting count] ? 250 : LA_AGENT_IDLE_SECONDS * 1000 / 4) * NSEC_PER_MSEC;
	dispatch_source_set_timer(_timer, dispatch_time(DISPATCH_TIME_NOW, interval), interval, interval / 10);
}

- (void)timerFired
{
	[self expireRequests];
	// launchd starts the agent again for the next request.
	if (!_stopping && [self isIdle] && la_host_idle() &&
	    monotonicMilliseconds() - _lastUse >= LA_AGENT_IDLE_SECONDS * 1000)
		exit(0);
}

- (void)startNext
{
	if (_stopping || _active || _workerBusy || ![_waiting count])
		return;

	LADarlingRequest *request = [_waiting objectAtIndex:0];
	_active = [request retain];
	[_waiting removeObjectAtIndex:0];
	uint64_t now = monotonicMilliseconds();
	// The worker has limits of its own. These are for a call that hangs, such as opening a socket.
	request->setupDeadline = now + LA_AGENT_START_SECONDS * 1000;
	_workerBusy = YES;
	[self scheduleTimer];
	BOOL display = _hasDisplay;
	dispatch_async(_evaluationQueue, ^{
		@autoreleasepool {
			__block BOOL resolvedIdentity = NO;
			struct la_host_result result = la_host_evaluate(request->policy, display, &request->choice,
				^(enum la_prompt prompt, bool offer) {
				if (display && !resolvedIdentity) {
					[request resolveIdentity];
					resolvedIdentity = YES;
				}
				dispatch_async(dispatch_get_main_queue(), ^{
					if (_active != request)
						return;
					// The finger and the password have the full time each.
					if (request->setupDeadline || prompt == LA_PROMPT_PASSWORD)
						request->deadline = monotonicMilliseconds() + (LA_AGENT_EVALUATION_SECONDS + 5) * 1000;
					request->setupDeadline = 0;
					if (display)
						[request show:prompt fallback:offer];
				});
			});
			// A C aggregate does not retain its Objective-C members when copied to a block.
			NSData *domain = result.domain;
			int code = result.code;
			bool reader = result.reader;
			dispatch_async(dispatch_get_main_queue(), ^{
				_workerBusy = NO;
				[self endRequest:request result:(struct la_host_result){code, reader, domain}];
				if (_stopping)
					exit(0);
				[self startNext];
			});
		}
	});
}

// The one place that answers the active request. A later result of its worker finds it gone.
- (void)endRequest:(LADarlingRequest *)request result:(struct la_host_result)result
{
	_lastUse = monotonicMilliseconds();
	if (_active != request)
		return;
	sendResult(request, result);
	[request hide];
	// The request may be the sender of a message that is still running.
	[_active autorelease];
	_active = nil;
	[self scheduleTimer];
}

- (void)endRequest:(LADarlingRequest *)request code:(int)code
{
	[self endRequest:request result:(struct la_host_result){code, code == kLAErrorUserFallback, nil}];
}

- (void)peerGone:(xpc_connection_t)peer
{
	NSValue *key = [NSValue valueWithPointer:peer];
	LADarlingRequest *request = [_peers objectForKey:key];
	if (request) {
		__atomic_store_n(&request->choice, LA_CHOICE_GONE, __ATOMIC_RELEASE);
		if (request->response) {
			xpc_release(request->response);
			request->response = NULL;
		}
		[request hide];
		[_waiting removeObjectIdenticalTo:request];
		[_peers removeObjectForKey:key];
	}
	_connections--;
	_lastUse = monotonicMilliseconds();
	xpc_connection_set_event_handler(peer, ^(xpc_object_t event) {});
	xpc_connection_cancel(peer);
	xpc_release(peer);
}

- (void)receive:(xpc_object_t)message from:(xpc_connection_t)peer
{
	NSValue *key = [NSValue valueWithPointer:peer];
	if (_stopping || [_peers objectForKey:key])
		return;
	xpc_object_t response = xpc_dictionary_create_reply(message);
	if (!response)
		return;
	const char *operation = xpc_dictionary_get_string(message, LA_AGENT_OPERATION);
	int64_t policy = xpc_dictionary_get_int64(message, LA_AGENT_POLICY);
	pid_t pid = xpc_connection_get_pid(peer);
	BOOL probe = operation && !strcmp(operation, LA_AGENT_PROBE);
	NSString *reason = getString(message, LA_AGENT_REASON);
	if (pid <= 0 || xpc_connection_get_euid(peer) != geteuid() ||
	    (policy != kLAPolicyDeviceOwnerAuthenticationWithBiometrics &&
	     policy != kLAPolicyDeviceOwnerAuthentication) ||
	    (!probe && (!operation || strcmp(operation, LA_AGENT_EVALUATE) || ![reason length]))) {
		xpc_dictionary_set_int64(response, LA_AGENT_RESULT, kLAErrorAuthenticationFailed);
		xpc_connection_send_message(peer, response);
		xpc_release(response);
		return;
	}
	if ((probe && _probes >= 16) || (!probe && [_waiting count] >= 32)) {
		xpc_dictionary_set_int64(response, LA_AGENT_RESULT, kLAErrorSystemCancel);
		xpc_connection_send_message(peer, response);
		xpc_release(response);
		return;
	}

	LADarlingRequest *request = [[[LADarlingRequest alloc] init] autorelease];
	request->agent = self;
	request->peer = peer;
	xpc_retain(peer);
	request->response = response;
	request->pid = pid;
	xpc_dictionary_get_audit_token(message, &request->auditToken);
	request->policy = (int)policy;
	[_peers setObject:request forKey:key];
	if (probe) {
		_probes++;
		uint64_t latest = monotonicMilliseconds() + LA_AGENT_PROBE_SECONDS * 1000;
		request->probeDeadline = MIN(xpc_dictionary_get_uint64(message, LA_AGENT_DEADLINE), latest);
		BOOL display = _hasDisplay;
		dispatch_async(_probeQueue, ^{
			@autoreleasepool {
				struct la_host_result result = la_host_probe(request->policy, display, request->probeDeadline, &request->choice);
				NSData *domain = result.domain;
				int code = result.code;
				bool reader = result.reader;
				dispatch_async(dispatch_get_main_queue(), ^{
					_probes--;
					_lastUse = monotonicMilliseconds();
					sendResult(request, (struct la_host_result){code, reader, domain});
				});
			}
		});
		return;
	}

	request->reason = [reason copy];
	request->cancelTitle = [getString(message, LA_AGENT_CANCEL_TITLE) copy];
	request->fallbackTitle = [getString(message, LA_AGENT_FALLBACK_TITLE) copy];
	request->deadline = monotonicMilliseconds() + LA_AGENT_QUEUE_SECONDS * 1000;

	xpc_object_t accepted = xpc_dictionary_create(NULL, NULL, 0);
	if (accepted) {
		xpc_dictionary_set_bool(accepted, LA_AGENT_ACCEPTED, true);
		xpc_connection_send_message(peer, accepted);
		xpc_release(accepted);
	}
	[_waiting addObject:request];
	[self scheduleTimer];
	[self startNext];
}

- (void)expireRequests
{
	uint64_t now = monotonicMilliseconds();
	if (_active && (_active->setupDeadline ? _active->setupDeadline : _active->deadline) <= now) {
		__atomic_store_n(&_active->choice, LA_CHOICE_GONE, __ATOMIC_RELEASE);
		int code = _active->setupDeadline ? unavailableCode(_active->policy) : kLAErrorSystemCancel;
		[self endRequest:_active result:(struct la_host_result){code, false, nil}];
	}
	NSArray *waiting = [[_waiting copy] autorelease];
	for (LADarlingRequest *request in waiting) {
		if (request->deadline <= now) {
			sendResult(request, (struct la_host_result){kLAErrorSystemCancel, false, nil});
			[_waiting removeObjectIdenticalTo:request];
		}
	}
}

- (void)shutdown
{
	if (_stopping)
		return;
	_stopping = YES;
	for (LADarlingRequest *request in [_peers allValues]) {
		__atomic_store_n(&request->choice, LA_CHOICE_GONE, __ATOMIC_RELEASE);
		[request hide];
	}
	if (!_workerBusy)
		exit(0);

	// Give the worker time for both cleanup calls. fprintd also drops the claim of a connection that closes.
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 4 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
		exit(0);
	});
}

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)application
{
	[self shutdown];
	return NSTerminateLater;
}

- (BOOL)listen
{
	dispatch_queue_t main = dispatch_get_main_queue();
	_listener = xpc_connection_create_mach_service(LA_AGENT_SERVICE, main, XPC_CONNECTION_MACH_SERVICE_LISTENER);
	if (!_listener)
		return NO;

	xpc_connection_set_event_handler(_listener, ^(xpc_object_t object) {
		@autoreleasepool {
			if (xpc_get_type(object) == XPC_TYPE_ERROR) {
				[self shutdown];
				return;
			}
			if (xpc_get_type(object) != XPC_TYPE_CONNECTION)
				return;
			xpc_connection_t peer = (xpc_connection_t)object;
			xpc_retain(peer);
			_connections++;
			// The error handler owns this reference until it closes the peer.
			void *peerPointer = (void *)peer;
			xpc_connection_set_target_queue(peer, main);
			xpc_connection_set_event_handler(peer, ^(xpc_object_t event) {
				@autoreleasepool {
					xpc_connection_t connection = (xpc_connection_t)peerPointer;
					if (xpc_get_type(event) == XPC_TYPE_DICTIONARY)
						[self receive:event from:connection];
					else if (xpc_get_type(event) == XPC_TYPE_ERROR)
						[self peerGone:connection];
				}
			});
			xpc_connection_resume(peer);
		}
	});
	xpc_connection_resume(_listener);

	_timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, main);
	_termination = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, SIGTERM, 0, main);
	if (!_timer || !_termination)
		return NO;
	signal(SIGTERM, SIG_IGN);
	dispatch_source_set_event_handler(_termination, ^{ [self shutdown]; });
	dispatch_resume(_termination);
	[self scheduleTimer];
	dispatch_source_set_event_handler(_timer, ^{
		@autoreleasepool {
			[self timerFired];
		}
	});
	dispatch_resume(_timer);
	return YES;
}

@end

int main(void)
{
	// This asks the host's own services to confirm user presence. There is no
	// secure enclave and no protection against other programs of the same user.
	@autoreleasepool {
		const char *x11 = getenv("DISPLAY");
		const char *wayland = getenv("WAYLAND_DISPLAY");
		BOOL display = (x11 && *x11) || (wayland && *wayland);
		LADarlingAuthenticationAgent *agent = [[LADarlingAuthenticationAgent alloc] initWithDisplay:display];
		if (![agent listen])
			return EXIT_FAILURE;
		if (display) {
			[NSApplication sharedApplication];
			[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
			[NSApp setDelegate:agent];
			[NSApp run];
		} else {
			dispatch_main();
		}
		[agent release];
	}
	return EXIT_SUCCESS;
}
