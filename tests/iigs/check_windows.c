// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Event Manager and the Window Manager on the classic screen over guest memory. The visible regions are compared point by point with
// windows that are plain rectangles in a list, and what the program draws with pixels of the screen.
#include "classic_desk.h"

#define EVENT (DATA + 0x40)
#define LIST (DATA + 0x100)
#define COUNTER (DATA + 0x200)
#define ROUTINE 0x025000u
#define TITLE_AT (DATA + 0x280)

/* The parameter list as volume 2 has it, with the place given */
static uint32_t list_for(uint16_t frame, int top, int left, int bottom, int right, uint32_t plane)
{
	memset(m.memory->ram + LIST, 0, 78);
	put(LIST, 2, 78);
	put(LIST + 2, 2, frame);
	put(LIST + 4, 4, TITLE_AT);
	put(LIST + 8, 4, 0x12345678);
	WORDS(LIST + 62, top, left, bottom, right);
	put(LIST + 70, 4, plane);
	return LIST;
}

/* The visible region of a window in screen coordinates */
static void visible_of(uint32_t window, RgnHandle region)
{
	if (!iigs_get_region(&qd, get_long(window + PORT_VIS), region))
		SetEmptyRgn(region);
	OffsetRgn(region, (short)-get_word(window + PORT_BOUNDS + 2), (short)-get_word(window + PORT_BOUNDS));
}

struct model {
	uint32_t window;
	int top, left, bottom, right;
	bool shown;
};

/* Titled windows of Darling's classic screen: 19 lines above, a line around and the shadow. Only points well inside or outside are
   asked, so the frame's own shape is not repeated here. */
static bool covers(const struct model *model, int x, int y, int grow)
{
	return model->shown && x >= model->left - grow && x < model->right + grow &&
		y >= model->top - (grow > 0 ? 16 + grow : 0) && y < model->bottom + grow;
}

static unsigned seed = 99;

static int random_below(int limit)
{
	seed = seed * 1103515245u + 12345u;
	return (int)(seed >> 16) % limit;
}

static void regions(void)
{
	struct model order[5]; /* from the front */
	RgnHandle region = NewRgn();
	for (unsigned i = 0; i < 5; ++i) {
		struct model new = {.top = 42 + (random_below(60)), .left = 5 + (random_below(150)), .shown = true};
		new.bottom = new.top + 20 + (random_below(60));
		new.right = new.left + 40 + (random_below(100));
		new.window = TOOL(0x090e, list_for(0xc0a0, new.top, new.left, new.bottom, new.right, 0xffffffff));
		CHECK(!tool_error && new.window);
		memmove(order + 1, order, i * sizeof(*order));
		order[0] = new;
	}
	for (unsigned round = 0; round < 60; ++round) {
		unsigned at = (unsigned)random_below(5), action = (unsigned)random_below(6);
		struct model model = order[at];
		switch (action) {
		case 0:
			TOOL(0x110e, model.window);
			memmove(order + 1, order, at * sizeof(*order));
			order[0] = model;
			break;
		case 1:
			TOOL(0x140e, 0xfffffffe, model.window);
			memmove(order + at, order + at + 1, (4 - at) * sizeof(*order));
			order[4] = model;
			break;
		case 2: {
			int x = 5 + (random_below(150)), y = 42 + (random_below(70));
			TOOL(0x190e, (uint16_t)x, (uint16_t)y, model.window);
			order[at].right += x - model.left;
			order[at].bottom += y - model.top;
			order[at].left = x;
			order[at].top = y;
			break;
		}
		case 3: {
			int width = 40 + (random_below(100)), height = 20 + (random_below(50));
			TOOL(0x1c0e, (uint32_t)width, (uint32_t)height, model.window);
			order[at].right = model.left + width;
			order[at].bottom = model.top + height;
			break;
		}
		case 4:
			TOOL(0x230e, model.shown ? 0 : 1, model.window);
			order[at].shown = !model.shown;
			break;
		case 5:
			TOOL(0x240e, model.window);
			memmove(order + 1, order, at * sizeof(*order));
			order[0] = model;
			break;
		}
		/* the list and the order */
		uint32_t next = TOOL(0x520e), front = 0;
		for (unsigned i = 0; i < 5; ++i) {
			if (next != order[i].window) {
				fprintf(stderr, "round %u, action %u of window %u: another order at %u\n", round, action, at, i);
				exit(1);
			}
			if (!front && order[i].shown)
				front = order[i].window;
			CHECK(((TOOL(0x2c0e, next) & 0x20) != 0) == order[i].shown);
			CHECK(get_long(next - 4) == (i < 4 ? order[i + 1].window : 0));
			next = TOOL(0x2a0e, next);
		}
		CHECK(!next && TOOL(0x150e) == front);
		for (unsigned i = 0; i < 5; ++i) {
			visible_of(order[i].window, region);
			unsigned wrong = 0;
			for (int y = 0; y < 200; ++y)
				for (int x = 0; x < 320; ++x) {
					bool inside = covers(&order[i], x, y, 0) && y >= 20, surely = inside, never = !inside;
					for (unsigned k = 0; k < i; ++k) {
						surely = surely && !covers(&order[k], x, y, 5);
						never = never || covers(&order[k], x, y, 0);
					}
					bool in = PtInRgn((Point){(short)y, (short)x}, region);
					wrong += (surely && !in) || (never && in);
				}
			if (wrong)
				fprintf(stderr, "round %u action %u window %u: %u points\n", round, action, i, wrong);
			CHECK(!wrong);
			CHECK(get_word(order[i].window + PORT_RECT + 4) == order[i].bottom - order[i].top &&
				get_word(order[i].window + PORT_RECT + 6) == order[i].right - order[i].left && !get_word(order[i].window + PORT_RECT));
		}
	}
	for (unsigned i = 0; i < 5; ++i)
		TOOL(0x0b0e, order[i].window);
	CHECK(TOOL(0x520e) == 0 && TOOL(0x150e) == 0);
	DisposeRgn(region);
}

