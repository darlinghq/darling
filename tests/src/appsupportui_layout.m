// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Names of AppSupportUI, and where its stack and box views put their views.
#include "appsupportui_test.h"

static const struct {
	int axis, distribution, alignment;
	CGFloat spacing, width, height;
	CGSize own;
	CGFloat frames[3][4];
} stacks[] = {
	{ 0, 0, 0, 5, 200, 100, { 130, 30 }, { { 0, 0, 63 + THIRD, 100 }, { 68 + THIRD, 0, 83 + THIRD, 100 }, { 156 + 2 * THIRD, 0, 43 + THIRD, 100 } } },
	{ 0, 0, 1, 5, 200, 100, { 130, 30 }, { { 0, 0, 63 + THIRD, 20 }, { 68 + THIRD, 0, 83 + THIRD, 30 }, { 156 + 2 * THIRD, 0, 43 + THIRD, 10 } } },
	{ 0, 0, 2, 5, 200, 100, { 130, 30 }, { { 0, 0, 63 + THIRD, 20 }, { 68 + THIRD, 0, 83 + THIRD, 30 }, { 156 + 2 * THIRD, 0, 43 + THIRD, 10 } } },
	{ 0, 0, 3, 5, 200, 100, { 130, 30 }, { { 0, 40, 63 + THIRD, 20 }, { 68 + THIRD, 35, 83 + THIRD, 30 }, { 156 + 2 * THIRD, 45, 43 + THIRD, 10 } } },
	{ 0, 0, 4, 5, 200, 100, { 130, 30 }, { { 0, 80, 63 + THIRD, 20 }, { 68 + THIRD, 70, 83 + THIRD, 30 }, { 156 + 2 * THIRD, 90, 43 + THIRD, 10 } } },
	{ 0, 1, 0, 5, 200, 100, { 190, 30 }, { { 0, 0, 63 + THIRD, 100 }, { 68 + THIRD, 0, 63 + THIRD, 100 }, { 136 + 2 * THIRD, 0, 63 + THIRD, 100 } } },
	{ 0, 2, 0, 5, 200, 100, { 130, 30 }, { { 0, 0, 63 + THIRD, 100 }, { 68 + THIRD, 0, 95, 100 }, { 168 + THIRD, 0, 31 + 2 * THIRD, 100 } } },
	{ 0, 3, 0, 5, 200, 100, { 130, 30 }, { { 0, 0, 40, 100 }, { 80, 0, 60, 100 }, { 180, 0, 20, 100 } } },
	{ 0, 4, 0, 5, 200, 100, { 130, 30 }, { { 0, 0, 40, 100 }, { 75, 0, 60, 100 }, { 180, 0, 20, 100 } } },
	{ 1, 0, 0, 5, 200, 100, { 60, 70 }, { { 0, 0, 200, 30 }, { 0, 35, 200, 40 }, { 0, 80, 200, 20 } } },
	{ 1, 0, 3, 5, 200, 100, { 60, 70 }, { { 80, 0, 40, 30 }, { 70, 35, 60, 40 }, { 90, 80, 20, 20 } } },
	{ 1, 0, 4, 5, 200, 100, { 60, 70 }, { { 160, 0, 40, 30 }, { 140, 35, 60, 40 }, { 180, 80, 20, 20 } } },
	{ 1, 1, 0, 5, 200, 100, { 60, 100 }, { { 0, 0, 200, 30 }, { 0, 35, 200, 30 }, { 0, 70, 200, 30 } } },
	{ 1, 2, 0, 5, 200, 100, { 60, 70 }, { { 0, 0, 200, 30 }, { 0, 35, 200, 45 }, { 0, 85, 200, 15 } } },
	{ 1, 3, 0, 5, 200, 100, { 60, 70 }, { { 0, 0, 200, 20 }, { 0, 40, 200, 30 }, { 0, 90, 200, 10 } } },
	{ 1, 4, 0, 5, 200, 100, { 60, 70 }, { { 0, 0, 200, 20 }, { 0, 37.5, 200, 30 }, { 0, 90, 200, 10 } } },
	// Too little space
	{ 0, 0, 0, 5, 100, 25, { 130, 30 }, { { 0, 0, 30, 25 }, { 35, 0, 50, 25 }, { 90, 0, 10, 25 } } },
	{ 0, 1, 0, 5, 100, 25, { 190, 30 }, { { 0, 0, 30, 25 }, { 35, 0, 30, 25 }, { 70, 0, 30, 25 } } },
	{ 0, 2, 0, 5, 100, 25, { 130, 30 }, { { 0, 0, 30, 25 }, { 35, 0, 45, 25 }, { 85, 0, 15, 25 } } },
	{ 0, 3, 0, 5, 100, 25, { 130, 30 }, { { 0, 0, 30, 25 }, { 35, 0, 50, 25 }, { 90, 0, 10, 25 } } },
	{ 0, 4, 0, 5, 100, 25, { 130, 30 }, { { 0, 0, 30, 25 }, { 35, 0, 50, 25 }, { 90, 0, 10, 25 } } },
};

