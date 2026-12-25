// Copyright (C) 2026 Lubos Dolezel
//
// The loading side of the WebKit 1 API of a 32-bit process through the WebKit runner: cookies, downloads, the open
// panel of file inputs, page icons and web archives. The pages come from an HTTP server in this process that listens
// on the loopback interface only. The same source builds natively on macOS, against the system's WebKit:
//
//   clang -w -o proxy-loading proxy-loading.m -framework WebKit -framework AppKit
//
//   proxy-loading <check>...    checks: cookies download action cancel direct panel icon archive make (or all)
//
// Prints a line per check and "PASS, 0 failures" at the end; the exit status is the number of failures.
//
// Written for manual reference counting and GCC (the ppc slice): no blocks, no literals, no properties.
#import <AppKit/AppKit.h>
#import <WebKit/WebView.h>
#import <WebKit/WebFrame.h>
#import <WebKit/WebDataSource.h>
#import <WebKit/WebResource.h>
#import <WebKit/WebArchive.h>
#import <WebKit/WebDownload.h>
#import <WebKit/WebUIDelegate.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

// Declared by Apple's WebView.h and WebPolicyDelegate.h; Darling's headers leave them out.
@interface WebView (ProxyTestAPI)
- (NSString *)stringByEvaluatingJavaScriptFromString:(NSString *)script;
- (NSImage *)mainFrameIcon;
@end