static void drain(void)
{
	for (unsigned i = 0; i < 20 && TOOL(0x0a06, 0xffff, EVENT); ++i)
		if (get_word(EVENT) == 6) {
			TOOL(0x1e0e, get_long(EVENT + 2));
			TOOL(0x1f0e, get_long(EVENT + 2));
		}
}

/* What a program draws with its own QuickDraw stays in the window that shows it. */
static void drawing(void)
{
	uint32_t back = TOOL(0x090e, list_for(0x80a0, 60, 20, 160, 200, 0xffffffff));
	uint32_t front = TOOL(0x090e, list_for(0x80a0, 100, 100, 180, 280, 0xffffffff));
	uint16_t white = desk_width == 640 ? 3 : 15;
	drain();
	TOOL(0x1b04, back);
	TOOL(0x3604, 0); /* SetSolidPenPat */
	TOOL(0x5404, rectangle_at(10, 10, 90, 170));
	TOOL(0x0a06, 0xffff, EVENT);
	CHECK(pixel_of(30, 70) == 0 && pixel_of(90, 140) == 0 && pixel_of(25, 65) == white);
	CHECK(pixel_of(150, 110) == white);     /* the window in front is not drawn on */
	TOOL(0x190e, 30, 80, back);             /* and the pixels go with the window */
	TOOL(0x0a06, 0xffff, EVENT);
	CHECK(pixel_of(40, 90) == 0 && pixel_of(35, 85) == white && pixel_of(150, 110) == white);
	TOOL(0x5404, rectangle_at(0, 0, 5, 5));  /* the port has moved too */
	CHECK(pixel_of(30, 80) == 0 && pixel_of(34, 84) == 0 && pixel_of(35, 85) == white);

	/* What was covered comes with an update for that part only. */
	drain();
	TOOL(0x120e, front);
	bool found = false;
	for (unsigned i = 0; i < 5 && !found; ++i)
		found = TOOL(0x0a06, 0x40, EVENT) && get_long(EVENT + 2) == back;
	CHECK(found);
	RgnHandle region = NewRgn();
	TOOL(0x1e0e, back);
	visible_of(back, region);
	CHECK(!EmptyRgn(region) && !PtInRgn((Point){90, 40}, region) && PtInRgn((Point){150, 180}, region));
	TOOL(0x5404, rectangle_at(0, 0, 100, 180));
	CHECK(pixel_of(35, 92) == white && pixel_of(180, 150) == 0);
	TOOL(0x1f0e, back);
	visible_of(back, region);
	CHECK(PtInRgn((Point){90, 40}, region) && PtInRgn((Point){150, 180}, region));
	CHECK(TOOL(0x0a06, 0x40, EVENT) == 0);
	/* InvalRect and ValidRect are in the port's coordinates. */
	TOOL(0x3a0e, rectangle_at(10, 20, 30, 40));
	CHECK(get_word(DATA) == 90 && get_word(DATA + 2) == 50 && get_word(DATA + 4) == 110 && get_word(DATA + 6) == 70); /* global now */
	CHECK(TOOL(0x0b06, 0x40, EVENT) && get_long(EVENT + 2) == back);
	CHECK(TOOL(0x0a0e, EVENT) == 0xffff && get_word(EVENT) == 6);
	iigs_get_region(&qd, TOOL(0x300e, back), region);
	Rect box;
	GetRegionBounds(region, &box);
	CHECK(box.top == 90 && box.left == 50 && box.bottom == 110 && box.right == 70);
	TOOL(0x3c0e, rectangle_at(0, 0, 100, 100));
	CHECK(TOOL(0x0b06, 0x40, EVENT) == 0);
	TOOL(0x130e, front);
	CHECK(TOOL(0x150e) == back || TOOL(0x150e) == front);
	TOOL(0x0b0e, front);
	TOOL(0x0b0e, back);
	DisposeRgn(region);
}