// The views of a box lie on top of each other. Each direction is checked alone, the other one fills.
static const struct {
	const char *setter;
	int alignment;
	CGFloat frames[3][4];
} boxAlignments[] = {
	{ "setHorizontalAlignment:", 0, { { 0, 0, 200, 100 }, { 0, 0, 200, 100 }, { 0, 0, 200, 100 } } },
	{ "setHorizontalAlignment:", 1, { { 0, 0, 40, 100 }, { 0, 0, 60, 100 }, { 0, 0, 20, 100 } } },
	{ "setHorizontalAlignment:", 3, { { 80, 0, 40, 100 }, { 70, 0, 60, 100 }, { 90, 0, 20, 100 } } },
	{ "setHorizontalAlignment:", 4, { { 160, 0, 40, 100 }, { 140, 0, 60, 100 }, { 180, 0, 20, 100 } } },
	{ "setVerticalAlignment:", 1, { { 0, 0, 200, 20 }, { 0, 0, 200, 30 }, { 0, 0, 200, 10 } } },
	{ "setVerticalAlignment:", 3, { { 0, 40, 200, 20 }, { 0, 35, 200, 30 }, { 0, 45, 200, 10 } } },
	{ "setVerticalAlignment:", 4, { { 0, 80, 200, 20 }, { 0, 70, 200, 30 }, { 0, 90, 200, 10 } } },
};

struct insets { CGFloat top, left, bottom, right; };

static void insert(id stack, id view, long index)
{
	((void (*)(id, SEL, id, long))objc_msgSend)(stack, sel_registerName("insertArrangedSubview:atIndex:"), view, index);
}

