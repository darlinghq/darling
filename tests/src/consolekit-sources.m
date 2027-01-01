// ConsoleKit calls Console makes while it builds its sources list and filter bar: message type
// names, filters, the shared file system, the device manager and directory observers.
// Build against Foundation, AppKit and ConsoleKit (pass -DDARLING for Darling-only guesses).
#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

@interface CSKMessage : NSObject
+ (NSString *)localizedMessageTypeNameForType:(NSInteger)type;
@end

@interface CSKFilter : NSObject
@property (readonly) NSInteger type;
@property (readonly, copy) id value;
- (instancetype)initWithType:(NSInteger)type value:(id)value;
@end

@interface CSKFileSystem : NSObject
+ (instancetype)sharedInstance;
- (void)asyncDeepFetchFilesAtURL:(NSURL *)url target:(id)target completionHandler:(void (^)(id target, NSArray<NSURL *> *files))completionHandler;
@end

@interface CSKDevice : NSObject
@property NSInteger state;
+ (instancetype)hostDevice;
- (BOOL)isEqualToDevice:(CSKDevice *)device;
@end

@interface CSKStreamDeviceSource : NSObject
@property (readonly, strong) CSKDevice *device;
@property (readonly) pid_t PID;
- (instancetype)initWithDevice:(CSKDevice *)device PID:(pid_t)pid;
- (NSArray *)loadMessagesWithLimit:(NSUInteger)limit error:(NSError **)error;
@end

@interface CSKDeviceManager : NSObject
@property (assign) id delegate;
@property (readonly, copy) NSArray *allDevices;
@end

@interface CSKDirectoryObserver : NSObject
@property (strong) dispatch_queue_t eventQueue;
@property (strong) id representedObject;
- (instancetype)initWithURLs:(NSArray *)urls eventHandler:(void (^)(CSKDirectoryObserver *, NSArray *, BOOL))handler;
- (void)start;
@end

@interface NSImage (CSKSidebarIcons)
+ (NSImage *)csk_sidebarGenericFolderIcon;
+ (NSImage *)csk_sidebarGenericFileIcon;
+ (NSImage *)csk_sidebarCrashReportIcon;
+ (NSImage *)csk_sidebarSpinReportIcon;
+ (NSImage *)csk_sidebarLogReportIcon;
+ (NSImage *)csk_sidebarMiscReportIcon;
+ (NSImage *)csk_sidebarMacAnalyticsReportIcon;
@end

static int failures;
#define CHECK(cond, ...) do { int ok_ = (cond); printf("%s: ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); failures += !ok_; } while (0)

static BOOL raises(void (^block)(void))
{
	@try {
		block();
	} @catch (NSException *e) {
		return YES;
	}
	return NO;
}

