// ConsoleKit stream view, driven with the calls Console makes when it opens an ASL file.
// Build against Foundation, AppKit and the private ConsoleKit framework (pass -DDARLING for Darling-only guesses); run inside a Darling guest.
#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <asl.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

@interface CSKStreamASLSource : NSObject
- (instancetype)initWithFileURL:(NSURL *)url;
@end

@interface CSKTableColumnLayout : NSObject
@end

@interface CSKASLTableColumnLayout : CSKTableColumnLayout
@end

@interface CSKStreamViewController : NSViewController
@property (copy) NSString *messagesColumnLayoutAutosaveName;
@property (copy) NSString *activitiesColumnLayoutAutosaveName;
@property (strong) NSFont *defaultFont;
@property (weak) id delegate;
@property BOOL wantsNowMode;
@property BOOL showsActivities;
@property BOOL showsDetailsPane;
@property BOOL showsStatusView;
@property (readonly, copy) NSArray *currentFilters;
@property (readonly, copy) NSError *loadError;
- (instancetype)initWithStreamSource:(id)source capacity:(NSUInteger)capacity;
- (void)updateMessagesColumnLayoutWithoutInvalidateAndSave:(CSKTableColumnLayout *)layout;
- (void)reload;
- (void)pauseStreaming;
@end

static int failures;
#define CHECK(cond, ...) do { int ok_ = (cond); printf("%s: ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); failures += !ok_; } while (0)

static NSTableView *findTable(NSView *view)
{
	if ([view isKindOfClass:[NSTableView class]])
		return (NSTableView *)view;
	for (NSView *subview in view.subviews) {
		NSTableView *table = findTable(subview);
		if (table)
			return table;
	}
	return nil;
}