// What has to be laid out again after the first layout.
static void checkChanges(void)
{
	NSArray *views = boxes();
	id stack = make("NUIContainerStackView", views), second = [views objectAtIndex:1];
	const CGFloat all[][4] = { { 0, 0, 66 + 2 * THIRD, 100 }, { 66 + 2 * THIRD, 0, 86 + 2 * THIRD, 100 }, { 153 + THIRD, 0, 46 + 2 * THIRD, 100 } };
	checkLayout("before the changes", stack, views, 200, 100, CGSizeMake(120, 30), all);
	CALL(void, second, "setHidden:", BOOL, YES);
	checkLayout("view hidden later", stack, views, 200, 100, CGSizeMake(60, 20),
		(const CGFloat[][4]){ { 0, 0, 110, 100 }, { 66 + 2 * THIRD, 0, 86 + 2 * THIRD, 100 }, { 110, 0, 90, 100 } });
	CALL(void, second, "setHidden:", BOOL, NO);
	checkLayout("view shown again", stack, views, 200, 100, CGSizeMake(120, 30), all);

	CGSize size = CGSizeMake(80, 50);
	objc_setAssociatedObject([views objectAtIndex:0], &sizeKey, [NSValue valueWithBytes:&size objCType:@encode(CGSize)], OBJC_ASSOCIATION_RETAIN);
	GET(void, [views objectAtIndex:0], "invalidateIntrinsicContentSize");
	checkLayout("larger view", stack, views, 200, 100, CGSizeMake(160, 50),
		(const CGFloat[][4]){ { 0, 0, 93 + THIRD, 100 }, { 93 + THIRD, 0, 73 + THIRD, 100 }, { 166 + 2 * THIRD, 0, 33 + THIRD, 100 } });

	views = boxes();
	stack = make("NUIContainerStackView", views);
	insert(stack, [views objectAtIndex:0], -1);
	expect([GET(id, stack, "arrangedSubviews") indexOfObjectIdenticalTo:[views objectAtIndex:0]] == 2, "an arranged view goes to the end for the index -1");
	BOOL thrown = NO;
	@try {
		insert(stack, box(1, 1), 4);
	} @catch (NSException *exception) {
		thrown = [[exception name] isEqualToString:NSRangeException];
	}
	expect(thrown && [GET(id, stack, "arrangedSubviews") count] == 3, "a new view at an index that is too large");
	CALL(void, stack, "setArrangedSubviews:", id, nil);
	expect([GET(id, stack, "arrangedSubviews") count] == 0 && !GET(id, [views objectAtIndex:0], "superview"), "no arranged views after nil");

	const struct { CGFloat widths[3], width, origins[3]; } centered[] = {
		{ { 100, 10, 10 }, 130, { 0, 100, 120 } }, { { 10, 100, 10 }, 125, { 0, 12.5, 115 } }, { { 10, 10, 100 }, 130, { 0, 20, 30 } },
		{ { 60, 20, 20 }, 110, { 0, 60, 90 } }, { { 100, 10, 10 }, 200, { 0, 117.5, 190 } },
	};
	for (size_t i = 0; i < sizeof(centered) / sizeof(centered[0]); i++) {
		CGFloat frames[3][4], own = 0;
		NSMutableArray *different = [NSMutableArray array];
		for (int k = 0; k < 3; k++) {
			[different addObject:box(centered[i].widths[k], 10)];
			own += centered[i].widths[k];
			memcpy(frames[k], ((CGFloat[]){ centered[i].origins[k], 0, centered[i].widths[k], 50 }), sizeof(frames[k]));
		}
		stack = make("NUIContainerStackView", different);
		CALL(void, stack, "setDistribution:", long, 4);
		checkLayout("equal centering of different views", stack, different, centered[i].width, 50, CGSizeMake(own, 10), (const CGFloat(*)[4])frames);
	}

	views = [NSArray arrayWithObjects:box(0, 0), box(0, 0), nil];
	stack = make("NUIContainerStackView", views);
	CALL(void, stack, "setDistribution:", long, 2);
	checkLayout("proportional without sizes", stack, views, 100, 50, CGSizeZero, (const CGFloat[][4]){ { 0, 0, 0, 0 }, { 0, 0, 0, 0 } });
}