#ifdef DARLING
// Pixels clearly darker than the white they are drawn on, with the image drawn at its own size.
static NSInteger inkPixels(NSImage *image)
{
	NSInteger width = image.size.width, height = image.size.height, ink = 0;
	NSBitmapImageRep *bitmap = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:width pixelsHigh:height
		bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
	[NSGraphicsContext saveGraphicsState];
	[NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap]];
	[[NSColor whiteColor] set];
	NSRectFill(NSMakeRect(0, 0, width, height));
	[image drawInRect:NSMakeRect(0, 0, width, height) fromRect:NSZeroRect operation:NSCompositeSourceOver fraction:1.0];
	[NSGraphicsContext restoreGraphicsState];
	for (NSInteger y = 0; y < height; y++)
		for (NSInteger x = 0; x < width; x++)
			ink += [[bitmap colorAtX:x y:y] redComponent] < 0.7;
	return ink;
}
#endif

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		// Console's filter bar asks for types 4 and 5, then makes type-7 filters from the names.
		NSString *error = [CSKMessage localizedMessageTypeNameForType:4];
		NSString *fault = [CSKMessage localizedMessageTypeNameForType:5];
		CHECK([error isEqual:@"error"] && [fault isEqual:@"fault"], "message type names");
		CHECK([[CSKMessage localizedMessageTypeNameForType:2] isEqual:@"info"] &&
			[[CSKMessage localizedMessageTypeNameForType:3] isEqual:@"debug"], "info and debug type names");
		for (NSInteger other = -1; other <= 9; other++) {
			if (other >= 2 && other <= 5)
				continue;
			CHECK([[CSKMessage localizedMessageTypeNameForType:other] isEqual:@"default"], "other message types are named default");
		}
		CSKFilter *filter = [[CSKFilter alloc] initWithType:7 value:error];
		CHECK(filter.type == 7 && [filter.value isEqual:@"error"], "filter keeps its type and value");

		CSKFileSystem *fs = [CSKFileSystem sharedInstance];
		CHECK(fs != nil && fs == [CSKFileSystem sharedInstance], "shared file system");

		NSObject *delegate = [NSObject new];
		CSKDeviceManager *devices = [CSKDeviceManager new];
		devices.delegate = delegate;
		CHECK(devices.delegate == delegate, "device manager delegate");
		CHECK([devices.allDevices isEqual:@[[CSKDevice hostDevice]]], "the host is the only device");
		CHECK([[devices.allDevices firstObject] isEqualToDevice:[CSKDevice hostDevice]] && ![[CSKDevice hostDevice] isEqualToDevice:nil],
			"device equality");
		CSKDevice *host = [CSKDevice hostDevice];
		SEL stateSel = @selector(state);
		SEL setStateSel = @selector(setState:);
		CHECK([host respondsToSelector:stateSel], "CSKDevice responds to state");
		CHECK([host respondsToSelector:setStateSel], "CSKDevice responds to setState:");
		Class devCls = [CSKDevice class];
		CHECK(![NSObject instancesRespondToSelector:stateSel], "NSObject does not implement state");
		CHECK(![NSObject instancesRespondToSelector:setStateSel], "NSObject does not implement setState:");
		Method stateMethod = class_getInstanceMethod(devCls, stateSel);
		Method setStateMethod = class_getInstanceMethod(devCls, setStateSel);
		CHECK(stateMethod != NULL, "CSKDevice implements -state");
		CHECK(setStateMethod != NULL, "CSKDevice implements -setState:");
		if (stateMethod != NULL) {
			Dl_info impInfo = {0};
			int impOk = dladdr((const void *)method_getImplementation(stateMethod), &impInfo) != 0;
			CHECK(impOk && impInfo.dli_fname != NULL && strstr(impInfo.dli_fname, "ConsoleKit.framework") != NULL,
				"CSKDevice -state resides in ConsoleKit.framework");
#ifdef DARLING
			// Unmeasured on macOS: type encoding and default/round-trip state values.
			char retType[16] = {0};
			method_getReturnType(stateMethod, retType, sizeof(retType));
			CHECK(strcmp(retType, @encode(NSInteger)) == 0 && method_getNumberOfArguments(stateMethod) == 2,
				"CSKDevice -state signature is NSInteger(self, _cmd)");
#endif
		}
		if (setStateMethod != NULL) {
			Dl_info setInfo = {0};
			int setOk = dladdr((const void *)method_getImplementation(setStateMethod), &setInfo) != 0;
			CHECK(setOk && setInfo.dli_fname != NULL && strstr(setInfo.dli_fname, "ConsoleKit.framework") != NULL,
				"CSKDevice -setState: resides in ConsoleKit.framework");
#ifdef DARLING
			char sRet[16] = {0}, sArg[16] = {0};
			method_getReturnType(setStateMethod, sRet, sizeof(sRet));
			method_getArgumentType(setStateMethod, 2, sArg, sizeof(sArg));
			CHECK(strcmp(sRet, @encode(void)) == 0 && method_getNumberOfArguments(setStateMethod) == 3 && strcmp(sArg, @encode(NSInteger)) == 0,
				"CSKDevice -setState: signature is void(self, _cmd, NSInteger)");
#endif
		}
