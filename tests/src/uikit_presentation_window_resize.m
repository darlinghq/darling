/* Copyright (C) 2026 Lubos Dolezel
 *
 * A presented view controller's view follows its window: after the window
 * changes size, a full-screen or over-full-screen presentation covers the new
 * bounds and a form sheet is centered in them again.  The presentation also
 * completes when it starts right after the window is shown, before the window
 * system has configured the window, and the presented view takes the window's
 * size also when the window changes size before the presentation completes.
 * Needs a display. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static void Spin(NSTimeInterval seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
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
				UIViewController *modal = [[UIViewController alloc] init];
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

				window.frame = CGRectMake(0, 0, 600, 500);
				[window layoutIfNeeded];
				Spin(0.1);
				UIView *container = modal.view.superview;
				CHECK(container != nil);
				CHECK(CGRectEqualToRect(container.bounds, CGRectMake(0, 0, 600, 500)));
				CGRect frame = modal.view.frame;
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
	printf("OK: presentation follows window size\n");
	return 0;
}