static void checkStacks(void)
{
	for (size_t i = 0; i < sizeof(stacks) / sizeof(stacks[0]); i++) {
		char what[100];
		snprintf(what, sizeof(what), "stack %zu (axis %d distribution %d alignment %d)", i, stacks[i].axis, stacks[i].distribution, stacks[i].alignment);
		NSArray *views = boxes();
		id stack = make("NUIContainerStackView", views);
		CALL(void, stack, "setAxis:", long, stacks[i].axis);
		CALL(void, stack, "setDistribution:", long, stacks[i].distribution);
		CALL(void, stack, "setAlignment:", long, stacks[i].alignment);
		CALL(void, stack, "setSpacing:", CGFloat, stacks[i].spacing);
		checkLayout(what, stack, views, stacks[i].width, stacks[i].height, stacks[i].own, stacks[i].frames);
	}

	NSArray *views = boxes();
	id stack = make("NUIContainerStackView", views);
	CALL(void, stack, "setSpacing:", CGFloat, 5);
	((void (*)(id, SEL, CGFloat, id))objc_msgSend)(stack, sel_registerName("setCustomSpacing:afterView:"), 20, [views objectAtIndex:0]);
	checkLayout("custom spacing", stack, views, 200, 100, CGSizeMake(145, 30),
		(const CGFloat[][4]){ { 0, 0, 58 + THIRD, 100 }, { 78 + THIRD, 0, 78 + THIRD, 100 }, { 161 + 2 * THIRD, 0, 38 + THIRD, 100 } });

	views = boxes();
	stack = make("NUIContainerStackView", views);
	CALL(void, stack, "setSpacing:", CGFloat, 5);
	CALL(void, [views objectAtIndex:1], "setHidden:", BOOL, YES);
	checkLayout("hidden view", stack, views, 200, 100, CGSizeMake(65, 20), (const CGFloat[][4]){ { 0, 0, 107.5, 100 }, { 0, 0, 0, 0 }, { 112.5, 0, 87.5, 100 } });

	views = boxes();
	stack = make("NUIContainerStackView", views);
	CALL(void, stack, "removeArrangedSubview:", id, [views objectAtIndex:0]);
	expect(GET(id, [views objectAtIndex:0], "superview") == stack, "a view that is not arranged any more stays a subview");
	checkLayout("removed view", stack, views, 200, 100, CGSizeMake(80, 30), (const CGFloat[][4]){ { 0, 0, 0, 0 }, { 0, 0, 120, 100 }, { 120, 0, 80, 100 } });
	GET(void, [views objectAtIndex:1], "removeFromSuperview");
	expect([GET(id, stack, "arrangedSubviews") count] == 1, "a view that left the stack is not arranged any more");

	views = boxes();
	stack = make("NUIContainerStackView", views);
	CALL(void, stack, "setArrangedSubviews:", id, ([NSArray arrayWithObjects:[views objectAtIndex:2], [views objectAtIndex:0], nil]));
	expect(!GET(id, [views objectAtIndex:1], "superview"), "a view that is not among the new arranged views leaves the stack");
	checkLayout("other views", stack, views, 200, 100, CGSizeMake(60, 20), (const CGFloat[][4]){ { 90, 0, 110, 100 }, { 0, 0, 0, 0 }, { 0, 0, 90, 100 } });

	views = boxes();
	stack = make("NUIContainerStackView", views);
	CALL(void, stack, "addArrangedSubview:", id, [views objectAtIndex:0]);
	checkLayout("first view added again", stack, views, 200, 100, CGSizeMake(120, 30),
		(const CGFloat[][4]){ { 133 + THIRD, 0, 66 + 2 * THIRD, 100 }, { 0, 0, 86 + 2 * THIRD, 100 }, { 86 + 2 * THIRD, 0, 46 + 2 * THIRD, 100 } });

	views = boxes();
	stack = make("NUIContainerStackView", views);
	CALL(void, stack, "setLayoutMargins:", struct insets, ((struct insets){ 1, 2, 3, 4 }));
	CALL(void, stack, "setLayoutMarginsRelativeArrangement:", BOOL, YES);
	checkLayout("margins", stack, views, 200, 100, CGSizeMake(126, 34),
		(const CGFloat[][4]){ { 2, 1, 64 + 2 * THIRD, 96 }, { 66 + 2 * THIRD, 1, 84 + 2 * THIRD, 96 }, { 151 + THIRD, 1, 44 + 2 * THIRD, 96 } });

	stack = make("NUIContainerStackView", boxes());
	CALL(void, stack, "setSpacing:", CGFloat, 5);
	const CGSize sizes[][2] = { { { 200, 100 }, { 130, 30 } }, { { 100, 25 }, { 100, 25 } }, { { 0, 0 }, { 130, 30 } } };
	for (int i = 0; i < 3; i++) {
		CGSize size = CALL(CGSize, stack, "sizeThatFits:", CGSize, sizes[i][0]);
		expect(CGSizeEqualToSize(size, sizes[i][1]), "%g x %g fits into %g x %g", size.width, size.height, sizes[i][0].width, sizes[i][0].height);
	}
	views = boxes();
	stack = make("NUIContainerStackView", views);
	expect(alignmentOf(stack, [views objectAtIndex:1], 1) == -1, "a view has no alignment of its own at first");
	setAlignment(stack, 3, [views objectAtIndex:1], 1);
	setAlignment(stack, 4, [views objectAtIndex:2], 0); // along the stack it has no effect
	checkLayout("stack with one centered view", stack, views, 200, 100, CGSizeMake(120, 30),
		(const CGFloat[][4]){ { 0, 0, 66 + 2 * THIRD, 100 }, { 66 + 2 * THIRD, 35, 86 + 2 * THIRD, 30 }, { 153 + THIRD, 0, 46 + 2 * THIRD, 100 } });
	checkLayout("empty stack", make("NUIContainerStackView", [NSArray array]), nil, 200, 100, CGSizeZero, NULL);
}