#ifdef DARLING
		if ([host respondsToSelector:stateSel] && [host respondsToSelector:setStateSel]) {
			NSInteger savedState = host.state;
			CHECK(savedState == 0, "CSKDevice hostDevice state defaults to 0");
			CSKDevice *other = [[CSKDevice alloc] init];
			CHECK(other != nil && other.state == 0, "fresh CSKDevice state defaults to 0");
			host.state = 2;
			CHECK(host.state == 2, "CSKDevice hostDevice state round-trips");
			CHECK(other.state == 0, "CSKDevice state is per-instance");
			other.state = -1;
			CHECK(other.state == -1 && host.state == 2, "CSKDevice state supports negative values independently");
			host.state = savedState;
		}
#endif

		NSString *dir = [NSHomeDirectory() stringByAppendingPathComponent:
			[NSString stringWithFormat:@"Library/Logs/consolekit-sources-%d", getpid()]];
		[[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:NULL];
		NSArray *urls = @[[NSURL fileURLWithPath:dir], [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"missing"]]];

		dispatch_semaphore_t fired = dispatch_semaphore_create(0);
		__block CSKDirectoryObserver *seenObserver;
		__block NSArray *seenPaths;
		__block BOOL seenFlag = YES;
		CSKDirectoryObserver *observer = [[CSKDirectoryObserver alloc] initWithURLs:urls
			eventHandler:^(CSKDirectoryObserver *o, NSArray *paths, BOOL flag) {
				seenObserver = o;
				seenPaths = [paths copy];
				seenFlag = flag;
				dispatch_semaphore_signal(fired);
			}];
		CHECK(raises(^{ [observer start]; }), "start without an event queue raises");
		observer.eventQueue = dispatch_queue_create("consolekit-sources", DISPATCH_QUEUE_SERIAL);
		observer.representedObject = delegate;
		CHECK(observer.representedObject == delegate, "represented object kept");
		[observer start];
		BOOL wrote = [@"x" writeToFile:[dir stringByAppendingPathComponent:@"new.log"] atomically:NO encoding:NSUTF8StringEncoding error:NULL];
		CHECK(wrote, "wrote a file into %s", dir.fileSystemRepresentation);
		long timedOut = dispatch_semaphore_wait(fired, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
		CHECK(!timedOut && seenObserver == observer && [seenPaths isEqual:@[dir]] && !seenFlag,
			"adding a file reports the directory (%s)", seenPaths ? [[seenPaths description] UTF8String] : "no event");

		SEL fetchSel = @selector(asyncDeepFetchFilesAtURL:target:completionHandler:);
		CHECK([fs respondsToSelector:fetchSel], "CSKFileSystem responds to asyncDeepFetchFilesAtURL:target:completionHandler:");
		Method fetchMethod = class_getInstanceMethod([CSKFileSystem class], fetchSel);
		CHECK(fetchMethod != NULL, "CSKFileSystem implements asyncDeepFetchFilesAtURL:target:completionHandler:");
		if (fetchMethod != NULL) {
			Dl_info fetchInfo = {0};
			int fetchImpOk = dladdr((const void *)method_getImplementation(fetchMethod), &fetchInfo) != 0;
			CHECK(fetchImpOk && fetchInfo.dli_fname != NULL && strstr(fetchInfo.dli_fname, "ConsoleKit.framework") != NULL,
				"CSKFileSystem asyncDeepFetchFilesAtURL: resides in ConsoleKit.framework");
			CHECK(method_getNumberOfArguments(fetchMethod) == 5,
				"CSKFileSystem asyncDeepFetchFilesAtURL: takes 3 explicit arguments");
		}

#ifdef DARLING
		// Unmeasured on macOS: target passthrough and file-enumeration semantics.
		// __unsafe_unretained on files + the gotTarget check prevent ARC from retaining
		// uninitialized register arg 2 when run against an older 1-arg implementation.
		dispatch_semaphore_t fetchDone = dispatch_semaphore_create(0);
		NSObject *fetchTarget = [NSObject new];
		__block id fetchedTarget = nil;
		__block NSArray *fetched = nil;
		NSString *subDir = [dir stringByAppendingPathComponent:@"sub"];
		BOOL subOK = [[NSFileManager defaultManager] createDirectoryAtPath:subDir withIntermediateDirectories:YES attributes:nil error:NULL];
		NSString *nestedPath = [subDir stringByAppendingPathComponent:@"nested.log"];
		BOOL nestedOK = [@"y" writeToFile:nestedPath atomically:NO encoding:NSUTF8StringEncoding error:NULL];
		CHECK(subOK && nestedOK, "created nested log file");
		[fs asyncDeepFetchFilesAtURL:[NSURL fileURLWithPath:dir] target:fetchTarget completionHandler:^(id gotTarget, __unsafe_unretained NSArray *files) {
			fetchedTarget = gotTarget;
			if (gotTarget == fetchTarget)
				fetched = [files copy];
			dispatch_semaphore_signal(fetchDone);
		}];
		long fetchTimedOut = dispatch_semaphore_wait(fetchDone, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
		BOOL fetchOK = NO;
		if (!fetchTimedOut && fetchedTarget == fetchTarget && fetched.count == 2) {
			BOOL allURLs = YES;
			for (id item in fetched)
				allURLs = allURLs && [item isKindOfClass:[NSURL class]];
			fetchOK = allURLs;
		}
		CHECK(fetchOK, "asyncDeepFetchFilesAtURL passes target and finds 2 nested NSURLs (timedOut=%ld targetMatch=%d count=%lu)",
			fetchTimedOut, !fetchTimedOut && fetchedTarget == fetchTarget, !fetchTimedOut ? (unsigned long)fetched.count : 0UL);

		dispatch_semaphore_t fileDone = dispatch_semaphore_create(0);
		NSObject *fileTarget = [NSObject new];
		__block id fileFetchedTarget = nil;
		__block NSArray *fileFetched = nil;
		[fs asyncDeepFetchFilesAtURL:[NSURL fileURLWithPath:nestedPath] target:fileTarget completionHandler:^(id gotTarget, __unsafe_unretained NSArray *files) {
			fileFetchedTarget = gotTarget;
			if (gotTarget == fileTarget)
				fileFetched = [files copy];
			dispatch_semaphore_signal(fileDone);
		}];
		long fileTimedOut = dispatch_semaphore_wait(fileDone, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
		CHECK(!fileTimedOut && fileFetchedTarget == fileTarget && fileFetched.count == 1 && [fileFetched.firstObject isKindOfClass:[NSURL class]],
			"asyncDeepFetchFilesAtURL on single file passes target and returns it");

		dispatch_semaphore_t missDone = dispatch_semaphore_create(0);
		NSObject *missTarget = [NSObject new];
		__block id missFetchedTarget = nil;
		__block NSArray *missFetched = nil;
		NSURL *missingURL = [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"missing"]];
		[fs asyncDeepFetchFilesAtURL:missingURL target:missTarget completionHandler:^(id gotTarget, __unsafe_unretained NSArray *files) {
			missFetchedTarget = gotTarget;
			if (gotTarget == missTarget)
				missFetched = [files copy];
			dispatch_semaphore_signal(missDone);
		}];
		long missTimedOut = dispatch_semaphore_wait(missDone, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
		CHECK(!missTimedOut && missFetchedTarget == missTarget && missFetched != nil && missFetched.count == 0,
			"asyncDeepFetchFilesAtURL(missing) passes target and returns empty array");

		dispatch_semaphore_t nilDone = dispatch_semaphore_create(0);
		__block id nilFetchedTarget = fetchTarget;
		__block NSArray *nilFetched = nil;
		[fs asyncDeepFetchFilesAtURL:nil target:nil completionHandler:^(id gotTarget, __unsafe_unretained NSArray *files) {
			nilFetchedTarget = gotTarget;
			if (gotTarget == nil)
				nilFetched = [files copy];
			dispatch_semaphore_signal(nilDone);
		}];
		long nilTimedOut = dispatch_semaphore_wait(nilDone, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
		CHECK(!nilTimedOut && nilFetchedTarget == nil && nilFetched != nil && nilFetched.count == 0,
			"asyncDeepFetchFilesAtURL(nil) passes nil target and returns empty array");

		[fs asyncDeepFetchFilesAtURL:nil target:nil completionHandler:nil];
		CHECK(1, "asyncDeepFetchFilesAtURL with nil handler is a safe no-op");

		if (!fetchTimedOut && !fileTimedOut && !missTimedOut && !nilTimedOut)
			[[NSFileManager defaultManager] removeItemAtPath:dir error:NULL];
#else
		[[NSFileManager defaultManager] removeItemAtPath:dir error:NULL];
#endif
		SEL devSrcSel = @selector(initWithDevice:PID:);
		Class devSrcCls = [CSKStreamDeviceSource class];
		CHECK([CSKStreamDeviceSource instancesRespondToSelector:devSrcSel],
			"CSKStreamDeviceSource responds to initWithDevice:PID:");
		CHECK(![NSObject instancesRespondToSelector:devSrcSel],
			"NSObject does not implement initWithDevice:PID:");
		Method devSrcMethod = class_getInstanceMethod(devSrcCls, devSrcSel);
		CHECK(devSrcMethod != NULL, "CSKStreamDeviceSource implements -initWithDevice:PID:");
		if (devSrcMethod != NULL) {
			Dl_info devSrcInfo = {0};
			int devSrcImpOk = dladdr((const void *)method_getImplementation(devSrcMethod), &devSrcInfo) != 0;
			CHECK(devSrcImpOk && devSrcInfo.dli_fname != NULL && strstr(devSrcInfo.dli_fname, "ConsoleKit.framework") != NULL,
				"CSKStreamDeviceSource -initWithDevice:PID: resides in ConsoleKit.framework");
			CHECK(method_getNumberOfArguments(devSrcMethod) == 4,
				"CSKStreamDeviceSource -initWithDevice:PID: takes 2 explicit arguments");
		}
#ifdef DARLING
		// Unmeasured on macOS: property storage and empty-stream load behavior.
		if ([CSKStreamDeviceSource instancesRespondToSelector:devSrcSel]) {
			CSKStreamDeviceSource *devSrc = [[CSKStreamDeviceSource alloc] initWithDevice:host PID:42];
			CHECK(devSrc != nil && devSrc.device == host && devSrc.PID == 42,
				"CSKStreamDeviceSource stores device and PID");
			CSKStreamDeviceSource *nilDevSrc = [[CSKStreamDeviceSource alloc] initWithDevice:nil PID:-1];
			CHECK(nilDevSrc != nil && nilDevSrc.device == nil && nilDevSrc.PID == -1,
				"CSKStreamDeviceSource handles nil device and negative PID");
			NSError *devErr = [NSError errorWithDomain:@"test" code:1 userInfo:nil];
			NSArray *devMsgs = [devSrc loadMessagesWithLimit:10 error:&devErr];
			CHECK(devMsgs != nil && devMsgs.count == 0 && devErr == nil,
				"CSKStreamDeviceSource loadMessagesWithLimit:error: returns empty array and clears error");
			NSArray *devMsgsNullErr = [devSrc loadMessagesWithLimit:0 error:NULL];
			CHECK(devMsgsNullErr != nil && devMsgsNullErr.count == 0,
				"CSKStreamDeviceSource loadMessagesWithLimit:0 error:NULL returns empty array");
		}
#endif
#ifdef DARLING
		// Unmeasured on macOS: these pictures and their size are Darling's own choice.
		NSArray *iconNames = @[ @"GenericFolder", @"GenericFile", @"CrashReport", @"SpinReport", @"LogReport",
			@"MiscReport", @"MacAnalyticsReport" ];
		for (NSString *name in iconNames) {
			SEL sel = NSSelectorFromString([NSString stringWithFormat:@"csk_sidebar%@Icon", name]);
			NSImage *icon = [NSImage respondsToSelector:sel] ? [NSImage performSelector:sel] : nil;
			CHECK(icon != nil && icon.isTemplate && NSEqualSizes(icon.size, NSMakeSize(16, 16)),
				"%s sidebar icon is a 16x16 template image", name.UTF8String);
			NSInteger ink = icon != nil ? inkPixels(icon) : 0;
			CHECK(ink >= 16, "%s sidebar icon draws visible ink (%ld pixels)", name.UTF8String, (long)ink);
		}
#endif
		printf("failures=%d\n", failures);
		return failures != 0;
	}
}