/* A title in a handle belongs to the window from then on (Toolbox Reference 3, 52-5). */
static void titles(void)
{
	uint32_t window = TOOL(0x090e, list_for(0x80a0, 60, 20, 130, 180, 0xffffffff)), handle[2];
	Str255 name;
	struct iigs_mm_block block;
	for (unsigned i = 0; i < 2; ++i) {
		CHECK(!iigs_mm_allocate(m.mm, 8, m.id, 0, 0, &handle[i]) && iigs_mm_info(m.mm, handle[i], &block));
		iigs_guest_write(m.memory, block.address, i ? "\5 Two " : "\5 One ", 6);
		TOOL(0x0d0e, handle[i] | 0x80000000, window);
		GetWTitle(FrontWindow(), name);
		CHECK(!tool_error && TOOL(0x0e0e, window) == (handle[i] | 0x80000000) && !memcmp(name, i ? "\5 Two " : "\5 One ", 6));
	}
	CHECK(!iigs_mm_info(m.mm, handle[0], &block) && iigs_mm_info(m.mm, handle[1], &block));
	TOOL(0x0d0e, TITLE_AT, window);
	CHECK(!iigs_mm_info(m.mm, handle[1], &block) && TOOL(0x0e0e, window) == TITLE_AT);
	/* the colors of the frame: of a window, and of the windows that come (figure 25-20) */
	WORDS(DATA, 1, 2, 3, 4, 5);
	TOOL(0x0f0e, DATA, 0);
	uint32_t other = TOOL(0x090e, list_for(0x80a0, 60, 20, 130, 180, 0xffffffff));
	TOOL(0x100e, DATA + 0x20, other);
	CHECK(get_word(DATA + 0x20) == 1 && get_word(DATA + 0x28) == 5);
	TOOL(0x100e, DATA + 0x20, window);
	CHECK(get_word(DATA + 0x20) != 1);
	TOOL(0x0f0e, 0, 0);
	TOOL(0x0b0e, other);
	TOOL(0x0b0e, window);
}

static void values(void)
{
	TOOL(0x090e, list_for(0x80a0, 60, 20, 160, 200, 0xffffffff) + 1);
	CHECK(tool_error == 0x0e01);
	uint32_t window = TOOL(0x090e, list_for(0xdda0, 60, 20, 130, 180, 0xffffffff));
	CHECK(window && get_word(window - 4 + 0xd2) != 0 && (TOOL(0x2c0e, window) & 0xdda0) == 0xdda0);
	CHECK(TOOL(0x290e, window) == 0x12345678 && TOOL(0x0e0e, window) == TITLE_AT && TOOL(0x2b0e, window) == 0);
	TOOL(0x280e, 0xcafe, window);
	CHECK(TOOL(0x290e, window) == 0xcafe);
	TOOL(0x410e, 300, 500, window);
	TOOL(0x450e, 5, 7, window);
	TOOL(0x470e, 50, 70, window);
	TOOL(0x430e, 200, 100, window);
	CHECK(TOOL(0x400e, window) == (300u << 16 | 500) && TOOL(0x440e, window) == (5u << 16 | 7) && TOOL(0x460e, window) == (50u << 16 | 70) &&
		TOOL(0x420e, window) == (200u << 16 | 100));
	/* SetDataSize gives no update. */
	TOOL(0x1e0e, window);
	TOOL(0x1f0e, window);
	TOOL(0x410e, 301, 501, window);
	CHECK(!TOOL(0x0b06, 0x40, EVENT));
	TOOL(0x410e, 300, 500, window);
	TOOL(0x3f0e, 12, 34, window);
	CHECK(TOOL(0x3e0e, window) == (12u << 16 | 34));
	TOOL(0x4d0e, window);
	CHECK(TOOL(0x1c04) == window && get_word(window + PORT_RECT) == 34 && get_word(window + PORT_RECT + 2) == 12 &&
		get_word(window + PORT_BOUNDS) == 34 - 60 && get_word(window + PORT_BOUNDS + 2) == 12 - 20);
	TOOL(0x2304, 0, 0);
	/* the parts */
	static const struct { int x, y, want; } points[] = {{100, 5, 0x11}, {300, 190, 0x10}, {100, 90, 0x13}, {100, 45, 0x14}, {190, 90, 0x1b},
		{100, 138, 0x1b}, {188, 138, 0x15}};
	for (unsigned i = 0; i < sizeof(points) / sizeof(*points); ++i) {
		uint32_t part = TOOL(0x170e, EVENT, (uint32_t)points[i].x, (uint32_t)points[i].y);
		if ((int)part != points[i].want)
			fprintf(stderr, "point %d,%d: part %02x\n", points[i].x, points[i].y, part);
		CHECK((int)part == points[i].want && get_long(EVENT) == (i < 2 ? 0 : window));
	}
	/* zoom and back; the zoom rectangle of the list is empty, so the whole screen */
	TOOL(0x270e, window);
	CHECK((TOOL(0x2c0e, window) & 2) && get_word(window + PORT_RECT + 4) > 120);
	TOOL(0x270e, window);
	CHECK(!(TOOL(0x2c0e, window) & 2) && get_word(window + PORT_RECT + 4) == 70 && get_word(window + PORT_RECT + 6) == 160 &&
		get_word(window + PORT_BOUNDS) == -60);
	/* SetZoomRect makes the place that a zoomed window has its normal one (Toolbox Reference 3, appendix F), and so does moving it. */
	TOOL(0x270e, window);
	TOOL(0x380e, rectangle_at(50, 40, 90, 140), window);
	CHECK(!(TOOL(0x2c0e, window) & 2) && get_word(window + PORT_RECT + 4) > 120);
	TOOL(0x270e, window);
	CHECK((TOOL(0x2c0e, window) & 2) && get_word(window + PORT_RECT + 4) == 40 && get_word(window + PORT_RECT + 6) == 100);
	TOOL(0x190e, 60, 70, window);
	CHECK(!(TOOL(0x2c0e, window) & 2) && get_word(TOOL(0x370e, window)) == 50);
	TOOL(0x270e, window);
	CHECK((TOOL(0x2c0e, window) & 2) && get_word(window + PORT_BOUNDS) == -50);
	WORDS(DATA, 70, 30, 100, 90);
	TOOL(0x5c0e, 0, DATA, window);
	CHECK(get_word(window + PORT_RECT + 4) == 30 && get_word(window + PORT_RECT + 6) == 60 && get_word(window + PORT_BOUNDS + 2) == -30);
	CHECK(TOOL(0x210e, 500, 3, rectangle_at(10, 20, 30, 40)) == (39u << 16 | 10) && TOOL(0x210e, 40, 30, DATA) == (39u << 16 | 29));
	/* calls with a window that is none */
	static const uint16_t numbers[] = {0x110e, 0x120e, 0x1e0e, 0x1f0e, 0x0b0e, 0x270e, 0x290e, 0x2a0e, 0x4d0e, 0x4b0e};
	for (unsigned i = 0; i < sizeof(numbers) / sizeof(*numbers); ++i)
		CHECK(TOOL(numbers[i], 0x4242) == 0 && !tool_error);
	TOOL(0x0b0e, window);
	titles();
	/* the desk */
	uint32_t desk = TOOL(0x0c0e, 2, 0);
	CHECK(desk && get_word(get_long(desk) + 2) == 20 && get_word(get_long(desk) + 6) == 200);
	/* a record in memory of the program */
	uint32_t list = list_for(0x80a0, 60, 20, 160, 200, 0xffffffff);
	put(list + 74, 4, 0x026000);
	CHECK(TOOL(0x090e, list) == 0x026004 && !(TOOL(0x2c0e, 0x026004) & 4));
	TOOL(0x0b0e, 0x026004);
}