@protocol ProxyTestDecisionListener <NSObject>
- (void)use;
- (void)ignore;
- (void)download;
@end

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); failures++; } \
	else printf("ok: %s\n", #c); } while (0)

#define FILE_SIZE 300000
static char gDir[256];
static int gPort;
static volatile int gServerDown;       // every request gets a 404
static volatile int gStall = 1;        // slow.bin waits after its first part
static NSData* gIconPNG;

// --- the server ---------------------------------------------------------------------------------

static void sendAll(int s, const void* data, size_t length)
{
	const char* p = data;
	while (length > 0) {
		ssize_t n = send(s, p, length, 0);
		if (n <= 0)
			return;
		p += n;
		length -= n;
	}
}

static void respond(int s, const char* status, const char* type, const char* headers, const void* body, size_t length)
{
	char head[1024];
	int n = snprintf(head, sizeof(head), "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %lu\r\n%sConnection: close\r\n\r\n",
		status, type, (unsigned long) length, headers);
	sendAll(s, head, n);
	sendAll(s, body, length);
}

static void html(int s, const char* headers, const char* text)
{
	respond(s, "200 OK", "text/html", headers, text, strlen(text));
}

static void* serveOne(void* argument)
{
	int s = (int) (long) argument;
	char request[8192], path[256] = "", cookie[512] = "none", body[1024];
	size_t have = 0;
	char* p;
	static char file[FILE_SIZE];

	while (have < sizeof(request) - 1) {
		ssize_t n = recv(s, request + have, sizeof(request) - 1 - have, 0);
		if (n <= 0)
			break;
		have += n;
		request[have] = 0;
		if (strstr(request, "\r\n\r\n") != NULL)
			break;
	}
	request[have] = 0;
	sscanf(request, "%*s %255s", path);
	p = strcasestr(request, "\r\nCookie: ");
	if (p != NULL)
		sscanf(p + 10, "%511[^\r\n]", cookie);
	memset(file, 'd', sizeof(file));

	if (gServerDown) {
		respond(s, "404 Not Found", "text/plain", "", "", 0);
	} else if (strcmp(path, "/set-on-redirect") == 0) {
		respond(s, "302 Found", "text/plain", "Set-Cookie: hop=first; Path=/\r\nLocation: /show-cookie\r\n", "", 0);
	} else if (strcmp(path, "/show-cookie") == 0) {
		snprintf(body, sizeof(body), "<html><head><title>[%s]</title></head><body>x</body></html>", cookie);
		html(s, "", body);
	} else if (strcmp(path, "/page.html") == 0) {
		html(s, "", "<html><head><title>Page</title><link rel='icon' type='image/png' href='/icon.png'>"
			"<link rel='stylesheet' href='/style.css'></head><body>text<iframe src='/frame.html'></iframe></body></html>");
	} else if (strcmp(path, "/plain.html") == 0) {
		html(s, "", "<html><head><title>Plain</title></head><body>x</body></html>");
	} else if (strcmp(path, "/frame.html") == 0) {
		html(s, "", "<html><head><title>Frame</title></head><body>inner</body></html>");
	} else if (strcmp(path, "/style.css") == 0) {
		const char* css = "body { color: rgb(10, 20, 200); }";
		respond(s, "200 OK", "text/css", "", css, strlen(css));
	} else if (strcmp(path, "/icon.png") == 0) {
		respond(s, "200 OK", "image/png", "", [gIconPNG bytes], [gIconPNG length]);
	} else if (strcmp(path, "/file.bin") == 0) {
		respond(s, "200 OK", "application/octet-stream", "Content-Disposition: attachment; filename=\"report.bin\"\r\n",
			file, sizeof(file));
	} else if (strcmp(path, "/slow.bin") == 0) {
		const char* head = "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: 300000\r\n"
			"Connection: close\r\n\r\n";
		int i;
		sendAll(s, head, strlen(head));
		sendAll(s, file, 100000);
		for (i = 0; i < 300 && gStall; i++)
			usleep(50000);
	} else {
		respond(s, "404 Not Found", "text/plain", "", "", 0);
	}
	close(s);
	return NULL;
}

static void* serve(void* argument)
{
	int listener = (int) (long) argument;
	for (;;) {
		int s = accept(listener, NULL, NULL);
		pthread_t thread;
		if (s < 0)
			continue;
		if (pthread_create(&thread, NULL, serveOne, (void*) (long) s) == 0)
			pthread_detach(thread);
		else
			close(s);
	}
	return NULL;
}

static int startServer(void)
{
	struct sockaddr_in address;
	socklen_t length = sizeof(address);
	pthread_t thread;
	int s = socket(AF_INET, SOCK_STREAM, 0);
	memset(&address, 0, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (s < 0 || bind(s, (struct sockaddr*) &address, sizeof(address)) != 0 || listen(s, 32) != 0
		|| getsockname(s, (struct sockaddr*) &address, &length) != 0)
		return 0;
	gPort = ntohs(address.sin_port);
	return pthread_create(&thread, NULL, serve, (void*) (long) s) == 0;
}

static NSURL* serverURL(const char* path)
{
	return [NSURL URLWithString:[NSString stringWithFormat:@"http://127.0.0.1:%d/%s", gPort, path]];
}

// --- the delegate -------------------------------------------------------------------------------

@interface LoadingDelegate : NSObject
{
@public
	int finished, failed;
	NSError* failure;
	int icons;
	NSImage* icon;
	// policy
	BOOL downloadActions;
	// open panel
	int panels, multiplePanels;
	int panelAnswer;                 // 0 cancel, 1 one file, 2 two files, 3 kept for later
	id<WebOpenPanelResultListener> listener;
	// download
	NSMutableString* events;
	WebDownload* download;
	NSString* suggested;
	NSString* created;
	NSString* mime;
	unsigned long received;
	NSError* downloadError;
	BOOL cancelOnData;
}
@end

@implementation LoadingDelegate
- (id)init
{
	if ((self = [super init]))
		events = [[NSMutableString alloc] init];
	return self;
}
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
	if (frame == [sender mainFrame]) {
		failed++;
		failure = [error retain];
	}
}
- (void)webView:(WebView*)sender didReceiveIcon:(NSImage*)image forFrame:(WebFrame*)frame
{
	if (frame == [sender mainFrame]) {
		icons++;
		icon = [image retain];
	}
}
- (void)webView:(WebView*)webView decidePolicyForNavigationAction:(NSDictionary*)action request:(NSURLRequest*)request
	frame:(WebFrame*)frame decisionListener:(id<ProxyTestDecisionListener>)decision
{
	if (downloadActions && [[[request URL] path] isEqualToString:@"/file.bin"])
		[decision download];
	else
		[decision use];
}
- (void)webView:(WebView*)webView decidePolicyForMIMEType:(NSString*)type request:(NSURLRequest*)request
	frame:(WebFrame*)frame decisionListener:(id<ProxyTestDecisionListener>)decision
{
	if ([type isEqualToString:@"application/octet-stream"])
		[decision download];
	else
		[decision use];
}

- (void)answer
{
	NSString* one = [NSString stringWithFormat:@"%s/one.txt", gDir];
	NSString* two = [NSString stringWithFormat:@"%s/two.txt", gDir];
	if (panelAnswer == 0)
		[listener cancel];
	else if (panelAnswer == 2)
		[listener chooseFilenames:[NSArray arrayWithObjects:one, two, nil]];
	else
		[listener chooseFilename:one];
	[(id) listener release];
	listener = nil;
}
- (void)webView:(WebView*)sender runOpenPanelForFileButtonWithResultListener:(id<WebOpenPanelResultListener>)result
	allowMultipleFiles:(BOOL)multiple
{
	panels++;
	if (multiple)
		multiplePanels++;
	listener = [(id) result retain];
	if (panelAnswer != 3)
		[self answer];
}

- (void)note:(const char*)what
{
	if ([events length] != 0)
		[events appendString:@" "];
	[events appendString:[NSString stringWithUTF8String:what]];
}
- (void)downloadDidBegin:(NSURLDownload*)d
{
	[self note:"begin"];
	download = [(WebDownload*) d retain];
}
- (void)download:(NSURLDownload*)d didReceiveResponse:(NSURLResponse*)response
{
	[self note:"response"];
	mime = [[response MIMEType] retain];
}
- (void)download:(NSURLDownload*)d decideDestinationWithSuggestedFilename:(NSString*)name
{
	[self note:"decide"];
	suggested = [name retain];
	[d setDestination:[NSString stringWithFormat:@"%s/%@", gDir, name] allowOverwrite:NO];
}
- (void)download:(NSURLDownload*)d didCreateDestination:(NSString*)path
{
	[self note:"create"];
	created = [path retain];
}
- (void)download:(NSURLDownload*)d didReceiveDataOfLength:(NSUInteger)length
{
	if (received == 0)
		[self note:"data"];
	received += length;
	if (cancelOnData && created != nil && download != nil) {
		cancelOnData = NO;
		[self note:"cancel"];
		[d cancel];
	}
}
- (void)downloadDidFinish:(NSURLDownload*)d
{
	[self note:"finish"];
}
- (void)download:(NSURLDownload*)d didFailWithError:(NSError*)error
{
	[self note:"fail"];
	downloadError = [error retain];
}
@end

// --- helpers ------------------------------------------------------------------------------------

static void turn(void)
{
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	[[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
	[pool release];
}

static void spin(double seconds)
{
	NSDate* until = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while ([until timeIntervalSinceNow] > 0)
		turn();
}

#define WAIT(condition, seconds) do { \
	NSDate* waitUntil = [NSDate dateWithTimeIntervalSinceNow:(seconds)]; \
	while (!(condition) && [waitUntil timeIntervalSinceNow] > 0) \
		turn(); \
	} while (0)

static WebView* newWebView(LoadingDelegate* d)
{
	WebView* webView = [[WebView alloc] initWithFrame:NSMakeRect(0, 0, 320, 240) frameName:nil groupName:nil];
	[webView setFrameLoadDelegate:(id) d];
	[webView setPolicyDelegate:(id) d];
	[webView setUIDelegate:(id) d];
	[webView setDownloadDelegate:(id) d];
	return webView;
}

static void loadURL(WebView* webView, NSURL* url)
{
	[[webView mainFrame] loadRequest:[NSURLRequest requestWithURL:url]];
}

static NSString* js(WebView* webView, NSString* script)
{
	return [webView stringByEvaluatingJavaScriptFromString:script];
}

static int fileIsComplete(NSString* path)
{
	NSData* data = path != nil ? [NSData dataWithContentsOfFile:path] : nil;
	const char* p = [data bytes];
	size_t i;
	if ([data length] != FILE_SIZE)
		return 0;
	for (i = 0; i < FILE_SIZE; i++)
		if (p[i] != 'd')
			return 0;
	return 1;
}

// --- checks -------------------------------------------------------------------------------------

static int hasCookie(const char* name)
{
	NSArray* cookies = [[NSHTTPCookieStorage sharedHTTPCookieStorage] cookiesForURL:serverURL("show-cookie")];
	unsigned i;
	for (i = 0; i < [cookies count]; i++)
		if ([[[cookies objectAtIndex:i] name] isEqualToString:[NSString stringWithUTF8String:name]])
			return 1;
	return 0;
}

// A cookie that a redirect sets is sent with the request it leads to; the process's cookie storage is the page's.
static void checkCookies(void)
{
	LoadingDelegate* d = [[LoadingDelegate alloc] init];
	WebView* webView = newWebView(d);
	NSHTTPCookieStorage* storage = [NSHTTPCookieStorage sharedHTTPCookieStorage];
	NSDictionary* fields = [NSDictionary dictionaryWithObject:@"mine=second; Path=/; HttpOnly" forKey:@"Set-Cookie"];
	NSArray* cookies;
	unsigned i;

	printf("== cookies\n");
	loadURL(webView, serverURL("set-on-redirect"));
	WAIT(d->finished >= 1 || d->failed, 20);
	CHECK(d->finished == 1);
	WAIT([js(webView, @"document.title") hasPrefix:@"["], 5);
	printf("title: %s\n", [js(webView, @"document.title") UTF8String]);
	CHECK([js(webView, @"document.title") isEqualToString:@"[hop=first]"]);
	CHECK([js(webView, @"document.cookie") isEqualToString:@"hop=first"]);

	CHECK(hasCookie("hop"));

	[storage setCookies:[NSHTTPCookie cookiesWithResponseHeaderFields:fields forURL:serverURL("show-cookie")]
		forURL:serverURL("show-cookie") mainDocumentURL:nil];
	loadURL(webView, serverURL("show-cookie"));
	WAIT(d->finished >= 2 || d->failed, 20);
	printf("title: %s\n", [js(webView, @"document.title") UTF8String]);
	CHECK([js(webView, @"document.title") rangeOfString:@"mine=second"].length != 0);
	CHECK([js(webView, @"document.cookie") isEqualToString:@"hop=first"]);

	// set and deleted by script
	js(webView, @"document.cookie = 'page=third; path=/'; document.cookie = 'hop=; path=/; max-age=0'; ''");
	WAIT(!hasCookie("hop") && hasCookie("page"), 5);
	CHECK(!hasCookie("hop") && hasCookie("page") && hasCookie("mine"));
	// deleted by the process
	cookies = [storage cookiesForURL:serverURL("show-cookie")];
	for (i = 0; i < [cookies count]; i++)
		[storage deleteCookie:[cookies objectAtIndex:i]];
	loadURL(webView, serverURL("show-cookie"));
	WAIT(d->finished >= 3 || d->failed, 20);
	CHECK([js(webView, @"document.title") isEqualToString:@"[none]"]);
	[webView close];
	[webView release];
}

// The policy delegate turns a response into a download. macOS 10.14.4 passes this and the next two checks; on macOS
// 26.7.3 WebKit 1 leaves out the first two messages of such a download and loses the destination, contrary to the
// documentation of NSURLDownload's delegate.
static void checkDownload(void)
{
	LoadingDelegate* d = [[LoadingDelegate alloc] init];
	WebView* webView = newWebView(d);

	printf("== download\n");
	loadURL(webView, serverURL("file.bin"));
	WAIT([d->events hasSuffix:@"finish"] || [d->events hasSuffix:@"fail"], 20);
	WAIT(d->failed != 0, 2);
	printf("events: %s\n", [d->events UTF8String]);
	CHECK([d->events isEqualToString:@"begin response decide create data finish"]);
	CHECK([d->download isKindOfClass:[WebDownload class]]);
	CHECK([[[[d->download request] URL] path] isEqualToString:@"/file.bin"]);
	CHECK([d->mime isEqualToString:@"application/octet-stream"]);
	CHECK([d->suggested isEqualToString:@"report.bin"]);
	CHECK([[d->created lastPathComponent] isEqualToString:@"report.bin"]);
	CHECK(d->received == FILE_SIZE);
	CHECK(fileIsComplete(d->created));
	// the page's own load ends: the documented "frame load interrupted by policy change"
	CHECK(d->failed == 1 && d->finished == 0);
	CHECK([[d->failure domain] isEqualToString:@"WebKitErrorDomain"] && [d->failure code] == 102);
	[webView close];
	[webView release];
}

// The policy delegate downloads what a link leads to. The download goes on without its view.
static void checkAction(void)
{
	LoadingDelegate* d = [[LoadingDelegate alloc] init];
	WebView* webView = newWebView(d);

	printf("== action\n");
	d->downloadActions = YES;
	loadURL(webView, serverURL("plain.html"));
	WAIT(d->finished >= 1 || d->failed, 20);
	js(webView, @"location.href = '/file.bin'; ''");
	WAIT([d->events hasPrefix:@"begin"], 20);
	[webView close];
	[webView release];
	WAIT([d->events hasSuffix:@"finish"] || [d->events hasSuffix:@"fail"], 20);
	printf("events: %s\n", [d->events UTF8String]);
	CHECK([d->events isEqualToString:@"begin response decide create data finish"]);
	CHECK(fileIsComplete(d->created));
	// the name was taken by the first download, if that ran
	CHECK([[d->created lastPathComponent] hasPrefix:@"report"]);
}

static void checkCancel(void)
{
	LoadingDelegate* d = [[LoadingDelegate alloc] init];
	WebView* webView = newWebView(d);

	printf("== cancel\n");
	d->cancelOnData = YES;
	loadURL(webView, serverURL("slow.bin"));
	WAIT([d->events hasSuffix:@"cancel"], 20);
	spin(1);
	printf("events: %s\n", [d->events UTF8String]);
	CHECK([d->events hasSuffix:@"cancel"]);
	CHECK(d->created != nil && access([d->created fileSystemRepresentation], F_OK) != 0);
	[webView close];
	[webView release];
}

// A WebDownload can be made without a view.
static void checkDirect(void)
{
	LoadingDelegate* d = [[LoadingDelegate alloc] init];
	WebDownload* download;

	printf("== direct\n");
	download = [[WebDownload alloc] initWithRequest:[NSURLRequest requestWithURL:serverURL("file.bin")] delegate:(id) d];
	CHECK(download != nil);
	WAIT([d->events hasSuffix:@"finish"] || [d->events hasSuffix:@"fail"], 20);
	printf("events: %s\n", [d->events UTF8String]);
	CHECK([d->events isEqualToString:@"begin response decide create data finish"]);
	CHECK(d->download == download);
	CHECK(fileIsComplete(d->created));
	[download release];
}

static void checkPanel(void)
{
	LoadingDelegate* d = [[LoadingDelegate alloc] init];
	WebView* webView = newWebView(d);
	NSWindow* window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 320, 240) styleMask:NSTitledWindowMask
		backing:NSBackingStoreBuffered defer:NO];
	NSString* names = @"var n = [], f = document.getElementById('f').files; for (var i = 0; i < f.length; i++) n.push(f[i].name);"
		"n.join(',')";
	NSString* path;

	printf("== panel\n");
	path = [NSString stringWithFormat:@"%s/one.txt", gDir];
	[[@"first" dataUsingEncoding:NSUTF8StringEncoding] writeToFile:path atomically:NO];
	path = [NSString stringWithFormat:@"%s/two.txt", gDir];
	[[@"second" dataUsingEncoding:NSUTF8StringEncoding] writeToFile:path atomically:NO];
	[window setContentView:webView];
	[window makeKeyAndOrderFront:nil];
	[[webView mainFrame] loadHTMLString:@"<html><body><input type='file' id='f'></body></html>" baseURL:serverURL("")];
	WAIT(d->finished >= 1 || d->failed, 20);

	d->panelAnswer = 1;
	js(webView, @"document.getElementById('f').click(); ''");
	WAIT([js(webView, names) length] != 0, 10);
	CHECK(d->panels == 1 && d->multiplePanels == 0);
	CHECK([js(webView, names) isEqualToString:@"one.txt"]);

	// cancelled: the choice stays
	d->panelAnswer = 0;
	js(webView, @"document.getElementById('f').click(); ''");
	WAIT(d->panels == 2, 10);
	spin(0.3);
	CHECK(d->panels == 2);
	CHECK([js(webView, names) isEqualToString:@"one.txt"]);

	// several files, answered later
	d->panelAnswer = 3;
	js(webView, @"document.getElementById('f').multiple = true; document.getElementById('f').click(); ''");
	WAIT(d->panels == 3, 10);
	CHECK(d->multiplePanels == 1);
	spin(0.3);
	CHECK([js(webView, names) isEqualToString:@"one.txt"]);
	d->panelAnswer = 2;
	[d answer];
	WAIT([js(webView, names) isEqualToString:@"one.txt,two.txt"], 10);
	CHECK([js(webView, names) isEqualToString:@"one.txt,two.txt"]);
	[window close];
	[webView close];
	[webView release];
}