static void checkBoxes(void)
{
	for (size_t i = 0; i < sizeof(boxAlignments) / sizeof(boxAlignments[0]); i++) {
		char what[100];
		snprintf(what, sizeof(what), "box %s %d", boxAlignments[i].setter, boxAlignments[i].alignment);
		NSArray *views = boxes();
		id view = make("NUIContainerBoxView", views);
		CALL(void, view, boxAlignments[i].setter, long, boxAlignments[i].alignment);
		checkLayout(what, view, views, 200, 100, CGSizeMake(60, 30), boxAlignments[i].frames);
	}

	NSArray *views = boxes();
	id view = make("NUIContainerBoxView", views);
	setAlignment(view, 4, [views objectAtIndex:1], 0);
	setAlignment(view, 3, [views objectAtIndex:1], 1);
	checkLayout("box with one aligned view", view, views, 200, 100, CGSizeMake(60, 30),
		(const CGFloat[][4]){ { 0, 0, 200, 100 }, { 140, 35, 60, 30 }, { 0, 0, 200, 100 } });
}

static void checkNames(void *library)
{
	const struct { const char *name, *superclass; } classes[] = {
		{ "NUIContainerView", PLATFORM_VIEW },
		{ "NUIContainerStackView", "NUIContainerView" },
		{ "NUIContainerGridView", "NUIContainerView" },
		{ "NUIContainerBoxView", "NUIContainerView" },
#ifndef APPSUPPORTUI_CATALYST
		{ "NUICollectionViewContainerCell", "NSCollectionViewItem" },
#endif
	};
	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		Class class = objc_getClass(classes[i].name);
		char symbol[100];
		snprintf(symbol, sizeof(symbol), "OBJC_CLASS_$_%s", classes[i].name);
		expect(dlsym(library, symbol) == class, "%s is not exported", classes[i].name);
		const char *superclass = class ? class_getName(class_getSuperclass(class)) : "missing";
		expect(!strcmp(superclass, classes[i].superclass), "superclass of %s: %s", classes[i].name, superclass);
	}

	const struct { const char *name; int count; CGFloat value; } constants[] = {
		{ "NUIContainerViewLengthUseDefault", 1, DBL_MAX },
#ifndef APPSUPPORTUI_CATALYST
		{ "NUIContainerViewLengthNoBaseline", 1, DBL_MIN },
		{ "NUIContainerViewSizeUseDefault", 2, DBL_MAX },
		{ "NUIContainerViewSizeUnbounded", 2, DBL_MAX },
#endif
	};
	for (size_t i = 0; i < sizeof(constants) / sizeof(constants[0]); i++) {
		const CGFloat *value = dlsym(library, constants[i].name);
		expect(value && value[0] == constants[i].value && value[constants[i].count - 1] == constants[i].value, "value of %s", constants[i].name);
	}
}