/* A routine of the program: it counts, and paints the rectangle at DATA + 0x20 */
static void routine(void)
{
	static const uint8_t code[] = {
		0xaf, COUNTER & 0xff, COUNTER >> 8 & 0xff, COUNTER >> 16, 0x1a, 0x8f, COUNTER & 0xff, COUNTER >> 8 & 0xff, COUNTER >> 16,
		0xf4, DATA >> 16, 0, 0xf4, (DATA + 0x20) & 0xff, (DATA + 0x20) >> 8 & 0xff, 0xa2, 0x04, 0x54, 0x22, 0, 0, 0xe1, 0x6b};
	iigs_guest_write(m.memory, ROUTINE, code, sizeof(code));
	put(COUNTER, 2, 0);
	WORDS(DATA + 0x20, 20, 30, 40, 60);
}

static uint32_t task(void)
{
	return TOOL(0x1d0e, 0xffff, EVENT);
}

static uint32_t scrolling_window(void)
{
	uint32_t list = list_for(0xdda0, 60, 20, 130, 180, 0xffffffff);
	put(list + 28, 2, 400);
	put(list + 30, 2, 600);
	put(list + 36, 2, 10);
	put(list + 38, 2, 10);
	put(list + 58, 4, ROUTINE);
	return TOOL(0x090e, list);
}

static void tasks(void)
{
	routine();
	uint32_t window = scrolling_window();
	put(EVENT + 20, 4, 0x80000000);
	task();
	CHECK(tool_error == 0x0e03);
	put(EVENT + 20, 4, 0x1fff);
	TOOL(0x0b0e, window);
	drain();
	window = scrolling_window();
	bool activated = false;
	for (unsigned i = 0; i < 10; ++i) {
		uint32_t code = task();
		activated = activated || (code == 8 && get_long(EVENT + 16) == window);
		CHECK(!tool_error && (code == 0 || code == 8));
	}
	CHECK(activated && get_word(COUNTER) == 1);
	CHECK(pixel_of(20 + 30, 60 + 20) == 0 && pixel_of(20 + 59, 60 + 39) == 0 &&
		pixel_of(20 + 29, 60 + 20) != 0 && pixel_of(20 + 60, 60 + 39) != 0);
	/* The line beside the scroll bar is not in the content, whose last column is the program's. */
	CHECK(pixel_of(20 + 159, 60 + 5) != 0 && pixel_of(20 + 160, 60 + 5) == 0 &&
		pixel_of(20 + 5, 60 + 69) != 0 && pixel_of(20 + 5, 60 + 70) == 0);
	/* another origin: an update, which draws the same place of the data elsewhere */
	TOOL(0x3f0e, 25, 15, window);
	for (unsigned i = 0; i < 6; ++i)
		task();
	CHECK(get_word(COUNTER) == 2 && pixel_of(20 + 5, 60 + 5) == 0 && pixel_of(20 + 34, 60 + 24) == 0 && pixel_of(20 + 36, 60 + 24) != 0);
	CHECK(get_word(window + PORT_RECT) == 0 && get_word(window + PORT_RECT + 2) == 0);
	/* without the bit the update is the program's */
	put(EVENT + 20, 4, 0x1ffd);
	TOOL(0x1b04, window);
	TOOL(0x3a0e, rectangle_at(0, 0, 10, 10));
	uint32_t code = 0;
	for (unsigned i = 0; i < 6 && !code; ++i)
		code = task();
	CHECK(code == 6 && get_long(EVENT + 16) == window && get_word(COUNTER) == 2);
	TOOL(0x3c0e, rectangle_at(0, 0, 100, 200));
	TOOL(0x1406, 12, 5);
	CHECK(task() == 12);
	TOOL(0x1406, 3, 0x00800041);
	CHECK(task() == 3 && get_long(EVENT + 16) == 0x41);
	/* TaskMaster's own update keeps the port that was current. */
	CHECK(TOOL(0x1c04) == window);
	TOOL(0x0b0e, window);
	CHECK(TOOL(0x1c04) != window);
}


