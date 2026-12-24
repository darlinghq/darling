// Item providers on UIPasteboard, paste configurations and local
// notifications, from the documented contracts.  Needs a display.
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); exit(1); } } while (0)

@interface Delegate : UIResponder <UIApplicationDelegate>
@end

@implementation Delegate

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	UIPasteboard *board = [UIPasteboard pasteboardWithUniqueName];
	UIColor *red = [UIColor colorWithRed:1 green:0 blue:0 alpha:1];
	[board setObjects:@[red]];
	CHECK(board.numberOfItems == 1 && board.itemProviders.count == 1);
	CHECK([board.itemProviders.firstObject canLoadObjectOfClass:[UIColor class]]);
	NSIndexSet *first = [NSIndexSet indexSetWithIndex:0];
	CHECK([board containsPasteboardTypes:board.itemProviders.firstObject.registeredTypeIdentifiers inItemSet:first]);
	CHECK(![board containsPasteboardTypes:@[@"public.jpeg"] inItemSet:first]);
	/* The provider loads its data asynchronously; the pasteboard reports the
	 * item before that and holds the data afterwards. */
	NSString *colorType = board.itemProviders.firstObject.registeredTypeIdentifiers.firstObject;
	for (int i = 0; i < 500 && [[board dataForPasteboardType:colorType inItemSet:first] count] == 0; i++)
		[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
	CHECK(board.numberOfItems == 1 && [[board dataForPasteboardType:colorType inItemSet:first] count] == 1);
	board.itemProviders = @[];
	CHECK(board.numberOfItems == 0);

	UIPasteConfiguration *configuration = [[UIPasteConfiguration alloc] initWithTypeIdentifiersForAcceptingClass:[UIColor class]];
	CHECK(configuration.acceptableTypeIdentifiers.count > 0);
	[configuration addAcceptableTypeIdentifiers:@[@"public.png"]];
	CHECK([configuration.acceptableTypeIdentifiers containsObject:@"public.png"]);
	UIView *view = [[UIView alloc] init];
	view.pasteConfiguration = configuration;
	CHECK([view.pasteConfiguration.acceptableTypeIdentifiers containsObject:@"public.png"]);

	UILocalNotification *notification = [[UILocalNotification alloc] init];
	CHECK(notification.hasAction && notification.regionTriggersOnce);
	notification.fireDate = [NSDate dateWithTimeIntervalSinceNow:3600];
	notification.alertBody = @"later";
	[application scheduleLocalNotification:notification];
	CHECK(application.scheduledLocalNotifications.count == 1);
	[application cancelAllLocalNotifications];
	CHECK(application.scheduledLocalNotifications.count == 0);

	puts("PASS UIKit app services 2: services");
	exit(0);
}

@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, NSStringFromClass([Delegate class]));
	}
}