static CSKStreamViewController *openStream(NSString *path, NSUInteger capacity)
{
	// Console's sequence for an ASL document window.
	CSKStreamViewController *controller = [[CSKStreamViewController alloc]
		initWithStreamSource:[[CSKStreamASLSource alloc] initWithFileURL:[NSURL fileURLWithPath:path]] capacity:capacity];
	controller.messagesColumnLayoutAutosaveName = @"Console-ASLView-Messages";
	[controller updateMessagesColumnLayoutWithoutInvalidateAndSave:[CSKASLTableColumnLayout new]];
	controller.wantsNowMode = YES;
	controller.showsActivities = NO;
	controller.showsDetailsPane = NO;
	[controller reload];
	return controller;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		[NSApplication sharedApplication];
		NSString *dir = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSUUID UUID].UUIDString];
		mkdir(dir.fileSystemRepresentation, 0755);
		NSString *path = [dir stringByAppendingPathComponent:@"stream.asl"];
		asl_object_t store = asl_open_path(path.fileSystemRepresentation, ASL_OPT_OPEN_WRITE | ASL_OPT_CREATE_STORE);
		for (int i = 0; i < 4; i++) {
			asl_object_t msg = asl_new(ASL_TYPE_MSG);
			asl_set(msg, ASL_KEY_TIME, [NSString stringWithFormat:@"%d", 1700000000 + i].UTF8String);
			asl_set(msg, ASL_KEY_SENDER, "streamer");
			asl_set(msg, ASL_KEY_PID, "77");
			asl_set(msg, "Subsystem", "org.darlinghq.stream");
			asl_set(msg, ASL_KEY_MSG, [NSString stringWithFormat:@"line %d", i].UTF8String);
			asl_append(store, msg);
			asl_release(msg);
		}
		asl_release(store);

		CSKStreamViewController *controller = openStream(path, 100000);
		CHECK(controller.currentFilters != nil && controller.currentFilters.count == 0, "a new stream has no filters");
		CHECK(!controller.showsDetailsPane && controller.wantsNowMode && !controller.showsActivities, "display flags keep their values");
		CHECK([controller.messagesColumnLayoutAutosaveName isEqualToString:@"Console-ASLView-Messages"], "autosave name is kept");

		NSTableView *table = findTable(controller.view);
		CHECK(table != nil, "stream view contains a table");
		CHECK(table.numberOfColumns == 6, "ASL layout shows time, process, PID, subsystem, category and message (%ld)", (long)table.numberOfColumns);
		CHECK(table.numberOfRows == 4 && controller.loadError == nil, "every message is a row (%ld)", (long)table.numberOfRows);
		NSTableColumn *messageColumn = [table tableColumnWithIdentifier:@"composedMessage"];
		NSTableColumn *senderColumn = [table tableColumnWithIdentifier:@"sender"];
		CHECK([[table.dataSource tableView:table objectValueForTableColumn:messageColumn row:3] isEqual:@"line 3"]
			&& [[table.dataSource tableView:table objectValueForTableColumn:senderColumn row:0] isEqual:@"streamer"]
			&& [[table.dataSource tableView:table objectValueForTableColumn:[table tableColumnWithIdentifier:@"subsystem"] row:1] isEqual:@"org.darlinghq.stream"],
			"cells show the message fields");

		CSKStreamViewController *small = openStream(path, 2);
		NSTableView *smallTable = findTable(small.view);
		CHECK(smallTable.numberOfRows == 2
			&& [[smallTable.dataSource tableView:smallTable objectValueForTableColumn:[smallTable tableColumnWithIdentifier:@"composedMessage"] row:0] isEqual:@"line 2"],
			"capacity keeps the newest messages");

		CSKStreamViewController *missing = openStream([dir stringByAppendingPathComponent:@"missing.asl"], 10);
		CHECK(findTable(missing.view).numberOfRows == 0 && missing.loadError != nil, "an unreadable file shows no rows and keeps the error");

		SEL pauseSel = @selector(pauseStreaming);
		CHECK([controller respondsToSelector:pauseSel], "CSKStreamViewController responds to pauseStreaming");
		CHECK(![NSObject instancesRespondToSelector:pauseSel], "NSObject does not implement pauseStreaming");
		Method pauseMethod = class_getInstanceMethod([CSKStreamViewController class], pauseSel);
		CHECK(pauseMethod != NULL, "CSKStreamViewController implements -pauseStreaming");
		if (pauseMethod != NULL) {
			Dl_info pauseInfo = {0};
			int pauseImpOk = dladdr((const void *)method_getImplementation(pauseMethod), &pauseInfo) != 0;
			CHECK(pauseImpOk && pauseInfo.dli_fname != NULL && strstr(pauseInfo.dli_fname, "ConsoleKit.framework") != NULL,
				"CSKStreamViewController -pauseStreaming resides in ConsoleKit.framework");
			CHECK(method_getNumberOfArguments(pauseMethod) == 2,
				"CSKStreamViewController -pauseStreaming takes no explicit arguments");
#ifdef DARLING
			// Unmeasured on macOS: return encoding and no-op pause behavior.
			char pauseRet[16] = {0};
			method_getReturnType(pauseMethod, pauseRet, sizeof(pauseRet));
			CHECK(strcmp(pauseRet, @encode(void)) == 0,
				"CSKStreamViewController -pauseStreaming returns void");
#endif
		}
#ifdef DARLING
		if ([controller respondsToSelector:pauseSel]) {
			[controller pauseStreaming];
			CHECK(table.numberOfRows == 4 && controller.loadError == nil,
				"pauseStreaming keeps loaded rows intact");
		}