static void checkIcon(void)
{
	LoadingDelegate* d = [[LoadingDelegate alloc] init];
	WebView* webView = newWebView(d);
	NSImage* first;

	printf("== icon\n");
	first = [webView mainFrameIcon];
	CHECK(first != nil && [first size].width == 16);
	loadURL(webView, serverURL("page.html"));
	WAIT(d->icons != 0, 20);
	CHECK(d->icons == 1);
	CHECK(d->icon != nil && [webView mainFrameIcon] == d->icon);
	CHECK([d->icon size].width == 16 && [d->icon size].height == 16);
	// a page without an icon does not change it (observed on macOS 10.14.4 and 26.7.3)
	loadURL(webView, serverURL("plain.html"));
	WAIT(d->finished >= 2, 20);
	spin(0.3);
	CHECK([webView mainFrameIcon] == d->icon);
	CHECK(d->icons == 1);
	[webView close];
	[webView release];
}

static void checkArchive(void)
{
	LoadingDelegate* d = [[LoadingDelegate alloc] init];
	LoadingDelegate* d2 = [[LoadingDelegate alloc] init];
	WebView* webView = newWebView(d);
	WebView* other;
	WebArchive *archive, *copy;
	WebDataSource* source;
	NSData* data;
	NSString* colour = @"getComputedStyle(document.body).color";

	printf("== archive\n");
	loadURL(webView, serverURL("page.html"));
	WAIT(d->finished >= 1 || d->failed, 20);
	source = [[webView mainFrame] dataSource];
	CHECK([[source subresources] count] >= 1);
	CHECK([[[source subresourceForURL:serverURL("style.css")] MIMEType] isEqualToString:@"text/css"]);
	CHECK([source subresourceForURL:serverURL("absent")] == nil);

	archive = [source webArchive];
	CHECK(archive != nil);
	CHECK([[[archive mainResource] URL] isEqual:serverURL("page.html")]);
	CHECK([[[archive mainResource] MIMEType] isEqualToString:@"text/html"]);
	CHECK([[archive subresources] count] >= 1);
	CHECK([[archive subframeArchives] count] == 1);
	CHECK([[[[[archive subframeArchives] lastObject] mainResource] URL] isEqual:serverURL("frame.html")]);
	data = [archive data];
	CHECK([data length] > 8 && memcmp([data bytes], "bplist00", 8) == 0);
	copy = [[WebArchive alloc] initWithData:data];
	CHECK([[[copy mainResource] data] isEqual:[[archive mainResource] data]]);
	CHECK([[copy subresources] count] == [[archive subresources] count]);
	CHECK([[copy subframeArchives] count] == 1);
	CHECK([[WebArchive alloc] initWithData:[@"not an archive" dataUsingEncoding:NSUTF8StringEncoding]] == nil);

	// the archive has all the page needs
	gServerDown = 1;
	other = newWebView(d2);
	[[other mainFrame] loadArchive:copy];
	WAIT([js(other, @"frames.length ? frames[0].document.title : ''") isEqualToString:@"Frame"], 20);
	CHECK(d2->failed == 0);
	CHECK([js(other, @"document.title") isEqualToString:@"Page"]);
	CHECK([js(other, colour) isEqualToString:@"rgb(10, 20, 200)"]);
	CHECK([js(other, @"frames[0].document.title") isEqualToString:@"Frame"]);
	CHECK([[[other mainFrame] childFrames] count] == 1);
	gServerDown = 0;
	[copy release];
	[webView close];
	[webView release];
	[other close];
	[other release];
}

