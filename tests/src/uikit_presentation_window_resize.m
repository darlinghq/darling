/* Copyright (C) 2026 Lubos Dolezel
 *
 * A presented view controller's view follows its window: after the window
 * changes size, a full-screen or over-full-screen presentation covers the new
 * bounds and a form sheet is centered in them again.  The presentation also
 * completes when it starts right after the window is shown, before the window
 * system has configured the window, and the presented view takes the window's
 * size also when the window changes size before the presentation completes: it
 * has it, laid out, by the time of -viewDidAppear:.
 * A sheet is a window of its own on a Mac, so nothing in it is drawn outside it,
 * even by views that do not clip.
 * Needs a display. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

/* Remembers the size its view was laid out for when it appeared. */
@interface Presented : UIViewController
@property (nonatomic) CGSize laidOut, appeared;
@end
@implementation Presented
- (void)viewDidLayoutSubviews { [super viewDidLayoutSubviews]; _laidOut = self.view.bounds.size; }
- (void)viewDidAppear:(BOOL)animated { [super viewDidAppear:animated]; _appeared = _laidOut; }
@end

static void Spin(NSTimeInterval seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

/* The red part of the pixel at point, as the window's layers draw it. */
static int RedAt(UIWindow *window, CGPoint point)
{
	uint8_t pixel[4] = {0};
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixel, 1, 1, 8, 4, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGContextTranslateCTM(context, -point.x, -point.y);
	[window.layer renderInContext:context];
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return pixel[0];
}

static int CheckSheetClips(void)
{
	UIWindowScene *scene = [[UIWindowScene alloc] initWithSession:(id)nil connectionOptions:(id)nil];
	UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 900, 700)];
	window.windowScene = scene;
	window.rootViewController = [[UIViewController alloc] init];
	[window makeKeyAndVisible];
	Spin(0.2);
	UIViewController *modal = [[UIViewController alloc] init];
	modal.modalPresentationStyle = UIModalPresentationFormSheet;
	modal.preferredContentSize = CGSizeMake(200, 200);
	UIView *tall = [[UIView alloc] initWithFrame:CGRectMake(50, 50, 100, 400)];
	tall.backgroundColor = [UIColor colorWithRed:1 green:0 blue:0 alpha:1];
	[modal.view addSubview:tall];
	[window.rootViewController presentViewController:modal animated:NO completion:nil];
	Spin(0.3);
	CGRect card = [modal.view convertRect:modal.view.bounds toView:window];
	CGPoint inside = CGPointMake(CGRectGetMidX(card), CGRectGetMaxY(card) - 10);
	CGPoint below = CGPointMake(CGRectGetMidX(card), CGRectGetMaxY(card) + 10);
	CHECK(RedAt(window, inside) == 255);
	CHECK(RedAt(window, below) < 255);
	CHECK(!modal.view.clipsToBounds);
	[modal dismissViewControllerAnimated:NO completion:nil];
	Spin(0.1);
	window.hidden = YES;
	return 0;
}

int main(void)
{
	@autoreleasepool {
		UIModalPresentationStyle styles[] = { UIModalPresentationFullScreen, UIModalPresentationOverFullScreen, UIModalPresentationFormSheet };
		for (int i = 0; i < 3; i++) {
			for (int variant = 0; variant < 8; variant++) {
				BOOL animated = variant & 1, early = (variant & 2) != 0, during = (variant & 4) != 0;
				UIWindowScene *scene = [[UIWindowScene alloc] initWithSession:(id)nil connectionOptions:(id)nil];
				UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 900, 700)];
				window.windowScene = scene;
				window.rootViewController = [[UIViewController alloc] init];
				[window makeKeyAndVisible];
				if (!early)
					Spin(0.2);
				Presented *modal = [[Presented alloc] init];
				modal.modalPresentationStyle = styles[i];
				__block BOOL presented = NO;
				[window.rootViewController presentViewController:modal animated:animated completion:^{ presented = YES; }];
				if (during) {
					/* Before the transition completes. */
					window.frame = CGRectMake(0, 0, 600, 500);
					[window layoutIfNeeded];
				}
				for (int n = 0; n < 60 && !presented; n++)
					Spin(0.05);
				if (!presented)
					fprintf(stderr, "style %d animated %d early %d during %d: not presented\n", (int)styles[i], animated, early, during);
				CHECK(presented);
				if (during && styles[i] != UIModalPresentationFormSheet)
					CHECK(CGSizeEqualToSize(modal.appeared, CGSizeMake(600, 500)));

				window.frame = CGRectMake(0, 0, 600, 500);
				[window layoutIfNeeded];
				Spin(0.1);
				UIView *container = modal.presentationController.containerView;
				CHECK(container != nil);
				CHECK(CGRectEqualToRect(container.bounds, CGRectMake(0, 0, 600, 500)));
				CGRect frame = [modal.view convertRect:modal.view.bounds toView:container];
				if (styles[i] == UIModalPresentationFormSheet) {
					CHECK(CGRectGetMaxX(frame) <= 600 && CGRectGetMaxY(frame) <= 500);
					CHECK(CGRectGetMidX(frame) == 300 && CGRectGetMidY(frame) == 250);
				} else {
					CHECK(CGRectEqualToRect(frame, CGRectMake(0, 0, 600, 500)));
				}
				[modal dismissViewControllerAnimated:NO completion:nil];
				Spin(0.1);
				window.hidden = YES;
			}
		}
	}
	@autoreleasepool {
		if (CheckSheetClips())
			return 1;
	}
	printf("OK: presentation follows window size\n");
	return 0;
}