/* Clicks through TaskMasterDA, which takes the event from the record. No button is down, so that whatever follows the mouse ends at once
 * where it began.
 */
static uint32_t click(int x, int y, uint16_t modifiers)
{
	WORDS(EVENT, 1, 0, 0, 0, 0, y, x, modifiers, 0, 0);
	put(EVENT + 6, 4, (uint32_t)TickCount());
	return TOOL(0x5f0e, 0, EVENT);
}

/* A click that is over before the program looks: press and release are both in the queue when TaskMaster follows the mouse. */
static void quick_click(uint32_t window)
{
	const struct {
		int x, y;
		uint32_t code;
	} places[] = {{desk_width == 640 ? 45 : 32, 50, 0x16}, {desk_width == 640 ? 168 : 180, 50, 0}, {100, 50, 0}};
	for (unsigned i = 0; i < 3; ++i) {
		drain();
		TOOL(0x1506, 0xffff, 0);
		for (unsigned what = kEventMouseDown; what <= kEventMouseUp; ++what) {
			const HIPoint at = {places[i].x, places[i].y};
			const EventMouseButton button = kEventMouseButtonPrimary;
			const UInt32 count = 1;
			EventRef event;
			CHECK(CreateEvent(NULL, kEventClassMouse, what, GetCurrentEventTime(), kEventAttributeNone, &event) == noErr);
			SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(at), &at);
			SetEventParameter(event, kEventParamMouseButton, typeMouseButton, sizeof(button), &button);
			SetEventParameter(event, kEventParamClickCount, typeUInt32, sizeof(count), &count);
			CHECK(PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard) == noErr);
			ReleaseEvent(event);
		}
		CHECK(TOOL(0x0b06, 4, EVENT) && get_word(EVENT + 10) == places[i].y && get_word(EVENT + 12) == places[i].x);
		CHECK(task() == places[i].code && !TOOL(0x0b06, 6, EVENT));
		CHECK(TOOL(0x2c0e, window) & 2 ? i == 1 : i != 1);
		if (i == 1)
			TOOL(0x270e, window);
	}
	CHECK(get_word(window + PORT_BOUNDS) == -60);
}

static void clicks(void)
{
	routine();
	uint32_t window = scrolling_window(), other = TOOL(0x090e, list_for(0xc0e0, 100, 200, 160, 300, 0xffffffff));
	put(EVENT + 20, 4, 0x81fff);
	put(EVENT + 0x1c, 2, 0);
	drain();
	CHECK(TOOL(0x150e) == other && click(100, 90, 0) == 0 && get_word(EVENT + 16) == 0x13 && TOOL(0x150e) == window);
	CHECK(get_word(EVENT + 0x1c) == 1 && click(101, 90, 0) == 0x13 && get_long(EVENT + 16) == window && get_word(EVENT + 0x1c) == 2);
	CHECK(click(130, 90, 0) == 0x13 && get_word(EVENT + 0x1c) == 1);
	CHECK(click(250, 130, 0) == 0x13 && TOOL(0x150e) == other); /* The frame has fQContent. */
	/* dragging: to the front after it, but not with the Apple key */
	CHECK(click(100, 45, 0x100) == 0 && get_word(EVENT + 16) == 0x14 && TOOL(0x150e) == other);
	CHECK(click(100, 45, 0) == 0 && TOOL(0x150e) == window && get_word(window + PORT_BOUNDS) == -60);
	CHECK(click(desk_width == 640 ? 45 : 32, 50, 0) == 0x16 && get_long(EVENT + 16) == window);
	CHECK(click(300, 190, 0) == 0x10 && click(100, 5, 0) == 0x11);
	CHECK(click(5, 90, 0) == 0x10);
	/* the arrows of the right bar, and the parts between them and the thumb */
	int before = get_word(COUNTER);
	CHECK(click(188, 126, 0) == 0 && get_word(EVENT + 16) == 0x1b && TOOL(0x3e0e, window) == 10 && get_word(COUNTER) == before + 1);
	CHECK(click(188, 64, 0) == 0 && TOOL(0x3e0e, window) == 0 && get_word(COUNTER) == before + 2);
	CHECK(click(188, 108, 0) == 0 && TOOL(0x3e0e, window) == 60 && get_word(COUNTER) == before + 3);
	TOOL(0x3f0e, 0, 0, window);
	quick_click(window);
	/* zoom there and back */
	CHECK(click(180, 50, 0) == 0 && get_word(EVENT + 16) == 0x17 && TOOL(0x2c0e, window) & 2);
	TOOL(0x270e, window);
	put(EVENT + 20, 4, 0);
	CHECK(click(100, 90, 0) == 1);
	put(EVENT + 20, 4, 4);
	CHECK(click(188, 126, 0) == 0x1b && click(100, 45, 0) == 0x14 && click(188, 138, 0) == 0x15 && click(180, 50, 0) == 0x17);
	TOOL(0x0b0e, other);
	TOOL(0x0b0e, window);
}

