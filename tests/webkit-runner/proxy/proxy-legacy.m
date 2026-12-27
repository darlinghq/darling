// Copyright (C) 2026 Lubos Dolezel
//
// The WebKit 1 API of a 32-bit process (i386, or ppc built with the ppc toolchain) through the WebKit runner:
// WebKit.framework's proxy WebView shows pages that the 64-bit runner renders. Each check uses only the
// documented API of WebView, WebFrame, the frame load and policy delegates, HIWebView, NSView and NSEvent.
//
//   proxy-legacy <check>...    checks: load js policy timers input script crash carbon (or all)
//
// Needs the installed runner (WebKit.framework/Versions/A/Helpers/WebKitRunner) and a display. Prints a line
// per check and "PASS, 0 failures" at the end; the exit status is the number of failures.
//
// Written for manual reference counting and GCC (the ppc slice): no blocks, no literals, no properties.
#import <AppKit/AppKit.h>
#import <WebKit/WebView.h>
#import <WebKit/WebFrame.h>
#import <WebKit/WebScriptObject.h>
#import <WebKit/HIWebView.h>
#import <WebKit/CarbonUtils.h>
#include <Carbon/Carbon.h>
#include <libproc.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <unistd.h>

// Declared by Apple's WebView.h; the stub's public header leaves them out.
@interface WebView (ProxyTestAPI)
- (NSString *)stringByEvaluatingJavaScriptFromString:(NSString *)script;
- (WebScriptObject *)windowScriptObject;
@end