#endif
		SEL actSaveSel = @selector(activitiesColumnLayoutAutosaveName);
		SEL setActSaveSel = @selector(setActivitiesColumnLayoutAutosaveName:);
		CHECK([controller respondsToSelector:actSaveSel], "CSKStreamViewController responds to activitiesColumnLayoutAutosaveName");
		CHECK([controller respondsToSelector:setActSaveSel], "CSKStreamViewController responds to setActivitiesColumnLayoutAutosaveName:");
		CHECK(![NSObject instancesRespondToSelector:actSaveSel], "NSObject does not implement activitiesColumnLayoutAutosaveName");
		CHECK(![NSObject instancesRespondToSelector:setActSaveSel], "NSObject does not implement setActivitiesColumnLayoutAutosaveName:");
		Method actSaveMethod = class_getInstanceMethod([CSKStreamViewController class], actSaveSel);
		Method setActSaveMethod = class_getInstanceMethod([CSKStreamViewController class], setActSaveSel);
		CHECK(actSaveMethod != NULL, "CSKStreamViewController implements -activitiesColumnLayoutAutosaveName");
		CHECK(setActSaveMethod != NULL, "CSKStreamViewController implements -setActivitiesColumnLayoutAutosaveName:");
		if (actSaveMethod != NULL) {
			Dl_info actInfo = {0};
			int actImpOk = dladdr((const void *)method_getImplementation(actSaveMethod), &actInfo) != 0;
			CHECK(actImpOk && actInfo.dli_fname != NULL && strstr(actInfo.dli_fname, "ConsoleKit.framework") != NULL,
				"CSKStreamViewController -activitiesColumnLayoutAutosaveName resides in ConsoleKit.framework");
		}
		if (setActSaveMethod != NULL) {
			Dl_info setActInfo = {0};
			int setActImpOk = dladdr((const void *)method_getImplementation(setActSaveMethod), &setActInfo) != 0;
			CHECK(setActImpOk && setActInfo.dli_fname != NULL && strstr(setActInfo.dli_fname, "ConsoleKit.framework") != NULL,
				"CSKStreamViewController -setActivitiesColumnLayoutAutosaveName: resides in ConsoleKit.framework");
		}
#ifdef DARLING
		// Unmeasured on macOS: default value, copy semantics, nil reset, and per-instance storage.
		if ([controller respondsToSelector:actSaveSel] && [controller respondsToSelector:setActSaveSel]) {
			CHECK(controller.activitiesColumnLayoutAutosaveName == nil, "activitiesColumnLayoutAutosaveName defaults to nil");
			NSMutableString *mutName = [NSMutableString stringWithString:@"Console-Device-Activities"];
			controller.activitiesColumnLayoutAutosaveName = mutName;
			[mutName appendString:@"-mutated"];
			CHECK([controller.activitiesColumnLayoutAutosaveName isEqualToString:@"Console-Device-Activities"],
				"activitiesColumnLayoutAutosaveName copies assigned string");
			CHECK(small.activitiesColumnLayoutAutosaveName == nil,
				"activitiesColumnLayoutAutosaveName is per-instance");
			controller.activitiesColumnLayoutAutosaveName = nil;
			CHECK(controller.activitiesColumnLayoutAutosaveName == nil,
				"activitiesColumnLayoutAutosaveName accepts nil");
		}
#endif
		SEL fontSel = @selector(defaultFont);
		SEL setFontSel = @selector(setDefaultFont:);
		CHECK([controller respondsToSelector:fontSel], "CSKStreamViewController responds to defaultFont");
		CHECK([controller respondsToSelector:setFontSel], "CSKStreamViewController responds to setDefaultFont:");
		CHECK(![NSObject instancesRespondToSelector:fontSel], "NSObject does not implement defaultFont");
		CHECK(![NSObject instancesRespondToSelector:setFontSel], "NSObject does not implement setDefaultFont:");
		Method fontMethod = class_getInstanceMethod([CSKStreamViewController class], fontSel);
		Method setFontMethod = class_getInstanceMethod([CSKStreamViewController class], setFontSel);
		CHECK(fontMethod != NULL, "CSKStreamViewController implements -defaultFont");
		CHECK(setFontMethod != NULL, "CSKStreamViewController implements -setDefaultFont:");
		if (fontMethod != NULL) {
			Dl_info fontInfo = {0};
			int fontImpOk = dladdr((const void *)method_getImplementation(fontMethod), &fontInfo) != 0;
			CHECK(fontImpOk && fontInfo.dli_fname != NULL && strstr(fontInfo.dli_fname, "ConsoleKit.framework") != NULL,
				"CSKStreamViewController -defaultFont resides in ConsoleKit.framework");
		}
		if (setFontMethod != NULL) {
			Dl_info setFontInfo = {0};
			int setFontImpOk = dladdr((const void *)method_getImplementation(setFontMethod), &setFontInfo) != 0;
			CHECK(setFontImpOk && setFontInfo.dli_fname != NULL && strstr(setFontInfo.dli_fname, "ConsoleKit.framework") != NULL,
				"CSKStreamViewController -setDefaultFont: resides in ConsoleKit.framework");
		}
