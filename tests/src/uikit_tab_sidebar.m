// In the sidebar mode an application with the Mac idiom shows its tabs in a sidebar: the places of the rows, a hidden tab,
// a group as a section after the single tabs, and what the delegates hear. The same results on macOS 26.7.3.
// Copyright (C) 2026 Lubos Dolezel
#import <UIKit/UIKit.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static int failures;
static NSMutableString *heard;

static void check(double got, double wanted, const char *what)
{
	if (got != wanted) {
		failures++;
		printf("FAIL: %s is %.1f, expected %.1f\n", what, got, wanted);
	}
}

static void hears(NSString *wanted, const char *what)
{
	if (![heard isEqualToString:wanted]) {
		failures++;
		printf("FAIL: %s: the delegate heard \"%s\", expected \"%s\"\n", what, [heard UTF8String], [wanted UTF8String]);
	}
	[heard setString:@""];
}

@interface Delegate : NSObject <UITabBarControllerDelegate, UITabBarControllerSidebarDelegate>
@property (nonatomic) CGFloat reserved;
@end
@implementation Delegate
- (void)tabBarController:(UITabBarController *)controller sidebar:(UITabBarControllerSidebar *)sidebar updateItem:(UITabSidebarItem *)item
{
	if (_reserved == 0)
		return;
	UIListContentConfiguration *content = [item defaultContentConfiguration];
	content.imageProperties.reservedLayoutSize = CGSizeMake(_reserved, _reserved);
	item.contentConfiguration = content;
}
- (void)tabBarController:(UITabBarController *)controller didSelectTab:(UITab *)tab previousTab:(UITab *)previous
{
	[heard appendFormat:@"%@<%@ ", tab.identifier, previous.identifier ?: @"-"];
}
- (void)tabBarController:(UITabBarController *)controller sidebarVisibilityWillChange:(UITabBarControllerSidebar *)sidebar
                animator:(id<UITabBarControllerSidebarAnimating>)animator
{
	[heard appendFormat:@"hidden%d ", sidebar.hidden];
}
@end

static UITab *tab(NSString *name)
{
	return [[UITab alloc] initWithTitle:name image:nil identifier:name viewControllerProvider:^(UITab *tab) {
		return [[UIViewController alloc] init];
	}];
}

static UILabel *label(UIView *view, NSString *text)
{
	if ([view isKindOfClass:[UILabel class]] && [((UILabel *)view).text isEqualToString:text])
		return (UILabel *)view;
	for (UIView *child in view.subviews) {
		UILabel *found = label(child, text);
		if (found != nil)
			return found;
	}
	return nil;
}

static void layout(UITabBarController *controller)
{
	for (int i = 0; i < 4; i++) {
		[controller.view layoutIfNeeded];
		[controller.view.layer layoutIfNeeded];
	}
}

/* The middle of a row, 24 points high, from the top of the list, which starts 9 points down. */
static double row(UITabBarController *controller, NSString *text)
{
	UILabel *found = label(controller.view, text);
	if (found == nil)
		return -1;
	CGRect frame = [found convertRect:found.bounds toView:controller.view];
	return round(CGRectGetMidY(frame) - 8 - 9 - 12);
}

static UIImage *image(CGFloat width, CGFloat height)
{
	UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(width, height)];
	return [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) {
		[[UIColor redColor] setFill];
		UIRectFill(CGRectMake(0, 0, width, height));
	}];
}

/* A row is as high as its content asks for: the image, or the size reserved for it, with a margin of 1 above and below.
 * The text starts 4 points after the image's column. */
static void sizes(void)
{
	static const CGFloat heights[2][4] = { { 24, 26, 24, 32 }, { 26, 26, 26, 26 } }, texts[2][4] = { { 26, 34, 50, 18 }, { 34, 34, 34, 34 } };
	for (int reserved = 0; reserved < 2; reserved++) {
		Delegate *delegate = [[Delegate alloc] init];
		delegate.reserved = reserved ? 24 : 0;
		NSMutableArray *tabs = [NSMutableArray array];
		CGSize images[] = { { 16, 16 }, { 24, 24 }, { 40, 20 }, { 8, 30 }, { 16, 16 } };
		for (int i = 0; i < 5; i++) {
			NSString *name = [NSString stringWithFormat:@"i%d", i];
			[tabs addObject:[[UITab alloc] initWithTitle:name image:image(images[i].width, images[i].height) identifier:name
			                      viewControllerProvider:^(UITab *tab) { return [[UIViewController alloc] init]; }]];
		}
		UITabBarController *controller = [[UITabBarController alloc] init];
		controller.sidebar.delegate = delegate;
		controller.mode = UITabBarControllerModeTabSidebar;
		controller.tabs = tabs;
		controller.view.frame = CGRectMake(0, 0, 1000, 700);
		layout(controller);
		CGFloat top = 0;
		for (int i = 0; i < 4; i++) {
			UILabel *text = label(controller.view, [NSString stringWithFormat:@"i%d", i]);
			CGRect frame = [text convertRect:text.bounds toView:controller.view];
			char what[80];
			snprintf(what, sizeof(what), "the text of row %d with %g reserved, across", i, delegate.reserved);
			check(round(CGRectGetMinX(frame)) - 8 - 10, texts[reserved][i], what);
			snprintf(what, sizeof(what), "the middle of row %d with %g reserved", i, delegate.reserved);
			check(round(CGRectGetMidY(frame) * 2) / 2 - 8 - 9, top + heights[reserved][i] / 2, what);
			top += heights[reserved][i];
		}
	}
}