// An archive put together from resources.
static void checkMake(void)
{
	LoadingDelegate* d = [[LoadingDelegate alloc] init];
	WebView* webView = newWebView(d);
	NSData* page = [@"<html><head><title>Made</title><link rel='stylesheet' href='s.css'></head><body>x</body></html>"
		dataUsingEncoding:NSUTF8StringEncoding];
	NSData* css = [@"body { color: rgb(1, 2, 3); }" dataUsingEncoding:NSUTF8StringEncoding];
	WebResource* main = [[WebResource alloc] initWithData:page URL:[NSURL URLWithString:@"http://made.invalid/a.html"]
		MIMEType:@"text/html" textEncodingName:@"UTF-8" frameName:nil];
	WebResource* sheet = [[WebResource alloc] initWithData:css URL:[NSURL URLWithString:@"http://made.invalid/s.css"]
		MIMEType:@"text/css" textEncodingName:@"UTF-8" frameName:nil];
	WebArchive *archive, *decoded;

	printf("== make\n");
	CHECK([[WebArchive alloc] initWithMainResource:nil subresources:nil subframeArchives:nil] == nil);
	CHECK([[WebArchive alloc] initWithMainResource:main subresources:[NSArray arrayWithObject:@"x"] subframeArchives:nil] == nil);
	CHECK([[WebArchive alloc] initWithMainResource:main subresources:nil subframeArchives:[NSArray arrayWithObject:sheet]] == nil);
	archive = [[WebArchive alloc] initWithMainResource:main subresources:nil subframeArchives:nil];
	CHECK(archive != nil && [archive subresources] == nil);
	[archive release];
	archive = [[WebArchive alloc] initWithMainResource:main subresources:[NSArray arrayWithObject:sheet] subframeArchives:nil];
	CHECK([archive mainResource] == main);
	CHECK([[archive subresources] count] == 1);
	CHECK([[archive copy] autorelease] == archive);
	decoded = [NSKeyedUnarchiver unarchiveObjectWithData:[NSKeyedArchiver archivedDataWithRootObject:archive]];
	CHECK([[[decoded mainResource] data] isEqual:page]);
	CHECK([[[[decoded subresources] lastObject] data] isEqual:css]);
	[[webView mainFrame] loadArchive:archive];
	WAIT(d->finished >= 1 || d->failed, 20);
	CHECK([js(webView, @"document.title") isEqualToString:@"Made"]);
	CHECK([js(webView, @"document.URL") isEqualToString:@"http://made.invalid/a.html"]);
	CHECK([js(webView, @"getComputedStyle(document.body).color") isEqualToString:@"rgb(1, 2, 3)"]);
	[webView close];
	[webView release];
}

