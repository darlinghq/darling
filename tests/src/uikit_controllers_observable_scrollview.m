// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Private -[UIViewController _setObservableScrollView:forEdges:] method:
// selector registration, subclass inheritance, encoding, UIKitCore IMP origin,
// single-edge, multi-edge, UIRectEdgeAll, UIRectEdgeNone, and nil clearing.

#import <UIKit/UIKit.h>
#ifdef DARLING
#include <dlfcn.h>
#endif
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface UIViewController (TestObservableScrollView)
- (void)_setObservableScrollView:(nullable UIScrollView *)scrollView forEdges:(UIRectEdge)edges;
@end

@interface TestObservableVC : UIViewController
@end

@implementation TestObservableVC
@end

static int failures = 0;

static void expect(int cond, const char *what)
{
	printf("%s: %s\n", cond ? "ok" : "FAIL", what);
	if (!cond) failures++;
}

int main(void)
{
	@autoreleasepool {
		SEL sel = @selector(_setObservableScrollView:forEdges:);
		expect([UIViewController instancesRespondToSelector:sel], "UIViewController responds to _setObservableScrollView:forEdges:");
		expect([TestObservableVC instancesRespondToSelector:sel], "subclass inherits _setObservableScrollView:forEdges:");

		Method m = class_getInstanceMethod([UIViewController class], sel);
		expect(m != NULL, "instance method registered");
		if (m) {
			char ret[16] = {0}, arg0[16] = {0}, arg1[16] = {0};
			method_getReturnType(m, ret, sizeof(ret));
			method_getArgumentType(m, 2, arg0, sizeof(arg0));
			method_getArgumentType(m, 3, arg1, sizeof(arg1));
			expect(strcmp(ret, @encode(void)) == 0, "returns void");
			expect(method_getNumberOfArguments(m) == 4, "takes 2 explicit args");
			expect(strcmp(arg0, @encode(id)) == 0, "arg 0 is id");
			expect(strcmp(arg1, @encode(UIRectEdge)) == 0, "arg 1 is UIRectEdge");
#ifdef DARLING
			Method ref = class_getInstanceMethod([UIViewController class], @selector(setContentScrollView:forEdge:));
			Dl_info mInfo = {0}, refInfo = {0};
			expect(ref != NULL
				&& dladdr((const void *)method_getImplementation(m), &mInfo) != 0
				&& dladdr((const void *)method_getImplementation(ref), &refInfo) != 0
				&& mInfo.dli_fbase == refInfo.dli_fbase,
				"_setObservableScrollView:forEdges: IMP originates in UIKitCore");
#endif
		}

		if ([UIViewController instancesRespondToSelector:sel]) {
			TestObservableVC *vc = [[TestObservableVC alloc] init];
			UIScrollView *sv1 = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
			UIScrollView *sv2 = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];

			// UIRectEdgeNone and unknown high bits are no-ops
			[vc _setObservableScrollView:sv1 forEdges:UIRectEdgeNone];
			[vc _setObservableScrollView:sv1 forEdges:(UIRectEdge)(1u << 12)];
#ifdef DARLING
			// Unmeasured on macOS: Darling fans out _setObservableScrollView:forEdges: into setContentScrollView:forEdge:.
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeTop] == nil, "UIRectEdgeNone/high bit leaves top nil");
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeBottom] == nil, "UIRectEdgeNone/high bit leaves bottom nil");
#endif

			// Single edge
			[vc _setObservableScrollView:sv1 forEdges:UIRectEdgeTop];
#ifdef DARLING
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeTop] == sv1, "UIRectEdgeTop sets top");
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeBottom] == nil, "UIRectEdgeTop leaves bottom nil");
#endif

			// Multi-edge mask
			[vc _setObservableScrollView:sv2 forEdges:(UIRectEdgeBottom | UIRectEdgeRight)];
#ifdef DARLING
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeTop] == sv1, "multi-edge keeps top");
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeBottom] == sv2, "multi-edge sets bottom");
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeTrailing] == sv2, "multi-edge sets trailing");
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeLeading] == nil, "multi-edge leaves leading nil");
#endif

			// UIRectEdgeAll
			[vc _setObservableScrollView:sv1 forEdges:UIRectEdgeAll];
#ifdef DARLING
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeTop] == sv1, "All sets top");
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeLeading] == sv1, "All sets leading");
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeBottom] == sv1, "All sets bottom");
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeTrailing] == sv1, "All sets trailing");
#endif

			// Partial clear with nil
			[vc _setObservableScrollView:nil forEdges:(UIRectEdgeTop | UIRectEdgeLeft)];
#ifdef DARLING
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeTop] == nil, "nil clears top");
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeLeading] == nil, "nil clears leading");
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeBottom] == sv1, "nil preserves bottom");
			expect([vc contentScrollViewForEdge:NSDirectionalRectEdgeTrailing] == sv1, "nil preserves trailing");
#endif
		}

		printf("%s\n", failures == 0 ? "PASS" : "FAILED");
		fflush(stdout);
		return failures == 0 ? 0 : 1;
	}
}