/* The information bar: the program's routine gets the bar, its value and the window, and draws in the port of the manager. */
static void information(void)
{
	static const uint8_t code[] = { /* note the three parameters, and take them off the stack */
		0xa3, 4, 0x8f, 0x40, 0x12, 0x02, 0xa3, 6, 0x8f, 0x42, 0x12, 0x02, 0xa3, 8, 0x8f, 0x44, 0x12, 0x02, 0xa3, 10, 0x8f, 0x46, 0x12, 0x02,
		0xf4, DATA >> 16, 0, 0xf4, (DATA + 0x20) & 0xff, (DATA + 0x20) >> 8 & 0xff, 0xa2, 0x04, 0x54, 0x22, 0, 0, 0xe1,
		0xa3, 2, 0x83, 14, 0xa3, 1, 0x83, 13, 0x3b, 0x18, 0x69, 12, 0, 0x1b, 0x6b};
	iigs_guest_write(m.memory, ROUTINE, code, sizeof(code));
	WORDS(DATA + 0x20, 2, 4, 8, 20);
	uint32_t list = list_for(0x80b0, 70, 20, 130, 180, 0xffffffff);
	put(list + 44, 4, 0xabcdef);
	put(list + 48, 2, 12);
	put(list + 54, 4, ROUTINE);
	uint32_t window = TOOL(0x090e, list);
	CHECK(window && get_long(0x021240) == window && get_long(0x021244) == 0xabcdef);
	CHECK(get_word(window + PORT_BOUNDS) == -70 && TOOL(0x170e, EVENT, 100, 62) == 0x18 && TOOL(0x170e, EVENT, 100, 72) == 0x13);
	CHECK(pixel_of(24, 60) == 0 && pixel_of(39, 65) == 0 && pixel_of(40, 65) != 0 && pixel_of(24, 59) != 0 && pixel_of(24, 69) == 0);
	TOOL(0x1b04, window);
	TOOL(0x500e, DATA, window);
	CHECK(TOOL(0x1c04) == TOOL(0x200e) && get_word(DATA + 4) - get_word(DATA) == 11);
	TOOL(0x510e);
	CHECK(TOOL(0x1c04) == window);
	TOOL(0x0b0e, window);
}

/* Routines of the program that close their own window: the call that runs them, or follows the mouse in the window, goes on without it. */
static void closing(void)
{
	enum { TARGET = DATA + 0x248, INFO_ROUTINE = ROUTINE + 0x80 };
	static const uint8_t close[] = {0xaf, 0x4a, 0x12, 0x02, 0x48, 0xaf, 0x48, 0x12, 0x02, 0x48, 0xa2, 0x0e, 0x0b, 0x22, 0, 0, 0xe1,
		0xaf, COUNTER & 0xff, COUNTER >> 8 & 0xff, COUNTER >> 16, 0x1a, 0x8f, COUNTER & 0xff, COUNTER >> 8 & 0xff, COUNTER >> 16};
	static const uint8_t pull[] = {0xa3, 2, 0x83, 14, 0xa3, 1, 0x83, 13, 0x3b, 0x18, 0x69, 12, 0, 0x1b, 0x6b}, rtl[] = {0x6b};
	iigs_guest_write(m.memory, ROUTINE, close, sizeof(close));
	iigs_guest_write(m.memory, ROUTINE + sizeof(close), rtl, 1);
	iigs_guest_write(m.memory, INFO_ROUTINE, close, sizeof(close));
	iigs_guest_write(m.memory, INFO_ROUTINE + sizeof(close), pull, sizeof(pull));
	/* With an information bar: BeginUpdate, TaskMaster's update, clicks in the content (the frame has fQContent) and in the scroll bar that
	 * bring the window to the front, and DrawInfoBar. Without one: TaskMaster's update, and the arrow of the scroll bar.
	 */
	for (unsigned way = 0; way < 7; ++way) {
		bool information = way < 5;
		uint32_t list = list_for(information ? 0xddf0 : 0xdda0, 70, 20, 140, 180, 0xffffffff);
		put(list + 28, 2, 400);
		put(list + 30, 2, 600);
		put(list + 36, 2, 10);
		put(list + 38, 2, 10);
		put(list + 48, 2, 12);
		put(list + 54, 4, information ? INFO_ROUTINE : 0);
		put(list + 58, 4, ROUTINE);
		put(TARGET, 4, 0);
		put(EVENT + 20, 4, 0x1fff);
		uint32_t window = TOOL(0x090e, list), other = 0;
		drain();
		if (way == 2 || way == 3)
			other = TOOL(0x090e, list_for(0xc0a0, 100, 200, 160, 300, 0xffffffff));
		drain();
		TOOL(0x1b04, window);
		put(TARGET, 4, window);
		put(COUNTER, 2, 0);
		switch (way) {
		case 0: TOOL(0x1e0e, window); break;
		case 1:
		case 5:
			TOOL(0x3a0e, rectangle_at(0, 0, 10, 10));
			for (unsigned i = 0; i < 6 && !get_word(COUNTER); ++i)
				CHECK(task() == 0);
			break;
		case 2: CHECK(click(100, 90, 0) == 0); break;
		case 3: CHECK(click(188, 90, 0) == 0); break;
		case 4: TOOL(0x550e, window); break;
		case 6: CHECK(click(188, 136, 0) == 0 && get_word(EVENT + 16) == 0x1b); break;
		}
		CHECK(get_word(COUNTER) == 1 && !tool_error);
		CHECK(TOOL(0x150e) == other && TOOL(0x1c04) == TOOL(0x200e));
		/* What still had the window is gone with the next call; new windows can have its memory. */
		uint32_t again = TOOL(0x090e, list_for(0xc0a0, 60, 20, 130, 180, 0xffffffff));
		CHECK(again && TOOL(0x150e) == again);
		TOOL(0x0b0e, again);
		TOOL(0x0b0e, other);
		drain();
	}
}

