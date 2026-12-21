/* Owned test for Darling's connected Bluetooth HID discovery lifecycle. */
#import <Foundation/Foundation.h>
#import <GameController/GCController.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

@interface GCController (WirelessDiscoveryProbe)
+ (void)_startWirelessControllerDiscoveryWithBTClassic:(BOOL)classic
	btle:(BOOL)lowEnergy completionHandler:(void (^)(void))completionHandler;
@end

static int failures;

static void expectCondition(BOOL condition, const char *description)
{
	if (!condition)
		failures++;
	printf("%s %s\n", condition ? "PASS" : "FAIL", description);
}

static void drainDiscovery(void)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.25]];
}

int main(void)
{
	@autoreleasepool {
		SEL selector = @selector(_startWirelessControllerDiscoveryWithBTClassic:btle:completionHandler:);
		Method method = class_getClassMethod([GCController class], selector);
		expectCondition(method != NULL, "private discovery selector is installed");
		if (!method)
			return 1;
		char *classic = method_copyArgumentType(method, 2);
		char *lowEnergy = method_copyArgumentType(method, 3);
		char *completion = method_copyArgumentType(method, 4);
		expectCondition(method_getNumberOfArguments(method) == 5 && classic && lowEnergy && completion
			&& !strcmp(classic, @encode(BOOL)) && !strcmp(lowEnergy, @encode(BOOL))
			&& !strcmp(completion, "@?"), "private arguments are two ObjC BOOLs and a block");
		free(classic);
		free(lowEnergy);
		free(completion);
#if defined(__x86_64__)
		expectCondition(!strcmp(method_getTypeEncoding(method), "v32@0:8c16c20@?24"),
			"Intel private method encoding matches the native runtime metadata");
#endif

		__block int oldCompletions = 0;
		__block int completions = 0;
		__block BOOL onMainThread = NO;
		[GCController startWirelessControllerDiscoveryWithCompletionHandler:^{ oldCompletions++; }];
		[GCController _startWirelessControllerDiscoveryWithBTClassic:NO btle:YES completionHandler:^{
			completions++;
			onMainThread = [NSThread isMainThread];
		}];
		expectCondition(oldCompletions == 0 && completions == 0, "start completion is asynchronous");
		drainDiscovery();
		expectCondition(oldCompletions == 0 && completions == 1 && onMainThread,
			"the private request replaces a pending public request and completes once on the main queue");

		[GCController _startWirelessControllerDiscoveryWithBTClassic:YES btle:NO completionHandler:^{ completions++; }];
		[GCController stopWirelessControllerDiscovery];
		[GCController stopWirelessControllerDiscovery];
		expectCondition(completions == 1, "stop completion is asynchronous");
		drainDiscovery();
		expectCondition(completions == 2, "stop completes the active request exactly once");

		[GCController startWirelessControllerDiscoveryWithCompletionHandler:^{ oldCompletions++; }];
		[GCController startWirelessControllerDiscoveryWithCompletionHandler:nil];
		drainDiscovery();
		expectCondition(oldCompletions == 0, "a nil completion replaces the previous handler");
		[GCController _startWirelessControllerDiscoveryWithBTClassic:NO btle:NO completionHandler:^{ completions++; }];
		drainDiscovery();
		expectCondition(completions == 3, "a request with both transport flags clear still completes");

		NSArray<GCController *> *controllers = [GCController controllers];
		BOOL physical = controllers != nil;
		for (GCController *controller in controllers)
			physical &= !controller.isSnapshot;
		expectCondition(physical, "connected controller enumeration remains available and does not create snapshots");
	}
	return failures != 0;
}
