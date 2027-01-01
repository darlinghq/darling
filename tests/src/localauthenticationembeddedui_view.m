// CFLAGS: -mmacosx-version-min=12.0 -framework Foundation -framework AppKit -framework LocalAuthentication -framework LocalAuthenticationEmbeddedUI
//
// Copyright (C) 2026 Darling developers
//
// LAAuthenticationView: a view that is made for an LAContext, of the regular size unless another one is given
// (https://developer.apple.com/documentation/localauthenticationembeddedui/laauthenticationview).
// The initial values and the layout size (a quirk: a square set by two constraints) are not documented; they are what
// macOS 26.7.3 gives. Prints OK, or the failures with a non-zero exit status.
#import <LocalAuthenticationEmbeddedUI/LocalAuthenticationEmbeddedUI.h>
#include <stdio.h>

_Static_assert(__builtin_types_compatible_p(LAPresentationContext, NSWindow *), "LAPresentationContext is a window");

static int failures;

#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];

		LAContext *context = [[LAContext alloc] init];
		LAAuthenticationView *view = [[LAAuthenticationView alloc] initWithContext:context];
		CHECK([view isKindOfClass:[NSView class]]);
		CHECK(view.context == context);
		CHECK(view.controlSize == NSControlSizeRegular);

		CHECK(!view.translatesAutoresizingMaskIntoConstraints);
		CHECK(NSEqualRects(view.frame, NSZeroRect));
		CHECK(view.intrinsicContentSize.width == NSViewNoIntrinsicMetric);
		CHECK(view.intrinsicContentSize.height == NSViewNoIntrinsicMetric);
		CHECK(view.subviews.count == 0);

		const struct { NSControlSize controlSize; CGFloat side; } sizes[] = {
			{ NSControlSizeRegular, 64 }, { NSControlSizeSmall, 32 }, { NSControlSizeMini, 16 }, { NSControlSizeLarge, 128 },
			{ (NSControlSize)4, 64 }, // NSControlSizeExtraLarge, macOS 26
		};
		for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
			CGFloat side = sizes[i].side;
			LAAuthenticationView *sized = [[LAAuthenticationView alloc] initWithContext:context controlSize:sizes[i].controlSize];
			CHECK(sized.context == context);
			CHECK(sized.controlSize == sizes[i].controlSize);
			CHECK(NSEqualSizes(sized.fittingSize, NSMakeSize(side, side)));

			CHECK(sized.constraints.count == 2);
			for (NSLayoutConstraint *constraint in sized.constraints) {
				BOOL width = constraint.firstAttribute == NSLayoutAttributeWidth;
				CHECK(constraint.firstItem == sized && constraint.relation == NSLayoutRelationEqual);
				CHECK(constraint.active && constraint.priority == NSLayoutPriorityRequired && constraint.multiplier == 1);
				CHECK(width || constraint.firstAttribute == NSLayoutAttributeHeight);
				CHECK(constraint.secondItem == (width ? nil : sized));
				CHECK(constraint.secondAttribute == (width ? NSLayoutAttributeNotAnAttribute : NSLayoutAttributeWidth));
				CHECK(constraint.constant == (width ? side : 0));
			}

			NSView *superview = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 300, 300)];
			[superview addSubview:sized];
			CHECK(sized.superview == superview);
			[superview layoutSubtreeIfNeeded];
			CHECK(NSEqualRects(sized.frame, NSMakeRect(0, 0, side, side)));
			sized.frame = NSMakeRect(5, 5, 200, 100);
			CHECK(NSEqualRects(sized.frame, NSMakeRect(5, 5, 200, 100)));
			[superview layoutSubtreeIfNeeded];
			CHECK(NSEqualRects(sized.frame, NSMakeRect(5, 5, side, side)));
			[superview release];
			[sized release];
		}

		[view release];
		[context release];
	}
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
