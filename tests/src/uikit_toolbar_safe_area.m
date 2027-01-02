/* Copyright (C) 2026 Lubos Dolezel
 *
 * The content of a Mac Catalyst window lies under the window's toolbar, whose height is the top of the safe area. The
 * numbers for the views of controllers were measured on macOS 26.7.3 (Mac Catalyst, SDK of iOS 18); where a sheet is and
 * when the toolbar has a background are Darling's own choice. */
#import <UIKit/UIKit.h>
#import <AppKit/NSToolbar.h>
#import <AppKit/NSToolbarItem.h>
#import <objc/message.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <mach-o/loader.h>
#include <math.h>
#include <stdio.h>

static int failures, windowDrags, itemActions, contentActions, taps, moves, cancels;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)
#define EQUAL(a, b) do { double x_ = (a), y_ = (b); \
	if (fabs(x_ - y_) > 0.01) { printf("FAIL line %d: %s is %g, not %g\n", __LINE__, #a, x_, y_); failures++; } } while (0)

/* UIKit asks dyld for the platform each time. While this is set it hears that the program is one for iOS. */
static uint32_t pretendedPlatform;
extern uint32_t dyld_get_active_platform(void);
static uint32_t activePlatform(void) { return pretendedPlatform ? pretendedPlatform : dyld_get_active_platform(); }
struct replacement { const void *replacement, *original; };
extern void dyld_dynamic_interpose(const struct mach_header *image, const struct replacement *array, size_t count);

static void answerForUIKit(void)
{
	static const struct replacement platform = { (const void *)activePlatform, (const void *)dyld_get_active_platform };
	Dl_info info;
	CHECK(dladdr((__bridge const void *)[UIView class], &info) != 0);
	dyld_dynamic_interpose(info.dli_fbase, &platform, 1);
}

@interface TellingView : UIView
@property (nonatomic) int changes;
@end
@implementation TellingView
- (void)safeAreaInsetsDidChange { [super safeAreaInsetsDidChange]; _changes++; }
@end

@interface Page : UIViewController
@property (nonatomic) int changes;
@property (nonatomic, strong) UIButton *button;
@end

@implementation Page

- (void)loadView { self.view = [[TellingView alloc] initWithFrame:CGRectMake(0, 0, 600, 400)]; }

- (void)viewDidLoad
{
	[super viewDidLoad];
	self.view.backgroundColor = [UIColor colorWithRed:0.85 green:0.92 blue:1 alpha:1];
	self.title = @"The page";
	_button = [UIButton buttonWithType:UIButtonTypeSystem];
	[_button setTitle:@"Call" forState:UIControlStateNormal];
	_button.frame = CGRectMake(0, 0, 80, 30);
	[_button addTarget:self action:@selector(pressed:) forControlEvents:UIControlEventTouchUpInside];
	self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithCustomView:_button];
}

- (void)pressed:(id)sender { contentActions++; }
- (void)viewSafeAreaInsetsDidChange { [super viewSafeAreaInsetsDidChange]; _changes++; }

@end

@interface FollowingView : UIView
@end
@implementation FollowingView
- (void)touchesBegan:(NSSet *)touches withEvent:(UIEvent *)event {}
- (void)touchesMoved:(NSSet *)touches withEvent:(UIEvent *)event { moves++; }
- (void)touchesEnded:(NSSet *)touches withEvent:(UIEvent *)event {}
- (void)touchesCancelled:(NSSet *)touches withEvent:(UIEvent *)event { cancels++; }
@end

/* Answers for each touch itself, by Darling's own method. */
@interface AnsweringView : FollowingView
@property (nonatomic) BOOL follows, began, askedAfterBegan;
@property (nonatomic) int asked;
@end
@implementation AnsweringView
- (void)touchesBegan:(NSSet *)touches withEvent:(UIEvent *)event { _began = YES; }
- (BOOL)_darlingFollowsTouch:(UITouch *)touch { _asked++; _askedAfterBegan = _began; return _follows; }
@end

/* Follows every touch again. */
@interface MovingAnsweringView : AnsweringView
@end
@implementation MovingAnsweringView
- (void)touchesMoved:(NSSet *)touches withEvent:(UIEvent *)event { moves++; }
@end

@interface Delegate : UIResponder <UIApplicationDelegate, NSToolbarDelegate>
@property (nonatomic, strong) UIWindow *window;
@property (nonatomic, strong) Page *page;
@property (nonatomic, strong) UINavigationController *navigation;
@property (nonatomic, strong) NSToolbar *toolbar;
@end

static id nativeWindow(void)
{
	id app = ((id (*)(id, SEL))objc_msgSend)(NSClassFromString(@"NSApplication"), sel_registerName("sharedApplication"));
	for (id window in [app valueForKey:@"windows"])
		if ([[window valueForKey:@"visible"] boolValue])
			return window;
	return nil;
}

/* Asks Darling's AppKit. */
static BOOL toolbarHasBackground(void)
{
	return ((BOOL (*)(id, SEL))objc_msgSend)(nativeWindow(), sel_registerName("_hasScrolledContentUnderTitlebar"));
}

/* Sends a mouse event of AppKit's to a place in the content, counted from its top left. */
static void mouse(NSUInteger type, CGPoint point)
{
	id window = nativeWindow();
	CGRect frame = [[window valueForKeyPath:@"contentView.frame"] CGRectValue];
	NSInteger number = [[window valueForKey:@"windowNumber"] integerValue];
	id event = ((id (*)(id, SEL, NSUInteger, CGPoint, NSUInteger, NSTimeInterval, NSInteger, id, NSInteger, NSInteger, float))objc_msgSend)(
		NSClassFromString(@"NSEvent"),
		sel_registerName("mouseEventWithType:location:modifierFlags:timestamp:windowNumber:context:eventNumber:clickCount:pressure:"),
		type, CGPointMake(point.x, CGRectGetMaxY(frame) - point.y), 0, NSProcessInfo.processInfo.systemUptime, number, nil, 0, 1, 1);
	((void (*)(id, SEL, id))objc_msgSend)(window, sel_registerName("sendEvent:"), event);
}

enum { Down = 1, Up = 2, Dragged = 6 };

static void click(CGPoint point) { mouse(Down, point); mouse(Up, point); }

static void drag(CGPoint from, CGPoint by)
{
	mouse(Down, from);
	for (int i = 1; i <= 10; i++)
		mouse(Dragged, CGPointMake(from.x + by.x * i / 10, from.y + by.y * i / 10));
	mouse(Up, CGPointMake(from.x + by.x, from.y + by.y));
}

static void noteDrag(id self, SEL _cmd, id event) { windowDrags++; }

@implementation Delegate

- (NSArray *)toolbarDefaultItemIdentifiers:(NSToolbar *)toolbar { return @[@"first", NSToolbarFlexibleSpaceItemIdentifier]; }
- (NSArray *)toolbarAllowedItemIdentifiers:(NSToolbar *)toolbar { return [self toolbarDefaultItemIdentifiers:toolbar]; }

- (NSToolbarItem *)toolbar:(NSToolbar *)toolbar itemForItemIdentifier:(NSString *)identifier willBeInsertedIntoToolbar:(BOOL)flag
{
	UIBarButtonItem *button = [[UIBarButtonItem alloc] initWithTitle:@"Item" style:UIBarButtonItemStylePlain
	                                                          target:self action:@selector(item:)];
	return [NSToolbarItem itemWithItemIdentifier:identifier barButtonItem:button];
}

- (void)item:(id)sender { itemActions++; }
- (void)tapped:(id)sender { taps++; }

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	_page = [Page new];
	_navigation = [[UINavigationController alloc] initWithRootViewController:_page];
	_window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 800, 600)];
	_window.rootViewController = _navigation;
	[_window makeKeyAndVisible];
	[self performSelector:@selector(run) withObject:nil afterDelay:0.5];
	return YES;
}