#ifdef DARLING
		// Unmeasured on macOS: default value, round-trip, nil reset, and per-instance storage.
		if ([controller respondsToSelector:fontSel] && [controller respondsToSelector:setFontSel]) {
			CHECK(controller.defaultFont == nil, "defaultFont defaults to nil");
			NSFont *font = [NSFont systemFontOfSize:13.0];
			CHECK(font != nil, "systemFontOfSize: returns a font");
			controller.defaultFont = font;
			CHECK(font != nil && controller.defaultFont == font, "defaultFont round-trips assigned NSFont");
			CHECK(small.defaultFont == nil, "defaultFont is per-instance");
			controller.defaultFont = nil;
			CHECK(controller.defaultFont == nil, "defaultFont accepts nil");
		}
#endif
		SEL statusSel = @selector(showsStatusView);
		SEL setStatusSel = @selector(setShowsStatusView:);
		CHECK([controller respondsToSelector:statusSel], "CSKStreamViewController responds to showsStatusView");
		CHECK([controller respondsToSelector:setStatusSel], "CSKStreamViewController responds to setShowsStatusView:");
		CHECK(![NSObject instancesRespondToSelector:statusSel], "NSObject does not implement showsStatusView");
		CHECK(![NSObject instancesRespondToSelector:setStatusSel], "NSObject does not implement setShowsStatusView:");
		Method statusMethod = class_getInstanceMethod([CSKStreamViewController class], statusSel);
		Method setStatusMethod = class_getInstanceMethod([CSKStreamViewController class], setStatusSel);
		CHECK(statusMethod != NULL, "CSKStreamViewController implements -showsStatusView");
		CHECK(setStatusMethod != NULL, "CSKStreamViewController implements -setShowsStatusView:");
		if (statusMethod != NULL) {
			Dl_info statusInfo = {0};
			int statusImpOk = dladdr((const void *)method_getImplementation(statusMethod), &statusInfo) != 0;
			CHECK(statusImpOk && statusInfo.dli_fname != NULL && strstr(statusInfo.dli_fname, "ConsoleKit.framework") != NULL,
				"CSKStreamViewController -showsStatusView resides in ConsoleKit.framework");
#ifdef DARLING
			// Unmeasured on macOS: BOOL encoding and default/round-trip state.
			char statusRet[16] = {0};
			method_getReturnType(statusMethod, statusRet, sizeof(statusRet));
			CHECK(strcmp(statusRet, @encode(BOOL)) == 0 && method_getNumberOfArguments(statusMethod) == 2,
				"CSKStreamViewController -showsStatusView returns BOOL");
#endif
		}
		if (setStatusMethod != NULL) {
			Dl_info setStatusInfo = {0};
			int setStatusImpOk = dladdr((const void *)method_getImplementation(setStatusMethod), &setStatusInfo) != 0;
			CHECK(setStatusImpOk && setStatusInfo.dli_fname != NULL && strstr(setStatusInfo.dli_fname, "ConsoleKit.framework") != NULL,
				"CSKStreamViewController -setShowsStatusView: resides in ConsoleKit.framework");
#ifdef DARLING
			char setStatusRet[16] = {0}, setStatusArg[16] = {0};
			method_getReturnType(setStatusMethod, setStatusRet, sizeof(setStatusRet));
			method_getArgumentType(setStatusMethod, 2, setStatusArg, sizeof(setStatusArg));
			CHECK(strcmp(setStatusRet, @encode(void)) == 0 && method_getNumberOfArguments(setStatusMethod) == 3
				&& strcmp(setStatusArg, @encode(BOOL)) == 0,
				"CSKStreamViewController -setShowsStatusView: takes BOOL and returns void");
#endif
		}
#ifdef DARLING
		if ([controller respondsToSelector:statusSel] && [controller respondsToSelector:setStatusSel]) {
			CHECK(!controller.showsStatusView, "showsStatusView defaults to NO");
			controller.showsStatusView = YES;
			CHECK(controller.showsStatusView, "showsStatusView round-trips YES");
			CHECK(!small.showsStatusView, "showsStatusView is per-instance");
			controller.showsStatusView = NO;
			CHECK(!controller.showsStatusView, "showsStatusView round-trips NO");
		}
#endif

		[[NSFileManager defaultManager] removeItemAtPath:dir error:NULL];
		printf("failures=%d\n", failures);
		return failures != 0;
	}
}