/* A desk accessory whose window is one of the program's memory: its events are the Desk Manager's. */
static void accessories(void)
{
	enum { OPEN = ROUTINE + 0x100, CLOSE = ROUTINE + 0x120, ACTION = ROUTINE + 0x140, INIT = ROUTINE + 0x160, OF_WINDOW = DATA + 0x210,
		LAST = DATA + 0x214 };
	static const uint8_t open[] = {0xaf, 0x10, 0x12, 0x02, 0x83, 4, 0xaf, 0x12, 0x12, 0x02, 0x83, 6, 0x6b};
	static const uint8_t action[] = {0x8f, 0x14, 0x12, 0x02, 0xa9, 0, 0, 0x6b}, rtl[] = {0x6b};
	uint8_t header[32] = {0};
	uint32_t handle, program = TOOL(0x090e, list_for(0xc0a0, 100, 200, 160, 300, 0xffffffff));
	uint32_t window = TOOL(0x090e, list_for(0xc0a0, 60, 20, 130, 180, 0xffffffff));
	struct iigs_mm_block block;
	TOOL(0x4b0e, window);
	CHECK(TOOL(0x4c0e, window) == 0xffff && TOOL(0x2b0e, window) == 0x8000);
	put(OF_WINDOW, 4, window);
	iigs_guest_write(m.memory, OPEN, open, sizeof(open));
	iigs_guest_write(m.memory, CLOSE, rtl, 1);
	iigs_guest_write(m.memory, INIT, rtl, 1);
	iigs_guest_write(m.memory, ACTION, action, sizeof(action));
	iigs_write(header, 4, OPEN);
	iigs_write(header + 4, 4, CLOSE);
	iigs_write(header + 8, 4, ACTION);
	iigs_write(header + 12, 4, INIT);
	iigs_write(header + 16, 2, 0xffff);
	iigs_write(header + 18, 2, 0x2a);
	memcpy(header + 20, "  Test \\H**", 12);
	CHECK(!iigs_mm_allocate(m.mm, sizeof(header), m.id, 0, 0, &handle) && iigs_mm_info(m.mm, handle, &block));
	iigs_guest_write(m.memory, block.address, header, sizeof(header));
	TOOL(0x0e05, handle);
	TOOL(0x0205);
	TOOL(0x1e05, 1);
	CHECK(TOOL(0x1505, 1) && !tool_error);
	/* The accessory gets the events of its window; the program sees only its own. */
	for (unsigned i = 0; i < 20; ++i)
		if (TOOL(0x0a06, 0xffff, EVENT) && (get_word(EVENT) == 6 || get_word(EVENT) == 8))
			CHECK(get_long(EVENT + 2) == program);
	TOOL(0x1506, 0xffff, 0);
	put(LAST, 2, 0);
	TOOL(0x1406, 3, 0x41);
	CHECK(!TOOL(0x0a06, 8, EVENT) && get_word(EVENT) == 3 && get_word(LAST) == 1);
	/* a click in its window from behind, then in the program's */
	TOOL(0x110e, program);
	CHECK(TOOL(0x170e, EVENT, 100, 90) == 0x8013);
	WORDS(EVENT, 1, 0, 0, 0, 0, 90, 100, 0);
	TOOL(0x1705, EVENT, window, 0x8013);
	CHECK(TOOL(0x150e) == window);
	TOOL(0x1406, 3, 0x41);
	TOOL(0x110e, program);
	CHECK(TOOL(0x0a06, 8, EVENT) == 0xffff && get_word(EVENT) == 3); /* The keys are the front window's. */
	/* activate events say that the kind of the window changes */
	drain();
	TOOL(0x110e, window);
	CHECK(TOOL(0x0a06, 0x100, EVENT) && get_long(EVENT + 2) == program && (get_word(EVENT + 14) & 3) == 2);
	TOOL(0x0305);
	TOOL(0x0b0e, window);
	TOOL(0x0b0e, program);
}