- (UITitlebar *)titlebar { return _window.windowScene.titlebar; }
- (CGFloat)barTop { return [_window convertRect:_navigation.navigationBar.bounds fromView:_navigation.navigationBar].origin.y; }

/* Lets the window settle, as a program that returns to its run loop does. */
- (void)settle
{
	[NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
	[_window layoutIfNeeded];
}

- (void)resetCounts { _page.changes = 0; ((TellingView *)_page.view).changes = 0; }

- (void)run
{
	CGSize size = _window.bounds.size;
	EQUAL(_window.safeAreaInsets.top, 0);
	EQUAL([self barTop], 0);
	CGFloat barHeight = _navigation.navigationBar.frame.size.height;

	_toolbar = [[NSToolbar alloc] initWithIdentifier:@"toolbar"];
	_toolbar.delegate = self;
	_toolbar.displayMode = NSToolbarDisplayModeIconOnly;
	[self resetCounts];
	self.titlebar.titleVisibility = UITitlebarTitleVisibilityHidden;
	self.titlebar.toolbarStyle = UITitlebarToolbarStyleUnified;
	self.titlebar.toolbar = _toolbar;
	[self settle];
	EQUAL(_window.safeAreaInsets.top, 52);
	EQUAL(_window.bounds.size.height, size.height);
	EQUAL(_page.changes, 1);
	EQUAL(((TellingView *)_page.view).changes, 1);
	/* Without anything of the program's the bar is right below the toolbar. */
	EQUAL([self barTop], 52);
	EQUAL(_page.view.safeAreaInsets.top, 52 + barHeight);

	/* The program puts its bar beside the toolbar's items. */
	[self resetCounts];
	_navigation.additionalSafeAreaInsets = UIEdgeInsetsMake(-52, 0, 0, 0);
	[self settle];
	EQUAL(_navigation.view.safeAreaInsets.top, 0);
	EQUAL([self barTop], 0);
	EQUAL(_page.view.safeAreaInsets.top, barHeight);
	EQUAL(_page.changes, 1);

	/* The bar's button is under the empty part of the toolbar. */
	Method performDrag = class_getInstanceMethod(NSClassFromString(@"NSWindow"), sel_registerName("performWindowDragWithEvent:"));
	method_setImplementation(performDrag, (IMP)noteDrag);
	CGPoint button = [_window convertPoint:CGPointMake(40, 15) fromView:_page.button];
	CHECK(button.y < 52);
	click(button);
	EQUAL(contentActions, 1);
	EQUAL(itemActions, 0);
	drag(button, CGPointMake(30, 0));
	EQUAL(windowDrags, 0);

	/* A drag of the empty part of the bar moves the window, a tap there is the content's. */
	UITapGestureRecognizer *tap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(tapped:)];
	[_navigation.navigationBar addGestureRecognizer:tap];
	CGPoint empty = CGPointMake(size.width / 2 + 100, 22);
	click(empty);
	EQUAL(taps, 1);
	EQUAL(windowDrags, 0);
	drag(empty, CGPointMake(40, 10));
	EQUAL(taps, 1);
	EQUAL(windowDrags, 1);
	/* Below the toolbar nothing of the kind happens. */
	drag(CGPointMake(300, 300), CGPointMake(40, 10));
	EQUAL(windowDrags, 1);

	/* Views that follow a drag keep it. */
	FollowingView *following = [[FollowingView alloc] initWithFrame:CGRectMake(empty.x - 20, 0, 80, 40)];
	[_window addSubview:following];
	drag(empty, CGPointMake(40, 0));
	CHECK(moves > 0);
	EQUAL(cancels, 0);
	EQUAL(windowDrags, 1);
	[following removeFromSuperview];
	UIView *panned = [[UIView alloc] initWithFrame:following.frame];
	[panned addGestureRecognizer:[UIPanGestureRecognizer new]];
	[_window addSubview:panned];
	drag(empty, CGPointMake(40, 0));
	EQUAL(windowDrags, 1);
	[panned removeFromSuperview];
	/* A view that answers keeps only the touches it says it follows, also those that began on a view inside it. */
	AnsweringView *answering = [[AnsweringView alloc] initWithFrame:following.frame];
	[answering addSubview:[[UIView alloc] initWithFrame:answering.bounds]];
	[_window addSubview:answering];
	cancels = 0;
	drag(empty, CGPointMake(40, 0));
	EQUAL(windowDrags, 2);
	EQUAL(answering.asked, 1);
	CHECK(answering.askedAfterBegan);
	EQUAL(cancels, 1);
	answering.follows = YES;
	answering.asked = moves = 0;
	drag(empty, CGPointMake(40, 0));
	EQUAL(windowDrags, 2);
	EQUAL(answering.asked, 1);
	CHECK(moves > 0);
	EQUAL(cancels, 1);
	[answering removeFromSuperview];
	/* An override of touchesMoved: in a subclass of a view that answers counts as ever. */
	MovingAnsweringView *moving = [[MovingAnsweringView alloc] initWithFrame:following.frame];
	[_window addSubview:moving];
	moves = 0;
	drag(empty, CGPointMake(40, 0));
	EQUAL(windowDrags, 2);
	EQUAL(moving.asked, 0);
	CHECK(moves > 0);
	[moving removeFromSuperview];
	/* An iOS program's view is not asked: its override keeps the drag. */
	answering.follows = NO;
	answering.asked = moves = cancels = 0;
	[_window addSubview:answering];
	answerForUIKit();
	pretendedPlatform = PLATFORM_IOS;
	drag(empty, CGPointMake(40, 0));
	pretendedPlatform = 0;
	EQUAL(windowDrags, 2);
	EQUAL(answering.asked, 0);
	EQUAL(cancels, 0);
	CHECK(moves > 0);
	[answering removeFromSuperview];

	/* Hiding and showing the toolbar. */
	_navigation.additionalSafeAreaInsets = UIEdgeInsetsZero;
	[self settle];
	[self resetCounts];
	_toolbar.visible = NO;
	[self settle];
	EQUAL(_window.safeAreaInsets.top, 0);
	EQUAL([self barTop], 0);
	EQUAL(_page.changes, 1);
	EQUAL(((TellingView *)_page.view).changes, 1);
	_navigation.additionalSafeAreaInsets = UIEdgeInsetsMake(-52, 0, 0, 0);
	[self settle];
	/* The title bar over the content on macOS leaves 28 - 52 here. The window manager's is outside of it, and a program
	 * that takes back what it covers must not lose the top of its content. */
	EQUAL(_navigation.view.safeAreaInsets.top, -24);
	EQUAL([self barTop], 0);
	_navigation.additionalSafeAreaInsets = UIEdgeInsetsMake(-28, 0, 0, 0);
	EQUAL(_navigation.view.safeAreaInsets.top, 0);
	_navigation.additionalSafeAreaInsets = UIEdgeInsetsMake(10, 0, 0, 0);
	EQUAL(_navigation.view.safeAreaInsets.top, 10);
	_navigation.additionalSafeAreaInsets = UIEdgeInsetsZero;
	_toolbar.visible = YES;
	[self settle];
	EQUAL(_window.safeAreaInsets.top, 52);

	/* The styles; a setter that changes nothing tells nobody. */
	[self resetCounts];
	self.titlebar.toolbarStyle = UITitlebarToolbarStyleUnified;
	self.titlebar.titleVisibility = UITitlebarTitleVisibilityHidden;
	[self settle];
	EQUAL(_page.changes, 0);
	self.titlebar.toolbarStyle = UITitlebarToolbarStyleUnifiedCompact;
	[self settle];
	EQUAL(_window.safeAreaInsets.top, 38);
	EQUAL(_page.changes, 1);
	self.titlebar.toolbarStyle = UITitlebarToolbarStyleAutomatic;
	[self settle];
	EQUAL(_window.safeAreaInsets.top, 38); /* without a title */
	EQUAL(_page.changes, 1);
	self.titlebar.titleVisibility = UITitlebarTitleVisibilityVisible;
	[self settle];
	EQUAL(_window.safeAreaInsets.top, 52);
	EQUAL(_page.changes, 2);
	self.titlebar.toolbar = nil;
	[self settle];
	EQUAL(_window.safeAreaInsets.top, 0);
	EQUAL(_page.changes, 3);
	self.titlebar.toolbarStyle = UITitlebarToolbarStyleUnified;
	self.titlebar.toolbar = _toolbar;
	[self settle];

	/* A child that isn't the root takes back only what bars add. */
	_page.additionalSafeAreaInsets = UIEdgeInsetsMake(-200, 0, 0, 0);
	EQUAL(_page.view.safeAreaInsets.top, 52);
	_page.additionalSafeAreaInsets = UIEdgeInsetsZero;

	/* A table's rows begin below the toolbar and scroll under it. */
	UITableView *table = [[UITableView alloc] initWithFrame:_page.view.bounds];
	_navigation.navigationBarHidden = YES;
	table.contentSize = CGSizeMake(300, 5000);
	[_page.view addSubview:table];
	[self settle];
	EQUAL(table.adjustedContentInset.top, 52);
	EQUAL(table.contentOffset.y, -52);
	CHECK(!toolbarHasBackground());
	table.contentOffset = CGPointMake(0, 100);
	CHECK(toolbarHasBackground());
	table.hidden = YES;
	table.contentOffset = CGPointMake(0, 110);
	CHECK(!toolbarHasBackground());
	table.hidden = NO;
	table.contentOffset = CGPointMake(0, 100);
	CHECK(toolbarHasBackground());
	table.contentOffset = CGPointMake(0, -52);
	CHECK(!toolbarHasBackground());
	_toolbar.visible = NO;
	[self settle];
	EQUAL(table.contentOffset.y, 0);
	_toolbar.visible = YES;
	[self settle];
	table.contentOffset = CGPointMake(0, 100);
	CHECK(toolbarHasBackground());
	[table removeFromSuperview];
	CHECK(!toolbarHasBackground());

	/* A sheet stays below the toolbar, and a full-screen presentation has its safe area. */
	UIViewController *shown = [UIViewController new];
	shown.modalPresentationStyle = UIModalPresentationPageSheet;
	[_navigation presentViewController:shown animated:NO completion:nil];
	[self settle];
	CHECK([_window convertRect:shown.view.bounds fromView:shown.view].origin.y >= 52);
	EQUAL(shown.view.safeAreaInsets.top, 0);
	[_navigation dismissViewControllerAnimated:NO completion:nil];
	[self settle];
	shown = [UIViewController new];
	shown.modalPresentationStyle = UIModalPresentationFullScreen;
	[_navigation presentViewController:shown animated:NO completion:nil];
	[self settle];
	EQUAL([_window convertRect:shown.view.bounds fromView:shown.view].origin.y, 0);
	EQUAL(shown.view.safeAreaInsets.top, 52);
	[_navigation dismissViewControllerAnimated:NO completion:nil];
	[self settle];

	/* The columns of a split view are as high as the window. */
	UISplitViewController *split = [[UISplitViewController alloc] initWithStyle:UISplitViewControllerStyleDoubleColumn];
	UIViewController *side = [UIViewController new];
	UINavigationController *detail = [[UINavigationController alloc] initWithRootViewController:[UIViewController new]];
	[split setViewController:side forColumn:UISplitViewControllerColumnPrimary];
	[split setViewController:detail forColumn:UISplitViewControllerColumnSecondary];
	split.preferredDisplayMode = UISplitViewControllerDisplayModeOneBesideSecondary;
	_window.rootViewController = split;
	[self settle];
	UIView *bar = detail.navigationBar;
	EQUAL([_window convertRect:side.view.bounds fromView:side.view].origin.y, 0);
	EQUAL(side.view.safeAreaInsets.top, 52);
	EQUAL([_window convertRect:bar.bounds fromView:bar].origin.y, 52);
	/* A column can take back what the split view gives it, unlike a child of another controller. */
	detail.additionalSafeAreaInsets = UIEdgeInsetsMake(-52, 0, 0, 0);
	[self settle];
	EQUAL([_window convertRect:bar.bounds fromView:bar].origin.y, 0);

	printf(failures ? "%d FAILED\n" : "ALL PASSED\n", failures);
	fflush(stdout);
	_exit(failures != 0);
}

@end

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"Delegate");
	}
}