// WebPolicyDecisionListener, as Apple's WebPolicyDelegate.h declares it.
@protocol ProxyTestDecisionListener <NSObject>
- (void)use;
- (void)ignore;
@end

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); failures++; } \
	else printf("ok: %s\n", #c); } while (0)

static const int kWidth = 320, kHeight = 240;
static char gDir[256];

// --- pages --------------------------------------------------------------------------------------

static NSURL* writePage(const char* name, const char* html)
{
	char path[512];
	FILE* f;
	snprintf(path, sizeof(path), "%s/%s", gDir, name);
	f = fopen(path, "w");
	if (f == NULL)
		return nil;
	fputs(html, f);
	fclose(f);
	return [NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];
}

static NSString* colourPage(const char* title, const char* colour)
{
	return [NSString stringWithFormat:@"<html><head><title>%s</title><style>html,body{margin:0;height:100%%;"
		"background:%s}</style></head><body></body></html>", title, colour];
}

// --- delegates ----------------------------------------------------------------------------------

@interface ProxyTestDelegate : NSObject
{
@public
	int finished, failed;
	int policyQuestions, blocked;
	NSString* lastURL;
}
@end

@implementation ProxyTestDelegate
- (void)webView:(WebView*)sender didFinishLoadForFrame:(WebFrame*)frame
{
	if (frame == [sender mainFrame])
		finished++;
}
- (void)webView:(WebView*)sender didFailLoadWithError:(NSError*)error forFrame:(WebFrame*)frame
{
	if (frame == [sender mainFrame])
		failed++;
}
- (void)webView:(WebView*)sender didFailProvisionalLoadWithError:(NSError*)error forFrame:(WebFrame*)frame
{
	if (frame == [sender mainFrame])
		failed++;
}
// WebPolicyDelegate: everything is used except blocked.html
- (void)webView:(WebView*)webView decidePolicyForNavigationAction:(NSDictionary*)action request:(NSURLRequest*)request
	frame:(WebFrame*)frame decisionListener:(id<ProxyTestDecisionListener>)listener
{
	NSString* path = [[request URL] path];
	policyQuestions++;
	[lastURL release];
	lastURL = [[[request URL] absoluteString] retain];
	if (path != nil && [[path lastPathComponent] isEqualToString:@"blocked.html"]) {
		blocked++;
		[listener ignore];
	} else {
		[listener use];
	}
}
@end

// Objects given to script. Exported: only what a class whose exclusion methods answer NO declares (WebScripting
// informal protocol); a class without them exports nothing. Observed the same on macOS 10.14.4 and 26.7.3.
@interface ScriptPlain : NSObject
{
	NSString* name;
}
- (NSString*)hello;
@end

@implementation ScriptPlain
- (id)init
{
	if ((self = [super init]))
		name = @"plain-name";
	return self;
}
- (NSString*)hello
{
	return @"plain-hello";
}
@end

@interface ScriptOpen : NSObject
{
	NSString* name;
}
- (NSString*)hello;
- (NSString*)echo:(NSString*)s;
@end

@implementation ScriptOpen
- (id)init
{
	if ((self = [super init]))
		name = @"open-name";
	return self;
}
- (NSString*)hello
{
	return @"open-hello";
}
- (NSString*)echo:(NSString*)s
{
	return [@"echo:" stringByAppendingString:s];
}
+ (BOOL)isSelectorExcludedFromWebScript:(SEL)selector
{
	return NO;
}
+ (BOOL)isKeyExcludedFromWebScript:(const char*)key
{
	return NO;
}
@end

// Each kind of name has its own default: a class with one of the methods exports nothing of the other kind.
@interface ScriptMethods : ScriptPlain
@end

@implementation ScriptMethods
+ (BOOL)isSelectorExcludedFromWebScript:(SEL)selector
{
	return NO;
}
@end

@interface ScriptKeys : ScriptPlain
@end

@implementation ScriptKeys
+ (BOOL)isKeyExcludedFromWebScript:(const char*)key
{
	return NO;
}
@end

@interface ScriptDelegate : ProxyTestDelegate
@end

@implementation ScriptDelegate
- (void)webView:(WebView*)sender didClearWindowObject:(WebScriptObject*)window forFrame:(WebFrame*)frame
{
	ScriptPlain* plain = [[ScriptPlain alloc] init];
	ScriptOpen* open = [[ScriptOpen alloc] init];
	[window setValue:plain forKey:@"plainObject"];
	[window setValue:open forKey:@"openObject"];
	[plain release];
	[open release];
	[window setValue:[[[ScriptMethods alloc] init] autorelease] forKey:@"methodsObject"];
	[window setValue:[[[ScriptKeys alloc] init] autorelease] forKey:@"keysObject"];
}
@end

// --- helpers ------------------------------------------------------------------------------------

static void spin(double seconds)
{
	NSDate* until = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while ([until timeIntervalSinceNow] > 0) {
		NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
		[[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
		[pool release];
	}
}

static int waitForFinish(ProxyTestDelegate* d, int count, double seconds)
{
	NSDate* until = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while (d->finished < count && d->failed == 0 && [until timeIntervalSinceNow] > 0) {
		NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
		[[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
		[pool release];
	}
	return d->finished >= count;
}

// The colour of pixel (x, y), top left origin, of what the view draws.
// The title can come after the load finished (the frame load delegate's order of the two is not documented).
static int waitForTitle(WebView* webView, NSString* title, double seconds)
{
	NSDate* until = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while (![[webView mainFrameTitle] isEqualToString:title] && [until timeIntervalSinceNow] > 0) {
		NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
		[[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
		[pool release];
	}
	return [[webView mainFrameTitle] isEqualToString:title];
}

static void viewPixel(NSView* view, int x, int y, unsigned char rgba[4])
{
	NSRect bounds = [view bounds];
	NSBitmapImageRep* rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
		pixelsWide:(NSInteger) bounds.size.width pixelsHigh:(NSInteger) bounds.size.height bitsPerSample:8
		samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
	const unsigned char* p;
	memset(rgba, 0, 4);
	if (rep == nil)
		return;
	memset([rep bitmapData], 0, [rep bytesPerRow] * [rep pixelsHigh]);
	[view cacheDisplayInRect:bounds toBitmapImageRep:rep];
	p = [rep bitmapData] + y * [rep bytesPerRow] + x * 4;
	memcpy(rgba, p, 4);
	[rep release];
}

static int near(int a, int b)
{
	return a - b <= 12 && b - a <= 12;
}

static int isColour(const unsigned char p[4], int r, int g, int b)
{
	return near(p[0], r) && near(p[1], g) && near(p[2], b) && p[3] == 255;
}

// Waits until the centre of the view shows the colour (r, g, b), or until it shows anything else when
// wantIt is 0. Returns whether it did.
static int waitForColour(NSView* view, int r, int g, int b, int wantIt, double seconds)
{
	NSDate* until = [NSDate dateWithTimeIntervalSinceNow:seconds];
	unsigned char p[4];
	do {
		viewPixel(view, kWidth / 2, kHeight / 2, p);
		if (isColour(p, r, g, b) == wantIt) {
			printf("centre pixel: %d %d %d %d\n", p[0], p[1], p[2], p[3]);
			return 1;
		}
		spin(0.1);
	} while ([until timeIntervalSinceNow] > 0);
	printf("centre pixel: %d %d %d %d (timed out)\n", p[0], p[1], p[2], p[3]);
	return 0;
}

static NSWindow* makeWindow(NSView* content)
{
	NSWindow* window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, kWidth, kHeight)
		styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO];
	[window setContentView:content];
	[window makeKeyAndOrderFront:nil];
	return window;
}

static WebView* makeWebView(ProxyTestDelegate* d, NSWindow** window)
{
	WebView* webView = [[WebView alloc] initWithFrame:NSMakeRect(0, 0, kWidth, kHeight) frameName:nil groupName:nil];
	[webView setFrameLoadDelegate:d];
	[webView setPolicyDelegate:d];
	*window = makeWindow(webView);
	return webView;
}

static void loadURL(WebView* webView, NSURL* url)
{
	[[webView mainFrame] loadRequest:[NSURLRequest requestWithURL:url]];
}

// The pids of this process's children (the runner is one).
static int childPids(pid_t* pids, int max)
{
	int n = proc_listchildpids(getpid(), pids, max * (int) sizeof(pid_t));
	if (n > 0)
		return n;
	{
		int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0 };
		size_t size = 0;
		struct kinfo_proc* procs;
		int i, count = 0;
		if (sysctl(mib, 3, NULL, &size, NULL, 0) != 0 || size == 0)
			return 0;
		procs = malloc(size);
		if (procs == NULL || sysctl(mib, 3, procs, &size, NULL, 0) != 0) {
			free(procs);
			return 0;
		}
		for (i = 0; i < (int) (size / sizeof(*procs)) && count < max; i++)
			if (procs[i].kp_eproc.e_ppid == getpid())
				pids[count++] = procs[i].kp_proc.p_pid;
		free(procs);
		return count;
	}
}

static pid_t runnerPid(void)
{
	pid_t pids[16];
	int n = childPids(pids, 16);
	return n > 0 ? pids[n - 1] : 0;
}

// --- checks -------------------------------------------------------------------------------------

// A local page is shown: the proxy view draws the runner's frame.
static void checkLoad(void)
{
	ProxyTestDelegate* d = [[ProxyTestDelegate alloc] init];
	NSWindow* window;
	WebView* webView = makeWebView(d, &window);
	NSURL* url = writePage("load.html", [colourPage("Load", "rgb(0,128,255)") UTF8String]);

	printf("== load\n");
	loadURL(webView, url);
	CHECK(waitForFinish(d, 1, 60));
	CHECK(d->failed == 0);
	CHECK(waitForTitle(webView, @"Load", 10));
	CHECK(waitForColour(webView, 0, 128, 255, 1, 20));
	[window close];
	[webView close];
	[webView release];
	[d release];
}

static void checkJavaScript(void)
{
	ProxyTestDelegate* d = [[ProxyTestDelegate alloc] init];
	NSWindow* window;
	WebView* webView = makeWebView(d, &window);
	NSString* result;

	printf("== js\n");
	loadURL(webView, writePage("js.html", [colourPage("Script", "white") UTF8String]));
	CHECK(waitForFinish(d, 1, 60));
	result = [webView stringByEvaluatingJavaScriptFromString:@"document.title + ':' + (6 * 7)"];
	printf("result: %s\n", result ? [result UTF8String] : "(nil)");
	CHECK([result isEqualToString:@"Script:42"]);
	// a value that is not a string is converted; an exception gives the empty string
	CHECK([[webView stringByEvaluatingJavaScriptFromString:@"1 + 1"] isEqualToString:@"2"]);
	CHECK([[webView stringByEvaluatingJavaScriptFromString:@"throw new Error('x')"] isEqualToString:@""]);
	// the page sees changes made by script
	[webView stringByEvaluatingJavaScriptFromString:@"document.body.style.background = 'rgb(255,0,0)'"];
	CHECK(waitForColour(webView, 255, 0, 0, 1, 20));
	[window close];
	[webView close];
	[webView release];
	[d release];
}

// The policy delegate decides; an ignored navigation leaves the page as it was.
static void checkPolicy(void)
{
	ProxyTestDelegate* d = [[ProxyTestDelegate alloc] init];
	NSWindow* window;
	WebView* webView = makeWebView(d, &window);

	printf("== policy\n");
	writePage("blocked.html", [colourPage("Blocked", "black") UTF8String]);
	writePage("allowed.html", [colourPage("Allowed", "rgb(0,160,0)") UTF8String]);
	loadURL(webView, writePage("policy.html", [colourPage("Policy", "white") UTF8String]));
	CHECK(waitForFinish(d, 1, 60));
	CHECK(d->policyQuestions >= 1);

	[webView stringByEvaluatingJavaScriptFromString:@"location.href = 'blocked.html'"];
	spin(3);
	CHECK(d->blocked == 1);
	CHECK(d->lastURL != nil && [d->lastURL hasSuffix:@"blocked.html"]);
	CHECK(waitForTitle(webView, @"Policy", 10));
	CHECK([[webView mainFrameURL] hasSuffix:@"policy.html"]);

	[webView stringByEvaluatingJavaScriptFromString:@"location.href = 'allowed.html'"];
	CHECK(waitForFinish(d, 2, 30));
	CHECK(waitForTitle(webView, @"Allowed", 10));
	CHECK(waitForColour(webView, 0, 160, 0, 1, 20));
	[window close];
	[webView close];
	[webView release];
	[d release];
}

// The page is not treated as hidden: timers and animation frames run at their normal rates although the
// runner's window is never shown.
static void checkTimers(void)
{
	ProxyTestDelegate* d = [[ProxyTestDelegate alloc] init];
	NSWindow* window;
	WebView* webView = makeWebView(d, &window);
	int frames, ticks;

	printf("== timers\n");
	loadURL(webView, writePage("timers.html",
		"<html><head><title>Timers</title><script>var frames = 0, ticks = 0;"
		"function frame() { frames++; requestAnimationFrame(frame); }"
		"function tick() { ticks++; setTimeout(tick, 20); }"
		"requestAnimationFrame(frame); setTimeout(tick, 20);</script></head><body></body></html>"));
	CHECK(waitForFinish(d, 1, 60));
	spin(2);
	frames = [[webView stringByEvaluatingJavaScriptFromString:@"frames"] intValue];
	ticks = [[webView stringByEvaluatingJavaScriptFromString:@"ticks"] intValue];
	printf("in about 2 s: %d animation frames, %d timer ticks; document.hidden=%s visibilityState=%s\n", frames, ticks,
		[[webView stringByEvaluatingJavaScriptFromString:@"String(document.hidden)"] UTF8String],
		[[webView stringByEvaluatingJavaScriptFromString:@"document.visibilityState"] UTF8String]);
	CHECK(frames >= 20);
	CHECK(ticks >= 20);
	CHECK([[webView stringByEvaluatingJavaScriptFromString:@"document.visibilityState"] isEqualToString:@"visible"]);
	[window close];
	[webView close];
	[webView release];
	[d release];
}

static NSEvent* mouseEvent(NSWindow* window, NSEventType type, NSPoint where)
{
	return [NSEvent mouseEventWithType:type location:where modifierFlags:0 timestamp:[NSDate timeIntervalSinceReferenceDate]
		windowNumber:[window windowNumber] context:nil eventNumber:0 clickCount:1 pressure:1.0];
}

static void click(NSWindow* window, int x, int y)
{
	// window coordinates have their origin at the bottom left
	NSPoint where = NSMakePoint(x, kHeight - y);
	[window sendEvent:mouseEvent(window, NSLeftMouseDown, where)];
	spin(0.2);
	[window sendEvent:mouseEvent(window, NSLeftMouseUp, where)];
	spin(0.5);
}

static void type(NSWindow* window, NSString* text)
{
	NSUInteger i;
	for (i = 0; i < [text length]; i++) {
		NSString* c = [text substringWithRange:NSMakeRange(i, 1)];
		NSEvent* down = [NSEvent keyEventWithType:NSKeyDown location:NSZeroPoint modifierFlags:0
			timestamp:[NSDate timeIntervalSinceReferenceDate] windowNumber:[window windowNumber] context:nil
			characters:c charactersIgnoringModifiers:c isARepeat:NO keyCode:0];
		NSEvent* up = [NSEvent keyEventWithType:NSKeyUp location:NSZeroPoint modifierFlags:0
			timestamp:[NSDate timeIntervalSinceReferenceDate] windowNumber:[window windowNumber] context:nil
			characters:c charactersIgnoringModifiers:c isARepeat:NO keyCode:0];
		[window sendEvent:down];
		[window sendEvent:up];
		spin(0.1);
	}
	spin(0.5);
}

// A click on a link follows it; typing into a text field enters the text.
static void checkInput(void)
{
	ProxyTestDelegate* d = [[ProxyTestDelegate alloc] init];
	NSWindow* window;
	WebView* webView = makeWebView(d, &window);
	NSString* value;

	printf("== input\n");
	writePage("target.html", [colourPage("Target", "rgb(255,128,0)") UTF8String]);
	loadURL(webView, writePage("input.html",
		"<html><head><title>Input</title><style>body{margin:0}"
		"#link{position:absolute;left:0;top:0;width:150px;height:100px;display:block;background:#08f}"
		"#field{position:absolute;left:10px;top:150px;width:200px;height:30px}</style></head><body>"
		"<a id=link href='target.html'>link</a><input id=field type=text></body></html>"));
	CHECK(waitForFinish(d, 1, 60));
	CHECK([window makeFirstResponder:webView]);

	click(window, 20, 165);
	type(window, @"abc");
	value = [webView stringByEvaluatingJavaScriptFromString:@"document.getElementById('field').value"];
	printf("field: %s\n", value ? [value UTF8String] : "(nil)");
	CHECK([value isEqualToString:@"abc"]);

	click(window, 50, 50);
	CHECK(waitForFinish(d, 2, 30));
	CHECK(waitForTitle(webView, @"Target", 10));
	CHECK(waitForColour(webView, 255, 128, 0, 1, 20));
	[window close];
	[webView close];
	[webView release];
	[d release];
}

// Client objects in script: the exclusion methods decide what script can use.
static void checkScript(void)
{
	ScriptDelegate* d = [[ScriptDelegate alloc] init];
	NSWindow* window;
	WebView* webView = makeWebView(d, &window);

	printf("== script\n");
	loadURL(webView, writePage("script.html", [colourPage("Script", "white") UTF8String]));
	CHECK(waitForFinish(d, 1, 60));
	CHECK([[webView stringByEvaluatingJavaScriptFromString:@"typeof plainObject"] isEqualToString:@"object"]);
	CHECK([[webView stringByEvaluatingJavaScriptFromString:@"typeof plainObject.hello"] isEqualToString:@"undefined"]);
	CHECK([[webView stringByEvaluatingJavaScriptFromString:@"String(plainObject.name)"] isEqualToString:@"undefined"]);
	CHECK([[webView stringByEvaluatingJavaScriptFromString:@"openObject.hello()"] isEqualToString:@"open-hello"]);
	CHECK([[webView stringByEvaluatingJavaScriptFromString:@"openObject.echo_('x')"] isEqualToString:@"echo:x"]);
	CHECK([[webView stringByEvaluatingJavaScriptFromString:@"String(openObject.name)"] isEqualToString:@"open-name"]);
	CHECK([[webView stringByEvaluatingJavaScriptFromString:@"typeof openObject.description"] isEqualToString:@"undefined"]);
	CHECK([[webView stringByEvaluatingJavaScriptFromString:@"methodsObject.hello() + ' ' + methodsObject.name"] isEqualToString:@"plain-hello undefined"]);
	CHECK([[webView stringByEvaluatingJavaScriptFromString:@"typeof keysObject.hello + ' ' + keysObject.name"] isEqualToString:@"undefined plain-name"]);
	[window close];
	[webView close];
	[webView release];
	[d release];
}

// The runner is killed: the view goes blank, and the next load starts a new runner that shows the page.
static void checkCrash(void)
{
	ProxyTestDelegate* d = [[ProxyTestDelegate alloc] init];
	NSWindow* window;
	WebView* webView = makeWebView(d, &window);
	pid_t first, second;

	printf("== crash\n");
	loadURL(webView, writePage("before.html", [colourPage("Before", "rgb(0,128,255)") UTF8String]));
	CHECK(waitForFinish(d, 1, 60));
	CHECK(waitForColour(webView, 0, 128, 255, 1, 20));
	first = runnerPid();
	printf("runner pid: %d\n", (int) first);
	CHECK(first > 0);
	if (first <= 0)
		return;
	CHECK(kill(first, SIGKILL) == 0);
	CHECK(waitForColour(webView, 0, 128, 255, 0, 20));

	loadURL(webView, writePage("after.html", [colourPage("After", "rgb(0,160,0)") UTF8String]));
	CHECK(waitForFinish(d, 2, 60));
	CHECK(waitForTitle(webView, @"After", 10));
	CHECK(waitForColour(webView, 0, 160, 0, 1, 20));
	second = runnerPid();
	printf("new runner pid: %d\n", (int) second);
	CHECK(second > 0 && second != first);
	[window close];
	[webView close];
	[webView release];
	[d release];
}

// The WebView of an HIWebView (Carbon) shows a page, drawn into the HIView's context.
static void checkCarbon(void)
{
	ProxyTestDelegate* d = [[ProxyTestDelegate alloc] init];
	HIViewRef view = NULL;
	WebView* webView;
	HIRect frame = CGRectMake(0, 0, kWidth, kHeight);
	static unsigned char bits[320 * 240 * 4];
	CGColorSpaceRef rgb;
	CGContextRef ctx;
	EventRef draw;
	ControlPartCode part = kControlEntireControl;
	NSDate* until;
	int shown = 0;
	const unsigned char* p = bits;

	printf("== carbon\n");
	WebInitForCarbon();
	CHECK(HIWebViewCreate(&view) == noErr && view != NULL);
	if (view == NULL)
		return;
	HIViewSetFrame(view, &frame);
	webView = HIWebViewGetWebView(view);
	[webView setFrameLoadDelegate:d];
	loadURL(webView, writePage("carbon.html", [colourPage("Carbon", "rgb(0,128,255)") UTF8String]));
	CHECK(waitForFinish(d, 1, 60));

	rgb = CGColorSpaceCreateDeviceRGB();
	ctx = CGBitmapContextCreate(bits, kWidth, kHeight, 8, kWidth * 4, rgb,
		kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
	CGColorSpaceRelease(rgb);
	until = [NSDate dateWithTimeIntervalSinceNow:20];
	while (!shown && [until timeIntervalSinceNow] > 0) {
		memset(bits, 0, sizeof(bits));
		CreateEvent(NULL, kEventClassControl, kEventControlDraw, GetCurrentEventTime(), kEventAttributeNone, &draw);
		SetEventParameter(draw, kEventParamDirectObject, typeControlRef, sizeof(view), &view);
		SetEventParameter(draw, kEventParamCGContextRef, typeCGContextRef, sizeof(ctx), &ctx);
		SetEventParameter(draw, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
		SendEventToEventTarget(draw, GetControlEventTarget(view));
		ReleaseEvent(draw);
		// BGRA in memory
		p = bits + (kHeight / 2) * kWidth * 4 + (kWidth / 2) * 4;
		shown = near(p[2], 0) && near(p[1], 128) && near(p[0], 255) && p[3] == 255;
		if (!shown)
			spin(0.1);
	}
	printf("centre pixel (BGRA): %d %d %d %d\n", p[0], p[1], p[2], p[3]);
	CHECK(shown);
	CGContextRelease(ctx);
	CFRelease(view);
	[d release];
}

int main(int argc, char** argv)
{
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	int i, all = argc < 2;

	setvbuf(stdout, NULL, _IOLBF, 0);
	[NSApplication sharedApplication];
	strcpy(gDir, "/tmp/wkr-proxy.XXXXXX");
	if (mkdtemp(gDir) == NULL) {
		perror("mkdtemp");
		return 1;
	}
	for (i = 1; i < argc; i++)
		if (strcmp(argv[i], "all") == 0)
			all = 1;
	for (i = 0; i < 8; i++) {
		static const char* names[] = { "load", "js", "policy", "timers", "input", "crash", "carbon", "script" };
		int j, want = all;
		for (j = 1; j < argc; j++)
			if (strcmp(argv[j], names[i]) == 0)
				want = 1;
		if (!want)
			continue;
		switch (i) {
		case 0: checkLoad(); break;
		case 1: checkJavaScript(); break;
		case 2: checkPolicy(); break;
		case 3: checkTimers(); break;
		case 4: checkInput(); break;
		case 5: checkCrash(); break;
		case 6: checkCarbon(); break;
		case 7: checkScript(); break;
		}
	}
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	[pool release];
	return failures;
}
