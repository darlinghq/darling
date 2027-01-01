// CFLAGS: -framework Foundation -framework AppKit -framework AVKit -fno-objc-arc
// Copyright (C) 2026 Darling developers
//
// AVLegibleMediaOptionsMenuController: the player is optional and kept, the delegate is weak, and
// no menu can be built. https://developer.apple.com/documentation/avkit/avlegiblemediaoptionsmenucontroller
// The menu results and the menu state are what Darling does, not what macOS is known to do.
#import <AVKit/AVKit.h>
#include <stdio.h>

static int g_failures = 0;
static int g_deallocated = 0;
static int g_messages = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// Stands in for a player: the controller only has to keep it.
@interface Player : NSObject
@end

@implementation Player
- (void)dealloc
{
	g_deallocated++;
	[super dealloc];
}
@end

@interface Delegate : NSObject <AVLegibleMediaOptionsMenuControllerDelegate>
@end

@implementation Delegate
- (void)legibleMenuController:(AVLegibleMediaOptionsMenuController*)menuController
           didChangeMenuState:(AVLegibleMediaOptionsMenuState)state
{
	g_messages++;
}
- (void)legibleMenuController:(AVLegibleMediaOptionsMenuController*)menuController
    didRequestCaptionPreviewForProfileID:(NSString*)profileID
{
	g_messages++;
}
- (void)legibleMenuControllerDidRequestStoppingSubtitleCaptionPreview:(AVLegibleMediaOptionsMenuController*)menuController
{
	g_messages++;
}
- (void)dealloc
{
	g_deallocated++;
	[super dealloc];
}
@end

// 0 is the empty option set. The named options have no published values; -1 has every bit set.
static void checkNoMenu(AVLegibleMediaOptionsMenuController* controller)
{
	CHECK([controller menuWithContents:0] == nil);
	CHECK([controller menuWithContents:-1] == nil);
	CHECK(!controller.menuState.enabled);
	CHECK(controller.menuState.reason == 0);
}

static void testPlayer(void)
{
	g_deallocated = 0;
	Player* first = [[Player alloc] init];
	AVLegibleMediaOptionsMenuController* controller =
		[[AVLegibleMediaOptionsMenuController alloc] initWithPlayer:(AVPlayer*) first];
	CHECK(controller != nil);
	[first release];
	CHECK(g_deallocated == 0);
	CHECK((id) controller.player == first);
	checkNoMenu(controller);

	// Setting the same player again must not release it first.
	controller.player = controller.player;
	CHECK(g_deallocated == 0);

	Player* second = [[Player alloc] init];
	controller.player = (AVPlayer*) second;
	[second release];
	CHECK(g_deallocated == 1);
	CHECK((id) controller.player == second);

	controller.player = nil;
	CHECK(g_deallocated == 2);
	CHECK(controller.player == nil);

	[controller release];
	CHECK(g_deallocated == 2);
}

static void testNoPlayer(void)
{
	AVLegibleMediaOptionsMenuController* controller =
		[[AVLegibleMediaOptionsMenuController alloc] initWithPlayer:nil];
	CHECK(controller != nil);
	CHECK(controller.player == nil);
	checkNoMenu(controller);
	[controller release];

	controller = [[AVLegibleMediaOptionsMenuController alloc] init];
	CHECK(controller != nil);
	CHECK(controller.player == nil);
	checkNoMenu(controller);
	[controller release];
}

static void testDelegate(void)
{
	g_deallocated = 0;
	g_messages = 0;
	AVLegibleMediaOptionsMenuController* controller =
		[[AVLegibleMediaOptionsMenuController alloc] initWithPlayer:nil];
	Delegate* delegate = [[Delegate alloc] init];

	@autoreleasepool {
		controller.delegate = delegate;
		CHECK(controller.delegate == delegate);
		Player* player = [[[Player alloc] init] autorelease];
		controller.player = (AVPlayer*) player;
		checkNoMenu(controller);
		CHECK(g_messages == 0);
	}

	g_deallocated = 0;
	[delegate release];
	CHECK(g_deallocated == 1);
	CHECK(controller.delegate == nil);
	[controller release];
	CHECK(g_deallocated == 2); // the player it still held
}

int main(void)
{
	@autoreleasepool {
		testPlayer();
		testNoPlayer();
		testDelegate();
	}
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