/* The queue: order, masks, its size, and the limit of automatic keys */
static void queue(void)
{
	TOOL(0x1506, 0xffff, 0);
	TOOL(0x1406, 12, 0x11112222);
	TOOL(0x1406, 3, 0x01000042);
	TOOL(0x1406, 13, 7);
	CHECK(TOOL(0x1706, 0xffff, EVENT) && get_word(EVENT) == 12 && get_long(EVENT + 2) == 0x11112222);
	CHECK(TOOL(0x0b06, 8, EVENT) && get_word(EVENT) == 3 && get_long(EVENT + 2) == 0x42 && get_word(EVENT + 14) == 0x100);
	CHECK(TOOL(0x1606, 0x2000, EVENT) && get_word(EVENT) == 13 && !TOOL(0x1606, 0x2000, EVENT) && get_word(EVENT) == 0);
	CHECK(TOOL(0x1506, 0x1000, 8) == 3 && TOOL(0x1506, 0xffff, 0) == 0 && !TOOL(0x1706, 0xffff, EVENT));
	/* An automatic key waits for no other event, unless the limit says so. */
	TOOL(0x1406, 5, 1);
	TOOL(0x1406, 5, 2);
	CHECK(TOOL(0x1606, 0x20, EVENT) && get_long(EVENT + 2) == 1 && !TOOL(0x1706, 0x20, EVENT));
	TOOL(0x1a06, 2);
	for (unsigned i = 0; i < 4; ++i)
		TOOL(0x1406, 5, i);
	CHECK(TOOL(0x1606, 0x20, EVENT) && TOOL(0x1606, 0x20, EVENT) && !TOOL(0x1606, 0x20, EVENT));
	TOOL(0x1a06, 0);
	/* The oldest one goes when there are too many. */
	for (unsigned i = 0; i < 11; ++i)
		CHECK(TOOL(0x1406, 12, i) == 0);
	CHECK(TOOL(0x1606, 0x1000, EVENT) && get_long(EVENT + 2) == 1);
	TOOL(0x1506, 0xffff, 0);
	TOOL(0x1806, 0xefff);
	CHECK(TOOL(0x1406, 12, 0) == 1 && !tool_error && !TOOL(0x1706, 0x1000, EVENT));
	TOOL(0x1806, 0xffff);
	TOOL(0x1406, 16, 0);
	CHECK(tool_error == 0x0604);
	TOOL(0x0d06, 2);
	CHECK(tool_error == 0x0605);
	TOOL(0x1c06, 0x0103);
	CHECK(TOOL(0x1b06) == 3 && TOOL(0x0906) == 0x1100 && TOOL(0x1106) && TOOL(0x1206));
	TOOL(0x1c06, 0);
	/* what the hardware registers get */
	uint8_t key = 0;
	uint16_t x = 0xffff, y = 0xffff;
	bool down = true;
	TOOL(0x1506, 0xffff, 0);
	CHECK(!iigs_event_key(&managers, &key));
	TOOL(0x1406, 3, 0x01000042);
	CHECK(iigs_event_key(&managers, &key) && key == 0x42);
	/* With the limit of 0 set above, an auto-key event has to be alone in the queue. */
	TOOL(0x1406, 5, 0x43);
	CHECK(iigs_event_key(&managers, &key) && key == 0x43);
	CHECK(!iigs_event_key(&managers, &key) && key == 0x43);
	iigs_event_mouse(&managers, &x, &y, &down);
	CHECK(x < desk_width && y < 200 && !down);
}

/* The time of an event is that of the machine, whose tick count can be behind Darling's. */
static void times(void)
{
	desk_ticks = 5000;
	TOOL(0x1506, 0xffff, 0);
	TOOL(0x1406, 3, 0x41);
	CHECK(TOOL(0x0a06, 8, EVENT) && get_word(EVENT) == 3);
	CHECK(get_long(EVENT + 6) <= 5000 && get_long(EVENT + 6) > 5000 - 60);
	CHECK(TOOL(0x1006) == 5000);
	desk_ticks = 0;
	TOOL(0x1506, 0xffff, 0);
}

static void starts(void)
{
	check_rows(0x06, 24);
	check_rows(0x0e, 91);
	CHECK(TOOL(0x0606) == 0 && TOOL(0x0406) == 0x0300 && TOOL(0x040e) == 0x0302);
	TOOL(0x0106);
	TOOL(0x0506);
	CHECK(!tool_error);
	TOOL(0x0306);
	CHECK(tool_error == 0x0603);
	TOOL(0x0a06, 0xffff, EVENT);
	CHECK(tool_error == 0x0603);
	TOOL(0x0206, 0x1100, 3640, 0, (uint32_t)desk_width, 0, 200, m.id);
	CHECK(tool_error == 0x0606);
	TOOL(0x0206, 0x1100, 10, 0, (uint32_t)desk_width, 0, 200, m.id);
	CHECK(!tool_error && TOOL(0x0606) == 0xffff);
	TOOL(0x0206, 0x1100, 10, 0, (uint32_t)desk_width, 0, 200, m.id);
	CHECK(tool_error == 0x0601);
	TOOL(0x0506);
	CHECK(tool_error == 0x0602);
	/* The clamps of the mouse; the upper ones are one less than the parameters. */
	TOOL(0x1d03);
	CHECK((uint16_t)iigs_read(tool_answer + 4, 2) == desk_width - 1 || (uint16_t)iigs_read(tool_answer + 2, 2) == desk_width - 1 ||
		(uint16_t)iigs_read(tool_answer, 2) == 199);
	TOOL(0x090e, list_for(0xc0a0, 50, 50, 100, 100, 0xffffffff));
	CHECK(tool_error == 0x0e02);
	/* The memory of the Window Manager needs an owner. */
	TOOL(0x020e, 0);
	CHECK(tool_error == 0x0207 && TOOL(0x060e) == 0);
	TOOL(0x020e, m.id);
	CHECK(!tool_error && TOOL(0x060e) == 0xffff);
	CHECK(TOOL(0x6b0e, 0xc000, 0) == 0 && !tool_error);
}

int main(int count, char **names)
{
	open_desk(count > 1 && atoi(names[1]) == 640);
	iigs_guest_write(m.memory, TITLE_AT, "\6 Name ", 7);
	starts();
	queue();
	times();
	regions();
	drawing();
	values();
	tasks();
	clicks();
	information();
	closing();
	accessories();
	TOOL(0x030e);
	CHECK(TOOL(0x060e) == 0 && !managers.windows.list);
	TOOL(0x0306);
	CHECK(!tool_error && TOOL(0x0606) == 0);
	close_desk();
	return 0;
}
