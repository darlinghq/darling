// Copyright (C) 2026 Lubos Dolezel
//
// Deceleration and bouncing after a touchpad scroll, animated offset changes and safe area content insets, run
// by tests/uikit_input.sh. The expected behaviour was observed in a Mac Catalyst app on macOS 26.7.3. The finger
// scrolls need Wayland: X11 input made with xdotool has no scroll gestures.
#import "uikit_input_common.h"

@interface Scrolls : NSObject <UIScrollViewDelegate> {
@public
	NSMutableString *trace;
	int moves;
	CGFloat lowest, target, velocity, lifted;
	BOOL draggingWhileDecelerating;
	/* An animated change to measureTo, from the moment measureStart on. */
	NSTimeInterval measureStart, took;
	CGFloat measureTo, last;
	BOOL passedThrough, strayed;
	int ticks;
}
@end
@implementation Scrolls
- (void)scrollViewDidScroll:(UIScrollView *)view
{
	moves++;
	if (measureStart > 0) {
		CGFloat y = view.contentOffset.y;
		strayed = strayed || y < last || y > measureTo;
		passedThrough = passedThrough || (y > 0 && y < measureTo);
		last = y;
	}
	lowest = MIN(lowest, view.contentOffset.y);
	if (view.decelerating && view.dragging)
		draggingWhileDecelerating = YES;
}
- (void)scrollViewWillBeginDragging:(UIScrollView *)view { [trace appendString:@"begin "]; }
- (void)scrollViewWillEndDragging:(UIScrollView *)view withVelocity:(CGPoint)v targetContentOffset:(inout CGPoint *)offset
{
	velocity = v.y;
	target = offset->y;
	lifted = view.contentOffset.y;
}
- (void)scrollViewDidEndDragging:(UIScrollView *)view willDecelerate:(BOOL)decelerate { [trace appendFormat:@"end%d ", decelerate]; }
- (void)scrollViewWillBeginDecelerating:(UIScrollView *)view { [trace appendString:@"decelerate "]; }
- (void)scrollViewDidEndDecelerating:(UIScrollView *)view { [trace appendString:@"decelerated "]; }
- (void)scrollViewDidEndScrollingAnimation:(UIScrollView *)view
{
	took = [NSDate timeIntervalSinceReferenceDate] - measureStart;
	[trace appendString:@"animated "];
}
/* A timer of the animation's rate: it shows whether the run loop had time for frames. */
- (void)tick:(NSTimer *)timer
{
	if ([NSDate timeIntervalSinceReferenceDate] - measureStart < 0.2)
		ticks++;
}
@end

/* Waits until the condition, read on the main thread, holds; late frames and layouts only take longer. */
static void waitUntil(BOOL (^condition)(void))
{
	__block BOOL holds = NO;
	for (int i = 0; i < 200 && !holds; i++) {
		pause_(0.05);
		M(holds = condition(););
	}
}

static void runTest(void)
{
	__block UIScrollView *scroll;
	__block Scrolls *scrolls;
	M(scrolls = [Scrolls new];
	  scrolls->trace = [NSMutableString string];
	  scroll = [[UIScrollView alloc] initWithFrame:CGRectMake(20, 40, 300, 300)];
	  scroll.contentSize = CGSizeMake(300, 4000);
	  scroll.delegate = scrolls;
	  [testWindow.rootViewController.view addSubview:scroll];);
	pause_(0.5);

	/* An animated change takes its time, goes through the offsets between and then tells the delegate. */
	__block NSTimer *frames;
	M(scrolls->measureTo = 500;
	  scrolls->measureStart = [NSDate timeIntervalSinceReferenceDate];
	  [scroll setContentOffset:CGPointMake(0, 500) animated:YES]; CHECK(scroll.contentOffset.y == 0);
	  frames = [NSTimer timerWithTimeInterval:1.0 / 60 target:scrolls selector:@selector(tick:) userInfo:nil repeats:YES];
	  [[NSRunLoop mainRunLoop] addTimer:frames forMode:NSRunLoopCommonModes];);
	waitUntil(^{ return (BOOL)(scrolls->took > 0); });
	M([frames invalidate];
	  CHECK(scroll.contentOffset.y == 500); CHECK(!scrolls->strayed); CHECK(scrolls->took >= 0.25);
	  /* A run loop that had two frames early on gave the animation one; a slower one may only see its end. */
	  CHECK(scrolls->passedThrough || scrolls->ticks < 2);
	  scrolls->measureStart = 0;);
	EXPECT(scrolls->trace, @"animated ");
	M(scroll.contentOffset = CGPointZero; [scrolls->trace setString:@""];);

	const char *mode = getenv("KEYS_MODE");
	if (mode != NULL && strcmp(mode, "sway") == 0) {
		CGPoint middle = windowPoint(scroll, 100, 150);
		/* A flick decelerates to the target that the delegate was told. */
		drive(3.0, [NSString stringWithFormat:@"@finger %d %d 30", (int)middle.x, (int)middle.y]);
		EXPECT(scrolls->trace, @"begin end1 decelerate decelerated ");
		M(CHECK(scrolls->velocity > 0); /* The finger moved 60 points: what follows goes further. */
		  CHECK(scrolls->target > 90); CHECK(scroll.contentOffset.y == scrolls->target);
		  /* The time constant of Mac Catalyst, 0.2 s; that of iOS is longer. */
		  CHECK(fabs(scrolls->target - scrolls->lifted - scrolls->velocity * 200) < 1);
		  CHECK(scrolls->draggingWhileDecelerating); CHECK(!scroll.dragging););

		/* Scrolling past the top is resisted and springs back. */
		M(scroll.contentOffset = CGPointZero; [scrolls->trace setString:@""]; scrolls->lowest = 0;);
		drive(3.0, [NSString stringWithFormat:@"@finger %d %d -40", (int)middle.x, (int)middle.y]);
		EXPECT(scrolls->trace, @"begin end1 decelerate decelerated ");
		M(/* The resistance is that of Mac Catalyst; iOS lets the content go further. */
		  CHECK(scrolls->lowest < 0 && scrolls->lowest > -20); CHECK(scroll.contentOffset.y == 0););
	}

	/* The content is inset by the safe area, and content at the top stays there. */
	M(scroll.contentOffset = CGPointZero;
	  scroll.frame = testWindow.rootViewController.view.bounds;
	  /* The window system may resize the window late; the insets are those of a view that fills it. */
	  scroll.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
	  testWindow.rootViewController.additionalSafeAreaInsets = UIEdgeInsetsMake(30, 0, 20, 0););
	waitUntil(^{ return (BOOL)(scroll.adjustedContentInset.top == 30 && scroll.adjustedContentInset.bottom == 20
		&& scroll.contentOffset.y == -30); });
	M(CHECK(scroll.adjustedContentInset.top == 30); CHECK(scroll.adjustedContentInset.bottom == 20);
	  CHECK(scroll.contentOffset.y == -30););
	/* The insets follow from where the scroll view lies in its superview: say where when they are wrong. */
	M(UIView *root = testWindow.rootViewController.view;
	  if (scroll.adjustedContentInset.bottom != 20)
		  printf("window %s, root view %s, scroll view %s, inset %g/%g\n", NSStringFromCGRect(testWindow.frame).UTF8String,
			  NSStringFromCGRect(root.frame).UTF8String, NSStringFromCGRect(scroll.frame).UTF8String,
			  scroll.adjustedContentInset.top, scroll.adjustedContentInset.bottom););
	M(scroll.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;);
	M(CHECK(scroll.adjustedContentInset.top == 0); CHECK(scroll.contentOffset.y == 0););
}