// The base class leaves the size and the layout to its subclasses.
static void checkBaseClass(void)
{
	NSString *reason = nil;
	@try {
		GET(CGSize, make("NUIContainerView", [NSArray array]), "intrinsicContentSize");
	} @catch (NSException *exception) {
		reason = [exception reason];
	}
	expect([reason isEqualToString:@"-[NUIContainerView calculateArrangedSizeFittingSize:] not implemented."], "exception: %s",
		reason ? [reason UTF8String] : "none");
}

#ifdef APPSUPPORTUI_CATALYST
// A view like a label: 100 x 10, and higher when it gets less width.
static CGSize wrappedSize(id self, SEL selector, CGSize limit)
{
	return limit.width > 0 && limit.width < 100 ? CGSizeMake(limit.width, 1000 / limit.width) : CGSizeMake(100, 10);
}

static NSArray *wrappingBoxes(void)
{
	static Class class;
	if (!class) {
		class = objc_allocateClassPair([box(1, 1) class], "TestWrappingBox", 0);
		class_addMethod(class, sel_registerName("sizeThatFits:"), (IMP)wrappedSize, "{CGSize=dd}@:{CGSize=dd}");
		objc_registerClassPair(class);
	}
	id view = box(100, 10);
	object_setClass(view, class);
	return [NSArray arrayWithObjects:view, box(40, 20), nil];
}

static void checkWrapping(void)
{
	NSArray *views = wrappingBoxes();
	id view = make("NUIContainerStackView", views);
	CALL(void, view, "setSpacing:", CGFloat, 4);
	CALL(void, view, "setAlignment:", long, 1);
	checkLayout("narrow row with text", view, views, 104, 100, CGSizeMake(144, 20), (const CGFloat[][4]){ { 0, 0, 80, 12.5 }, { 84, 0, 20, 20 } });

	views = wrappingBoxes();
	view = make("NUIContainerStackView", views);
	CALL(void, view, "setSpacing:", CGFloat, 4);
	CALL(void, view, "setAxis:", long, 1);
	checkLayout("narrow column with text", view, views, 50, 100, CGSizeMake(100, 34), (const CGFloat[][4]){ { 0, 0, 50, 48 }, { 0, 52, 50, 48 } });
	CGSize size = CALL(CGSize, view, "sizeThatFits:", CGSize, CGSizeMake(50, 0));
	expect(CGSizeEqualToSize(size, CGSizeMake(50, 44)), "narrow column with text: fits in %g x %g", size.width, size.height);

	views = wrappingBoxes();
	view = make("NUIContainerBoxView", views);
	CALL(void, view, "setVerticalAlignment:", long, 1);
	checkLayout("narrow box with text", view, views, 50, 100, CGSizeMake(100, 20), (const CGFloat[][4]){ { 0, 0, 50, 20 }, { 0, 0, 50, 20 } });

	views = wrappingBoxes();
	view = make("NUIContainerGridView", [NSArray array]);
	CALL(id, view, "addRowWithArrangedSubviews:", id, views);
	checkLayout("narrow grid with text", view, views, 106, 100, CGSizeMake(146, 20), (const CGFloat[][4]){ { 0, 0, 80, 12.5 }, { 86, 0, 20, 20 } });
}
#endif

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	void *library = loadFramework();
	if (!library) return 1;
	checkNames(library);
	if (!failures) {
		checkStacks();
		checkChanges();
		checkBoxes();
		checkBaseClass();
#ifdef APPSUPPORTUI_CATALYST
		checkWrapping();
#endif
	}
	puts(failures ? "FAILED" : "PASS");
	[pool release];
	return failures != 0;
}