static int inside(BOOL mac)
{
	sizes();
	heard = [NSMutableString string];
	Delegate *delegate = [[Delegate alloc] init];
	UITabBarController *controller = [[UITabBarController alloc] init];
	controller.delegate = delegate;
	controller.sidebar.delegate = delegate;
	check(controller.sidebar.hidden, 0, "the sidebar being hidden at first");
	controller.mode = UITabBarControllerModeTabSidebar;
	UITab *a = tab(@"ta"), *b = tab(@"tb"), *c = tab(@"tc");
	UITabGroup *group = [[UITabGroup alloc] initWithTitle:@"tg" image:nil identifier:@"tg" children:@[ tab(@"g1"), tab(@"g2") ]
	                               viewControllerProvider:^(UITab *tab) { return [[UIViewController alloc] init]; }];
	b.hidden = YES;
	controller.tabs = @[ a, b, group, c ];
	hears(@"ta<- ", "setting the tabs");
	controller.view.frame = CGRectMake(0, 0, 1000, 700);
	layout(controller);
	check(row(controller, @"ta"), 0, "the row of the first tab");
	check(row(controller, @"tb"), -1, "the row of the hidden tab");
	check(row(controller, @"tc"), 24, "the row of the third tab");
	check(row(controller, @"tg"), 58, "the row of the group");
	check(row(controller, @"g1"), 82, "the row of its first child");
	check(row(controller, @"g2"), 106, "the row of its second child");
	check([label(controller.view, @"ta").font pointSize], 13, "the font of a row");
	controller.selectedTab = c;
	hears(@"tc<ta ", "selecting a tab");
	check(controller.selectedTab == c, 1, "the selected tab");
	controller.selectedTab = c;
	hears(@"", "selecting the same tab");
	controller.selectedTab = group.children[1];
	hears(@"g2<tc ", "selecting a child");
	check(controller.selectedTab == group.children[1], 1, "the selected child");
	controller.sidebar.hidden = YES;
	hears(@"hidden1 ", "hiding the sidebar");
	controller.sidebar.hidden = NO;
	hears(@"hidden0 ", "showing the sidebar");
	return failures != 0;
}

static int run(NSArray *families, const char *mode)
{
	NSString *dir = [NSTemporaryDirectory() stringByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
	NSString *contents = [dir stringByAppendingPathComponent:@"Sidebar.app/Contents"];
	NSString *program = [contents stringByAppendingPathComponent:@"MacOS/sidebar"];
	NSFileManager *files = [NSFileManager defaultManager];
	[files createDirectoryAtPath:[program stringByDeletingLastPathComponent] withIntermediateDirectories:YES attributes:nil error:NULL];
	[files copyItemAtPath:[[NSBundle mainBundle] executablePath] toPath:program error:NULL];
	[@{ @"CFBundleIdentifier" : @"org.darlinghq.test.sidebar", @"CFBundleExecutable" : @"sidebar", @"CFBundlePackageType" : @"APPL",
	    @"LSMinimumSystemVersion" : @"11.0", @"UIDeviceFamily" : families }
		writeToFile:[contents stringByAppendingPathComponent:@"Info.plist"] atomically:YES];
	char *arguments[] = { (char *)[program fileSystemRepresentation], (char *)mode, NULL };
	pid_t pid;
	int status = -1;
	if (posix_spawn(&pid, arguments[0], NULL, NULL, arguments, environ) == 0)
		waitpid(pid, &status, 0);
	[files removeItemAtPath:dir error:NULL];
	return status;
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc > 1)
			return inside(YES);
		check(run(@[ @6 ], "mac"), 0, "the result");
	}
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
