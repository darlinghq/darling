// Copyright (C) 2026 Lubos Dolezel
//
// CGRectIntersection: the null rectangle for rectangles that do not intersect (documented), and the observed results for the
// cases the documentation does not cover. The expected values were observed on macOS 10.14.4 (i386 and x86_64) and on
// macOS 26.7.3 (x86_64). Build for x86_64 and i386.
#include <CoreGraphics/CoreGraphics.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int is(CGRect r, double x, double y, double w, double h)
{
	return !CGRectIsNull(r) && r.origin.x == x && r.origin.y == y && r.size.width == w && r.size.height == h;
}

static void test_disjoint_is_null(void)
{
	CGRect r = CGRectIntersection(CGRectMake(0, 0, 100, 100), CGRectMake(200, 200, 10, 10));
	CHECK(CGRectIsNull(r));
	CHECK(CGRectIsNull(CGRectIntersection(CGRectMake(16448, 16453, 512, 342), CGRectMake(0, 0, 1280, 1024))));
	CHECK(CGRectIsNull(CGRectIntersection(CGRectMake(-500, -500, 100, 100), CGRectMake(0, 0, 100, 100))));
}

static void test_overlap(void)
{
	CHECK(is(CGRectIntersection(CGRectMake(0, 0, 100, 100), CGRectMake(50, 50, 100, 100)), 50, 50, 50, 50));
	CHECK(is(CGRectIntersection(CGRectMake(0, 0, 100, 100), CGRectMake(10, 20, 30, 40)), 10, 20, 30, 40));
}

static void test_null_and_infinite(void)
{
	CHECK(CGRectIsNull(CGRectIntersection(CGRectNull, CGRectMake(50, 50, 100, 100))));
	CHECK(CGRectIsNull(CGRectIntersection(CGRectMake(50, 50, 100, 100), CGRectNull)));
	CHECK(is(CGRectIntersection(CGRectInfinite, CGRectMake(50, 50, 100, 100)), 50, 50, 100, 100));
}

static void test_standardized(void)
{
	CHECK(is(CGRectIntersection(CGRectMake(100, 0, -100, 100), CGRectMake(50, 50, 100, 100)), 50, 50, 50, 50));
	CHECK(is(CGRectIntersection(CGRectMake(100, 100, -100, -100), CGRectMake(50, 50, 100, 100)), 50, 50, 50, 50));
}

// test_quirk_rect_intersection_touching: the pinned QUIRK of CGRectIntersection in CGGeometry.m
static void test_quirk_rect_intersection_touching(void)
{
	CHECK(is(CGRectIntersection(CGRectMake(0, 0, 100, 100), CGRectMake(100, 0, 10, 10)), 100, 0, 0, 10));
	CHECK(is(CGRectIntersection(CGRectMake(0, 0, 100, 100), CGRectMake(0, 100, 10, 10)), 0, 100, 10, 0));
	CHECK(is(CGRectIntersection(CGRectMake(0, 0, 100, 100), CGRectMake(100, 100, 10, 10)), 100, 100, 0, 0));
	CHECK(is(CGRectIntersection(CGRectMake(0, 0, 100, 100), CGRectMake(10, 10, 0, 0)), 10, 10, 0, 0));
	CHECK(CGRectIsNull(CGRectIntersection(CGRectMake(0, 0, 100, 100), CGRectMake(200, 200, 0, 0))));
}

int main(void)
{
	test_disjoint_is_null();
	test_overlap();
	test_null_and_infinite();
	test_standardized();
	test_quirk_rect_intersection_touching();
	if (g_failures) {
		printf("%d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