int main(int argc, char** argv)
{
	static const struct {
		const char* name;
		void (*run)(void);
	} checks[] = {
		{ "cookies", checkCookies }, { "download", checkDownload }, { "action", checkAction }, { "cancel", checkCancel },
		{ "direct", checkDirect }, { "panel", checkPanel }, { "icon", checkIcon }, { "archive", checkArchive }, { "make", checkMake },
	};
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	NSBitmapImageRep* rep;
	int i, j, all = argc < 2;

	setvbuf(stdout, NULL, _IOLBF, 0);
	signal(SIGPIPE, SIG_IGN);
	[NSApplication sharedApplication];
	strcpy(gDir, "/tmp/wkr-loading.XXXXXX");
	if (mkdtemp(gDir) == NULL || !startServer()) {
		perror("setup");
		return 1;
	}
	rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:16 pixelsHigh:16 bitsPerSample:8
		samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
	memset([rep bitmapData], 0xFF, [rep bytesPerRow] * 16);
	gIconPNG = [[rep representationUsingType:NSPNGFileType properties:[NSDictionary dictionary]] retain];

	for (i = 1; i < argc; i++)
		if (strcmp(argv[i], "all") == 0)
			all = 1;
	for (i = 0; i < (int) (sizeof(checks) / sizeof(checks[0])); i++) {
		int want = all;
		for (j = 1; j < argc; j++)
			if (strcmp(argv[j], checks[i].name) == 0)
				want = 1;
		if (want)
			checks[i].run();
	}
	gStall = 0;
	[[NSFileManager defaultManager] removeFileAtPath:[NSString stringWithUTF8String:gDir] handler:nil];
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	[pool release];
	return failures;
}
