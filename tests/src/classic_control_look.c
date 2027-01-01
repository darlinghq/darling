// Copyright (C) 2026 Lubos Dolezel
//
// The look of the controls of a program on the classic screen (_HIClassicSetControlLook, set by the classic launcher from the user's
// ClassicControlLook): push buttons (with the default outline), check boxes, radio buttons, pop-up menus and scroll bars, in their
// states. Classic draws them black and white at every depth (Inside Macintosh: Macintosh Toolbox Essentials, Control Manager),
// Modern and Automatic draw them as other applications have them, and as Classic at 1 bit, where the modern ones cannot be read.
// "show LOOK DEPTH" puts a dialog with all of them on the screen and waits (for pictures). i386 only (the classic screen is 32-bit).
// Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP classic_control_look (the classic screen is 32-bit)\n");
	return 77;
}
#else

enum { kAutomatic, kClassic, kModern };
// the drawn area: a control of kWidth x kHeight with kMargin points around it
enum { kWidth = 100, kHeight = 20, kMargin = 6, kPictureWidth = kWidth + 2 * kMargin, kPictureHeight = kHeight + 2 * kMargin };
typedef unsigned char Bitmap[kPictureWidth * kPictureHeight * 4];

static int failures;
static void (*setLook)(SInt32 look);

static void check(int ok, const char* control, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s: %s\n", control, what);
		failures++;
	}
}

// Draws the control as its view does, over a green area
static int draw(ControlRef control, Bitmap picture)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef ctx = CGBitmapContextCreate(picture, kPictureWidth, kPictureHeight, 8, kPictureWidth * 4, space,
		(CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	EventRef event = NULL;
	ControlPartCode part = kControlEntireControl;

	CGColorSpaceRelease(space);
	if (!ctx || CreateEvent(NULL, kEventClassControl, kEventControlDraw, 0, kEventAttributeNone, &event) != noErr)
		return 0;
	CGContextSetRGBFillColor(ctx, 0, 1, 0, 1);
	CGContextFillRect(ctx, CGRectMake(0, 0, kPictureWidth, kPictureHeight));
	// the context of a view has its origin at the top left of the view
	CGContextTranslateCTM(ctx, kMargin, kPictureHeight - kMargin);
	CGContextScaleCTM(ctx, 1, -1);
	SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(control), &control);
	SetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, sizeof(ctx), &ctx);
	SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
	SendEventToEventTarget(event, GetControlEventTarget(control));
	ReleaseEvent(event);
	CGContextRelease(ctx);
	return 1;
}

// Black, white (within the rounding of a blend) and the green that nothing drew on, and no other color
static int blackAndWhite(const Bitmap picture)
{
	for (int i = 0; i < kPictureWidth * kPictureHeight; i++)
	{
		const unsigned char* p = picture + i * 4;
		int low = p[0] <= 2 && p[1] <= 2 && p[2] <= 2, high = p[0] >= 253 && p[1] >= 253 && p[2] >= 253;

		if (!low && !high && !(p[0] == 0 && p[1] == 255 && p[2] == 0))
			return 0;
	}
	return 1;
}

static int isBlack(const Bitmap picture, int x, int y)
{
	const unsigned char* p = picture + (y * kPictureWidth + x) * 4;

	return p[0] == 0 && p[1] == 0 && p[2] == 0;
}

static void setDepth(int depth)
{
	SetDepth(GetMainDevice(), depth, 0, 0);
}

// The three looks of a control in its present state, at the depth of the display and at 1 bit
static void compare(ControlRef control, const char* name)
{
	static Bitmap automatic, classic, modern, automaticMono, classicMono, modernMono;

	setDepth(32);
	setLook(kAutomatic);
	check(draw(control, automatic), name, "drawn");
	setLook(kClassic);
	draw(control, classic);
	setLook(kModern);
	draw(control, modern);
	setDepth(1);
	setLook(kAutomatic);
	draw(control, automaticMono);
	setLook(kClassic);
	draw(control, classicMono);
	setLook(kModern);
	draw(control, modernMono);
	setDepth(32);
	check(memcmp(automatic, modern, sizeof(Bitmap)) == 0, name, "Automatic is Modern with more than 1 bit");
	check(memcmp(classic, modern, sizeof(Bitmap)) != 0, name, "Classic differs from Modern");
	check(memcmp(automaticMono, classic, sizeof(Bitmap)) == 0, name, "Automatic at 1 bit is Classic");
	check(memcmp(classicMono, classic, sizeof(Bitmap)) == 0, name, "Classic is the same at every depth");
	check(memcmp(modernMono, classic, sizeof(Bitmap)) == 0, name, "Modern at 1 bit is Classic, which can be read there");
	check(blackAndWhite(classic), name, "Classic is black and white");
}

static MenuRef makeMenu(void)
{
	MenuRef menu = NewMenu(200, (ConstStr255Param) "");

	AppendMenuItemTextWithCFString(menu, CFSTR("First item"), 0, 0, NULL);
	AppendMenuItemTextWithCFString(menu, CFSTR("Second item"), 0, 0, NULL);
	return menu;
}

static ControlRef makePopup(WindowRef window, const Rect* rect, CFStringRef title, int titleWidth)
{
	ControlRef popup = NULL;
	MenuRef menu = makeMenu();

	if (CreatePopupButtonControl(window, rect, title, -12345, false, titleWidth, teFlushLeft, normal, &popup) != noErr
		|| SetControlData(popup, kControlEntireControl, kControlPopupButtonMenuRefTag, sizeof(menu), &menu) != noErr)
		return NULL;
	SetControl32BitMaximum(popup, CountMenuItems(menu));
	SetControl32BitValue(popup, 1);
	return popup;
}

static Rect rectAt(int left, int top, int width, int height)
{
	Rect r = { top, left, top + height, left + width };

	return r;
}

static ControlRef button(WindowRef window, int left, int top, int width, CFStringRef title)
{
	ControlRef control = NULL;
	Rect r = rectAt(left, top, width, 20);

	CreatePushButtonControl(window, &r, title, &control);
	return control;
}

// A dialog with every kind of control in its states
static void dialog(WindowRef window)
{
	ControlRef c, ok;
	Rect r;

	ok = button(window, 270, 20, 70, CFSTR("OK"));
	SetWindowDefaultButton(window, ok);
	button(window, 180, 20, 70, CFSTR("Cancel"));
	c = button(window, 20, 20, 70, CFSTR("Pressed"));
	HiliteControl(c, kControlButtonPart);
	c = button(window, 100, 20, 70, CFSTR("Dimmed"));
	DisableControl(c);
	static const struct { int value, hilite, enabled; } states[] = { { 0, 0, 1 }, { 1, 0, 1 }, { 1, 1, 1 }, { 1, 0, 0 } };
	static const CFStringRef boxes[] = { CFSTR("Check box"), CFSTR("Checked"), CFSTR("Pressed"), CFSTR("Dimmed") };
	static const CFStringRef radios[] = { CFSTR("Radio button"), CFSTR("Chosen"), CFSTR("Pressed"), CFSTR("Dimmed") };

	for (int i = 0; i < 4; i++)
	{
		for (int radio = 0; radio < 2; radio++)
		{
			r = rectAt(20 + radio * 140, 60 + i * 22, 120, 18);
			if (radio)
				CreateRadioButtonControl(window, &r, radios[i], states[i].value, false, &c);
			else
				CreateCheckBoxControl(window, &r, boxes[i], states[i].value, false, &c);
			HiliteControl(c, states[i].hilite ? kControlCheckBoxPart : 0);
			if (!states[i].enabled)
				DisableControl(c);
		}
	}
	r = rectAt(20, 160, 200, 20);
	makePopup(window, &r, CFSTR("Pop-up:"), 60);
	r = rectAt(20, 188, 200, 20);
	c = makePopup(window, &r, CFSTR("Dimmed:"), 60);
	if (c)
		DisableControl(c);
	r = rectAt(20, 220, 240, 16);
	CreateScrollBarControl(window, &r, 30, 0, 100, 20, false, NULL, &c);
	r = rectAt(20, 244, 240, 16);
	CreateScrollBarControl(window, &r, 30, 0, 100, 20, false, NULL, &c);
	DisableControl(c);
	r = rectAt(320, 60, 16, 200);
	CreateScrollBarControl(window, &r, 30, 0, 100, 20, false, NULL, &c);
}

// Whether the pixel of the screen at global (x, y) is black (the screen of the display's depth: 4 bytes per pixel)
static int screenBlack(int x, int y)
{
	PixMapHandle map = (*GetMainDevice())->gdPMap;
	const unsigned char* p = (const unsigned char*) (*map)->baseAddr + y * ((*map)->rowBytes & 0x3FFF) + x * 4;

	return !(p[0] | p[1] | p[2]) || (!p[1] && !p[2] && !p[3]);
}

// The darkest channel of the pixel of the screen at global (x, y): 255 is white
static int screenShade(int x, int y)
{
	PixMapHandle map = (*GetMainDevice())->gdPMap;
	const unsigned char* p = (const unsigned char*) (*map)->baseAddr + y * ((*map)->rowBytes & 0x3FFF) + x * 4;
	int shade = 255;

	// xRGB in the byte order of the process: blue, green, red, unused
	for (int i = 0; i < 3; i++)
		if (p[i] < shade)
			shade = p[i];
	return shade;
}

// The rows of a picture, from the top of the control, that have black in the columns [left, right) of the control
static int blackRows(const Bitmap picture, int left, int right, int* first, int* last)
{
	int pixels = 0;

	*first = *last = -1;
	for (int y = 0; y < kPictureHeight; y++)
		for (int x = left; x < right; x++)
			if (isBlack(picture, kMargin + x, y))
			{
				if (*first < 0)
					*first = y - kMargin;
				*last = y - kMargin;
				pixels++;
			}
	return pixels;
}

// A check box or a radio button lower than the usual 12 pixels stays within the control
static void lowButtons(WindowRef window)
{
	static Bitmap picture;
	enum { kLow = 9 };

	setLook(kClassic);
	for (int radio = 0; radio < 2; radio++)
	{
		const char* name = radio ? "low radio button" : "low check box";
		ControlRef control = NULL;
		Rect r = rectAt(10, 10, kWidth, kLow);
		int first, last;

		if (radio)
			CreateRadioButtonControl(window, &r, CFSTR(""), 1, false, &control);
		else
			CreateCheckBoxControl(window, &r, CFSTR(""), 1, false, &control);
		draw(control, picture);
		blackRows(picture, 0, kWidth, &first, &last);
		check(first == 0 && last == kLow - 1, name, "as high as the control");
		check(blackAndWhite(picture), name, "black and white");
		check(isBlack(picture, kMargin + kLow / 2, kMargin + kLow / 2), name, "its mark is in the middle");
		DisposeControl(control);
	}
}

// The system font of a classic program can be a bitmap font in its resources, and the classic look has the titles in it. This one has
// the letter A only: a stroke of a pixel, five rows high, in a width of four
static void systemFontTitle(WindowRef window)
{
	static const unsigned short font[] = {
		0x9000, 'A', 'A', 4, 0, 0xFFFE, 1, 5, 13, 3, 2, 0, 1,
		0x8000, 0x8000, 0x8000, 0x8000, 0x8000,
		0, 1, 1,
		0x0004, 0x0004, 0xFFFF
	};
	static Bitmap picture;
	UniChar name[] = { 'c', 'l', 'o', 'o', 'k' };
	FSRef folder, file;
	ResFileRefNum resources = -1;
	Handle data = NewHandle(sizeof(font));
	ControlRef control = NULL;
	Rect r = rectAt(10, 10, kWidth, kHeight);
	int first, last;

	for (size_t i = 0; i < sizeof(font) / 2; i++)
	{
		((unsigned char*) *data)[2 * i] = font[i] >> 8;
		((unsigned char*) *data)[2 * i + 1] = font[i] & 0xFF;
	}
	if (FSFindFolder(kOnSystemDisk, kTemporaryFolderType, true, &folder) == noErr)
	{
		if (FSMakeFSRefUnicode(&folder, 5, name, kTextEncodingUnknown, &file) == noErr)
			FSDeleteObject(&file);
		if (FSCreateResourceFile(&folder, 5, name, kFSCatInfoNone, NULL, 0, NULL, &file, NULL) == noErr)
			FSOpenResourceFile(&file, 0, NULL, fsRdWrPerm, &resources);
	}
	check(resources >= 0, "title in the system font", "a resource file");
	if (resources < 0)
		return;
	AddResource(data, 'NFNT', 12, (ConstStr255Param) "");
	setLook(kClassic);
	CreateCheckBoxControl(window, &r, CFSTR("AA"), 0, false, &control);
	draw(control, picture);
	check(blackRows(picture, 14, kWidth, &first, &last) == 10 && last - first == 4, "title in the system font", "two strokes of five pixels");
	DisposeControl(control);
	CloseResFile(resources);
	FSDeleteObject(&file);
}

static void runEvents(double seconds)
{
	EventRef event;
	EventTimeout until = GetCurrentEventTime() + seconds;

	while (GetCurrentEventTime() < until)
		if (ReceiveNextEvent(0, NULL, 0.05, true, &event) == noErr)
		{
			SendEventToEventTarget(event, GetEventDispatcherTarget());
			ReleaseEvent(event);
		}
}

int main(int argc, char** argv)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)
		= (OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");
	WindowRef window = NULL;
	ControlRef root = NULL, control;
	Rect bounds = { 60, 40, 340, 400 }, r = { 10, 10, 10 + kHeight, 10 + kWidth };
	int show = argc > 3 && !strcmp(argv[1], "show");

	setvbuf(stdout, NULL, _IONBF, 0);
	setLook = (void (*)(SInt32)) dlsym(RTLD_DEFAULT, "_HIClassicSetControlLook");
	if (!begin || !setLook || begin(640, 480, 1, "classic_control_look", NULL, false) != noErr
		|| CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &bounds, &window) != noErr
		|| CreateRootControl(window, &root) != noErr)
	{
		printf("FAIL: no classic screen\n");
		return 1;
	}
	if (show)
	{
		setDepth(atoi(argv[3]));
		setLook(!strcmp(argv[2], "classic") ? kClassic : !strcmp(argv[2], "modern") ? kModern : kAutomatic);
		dialog(window);
		ShowWindow(window);
		DrawControls(window);
		runEvents(argc > 4 ? atof(argv[4]) : 20);
		return 0;
	}
	ShowWindow(window);

	control = button(window, 10, 10, kWidth, CFSTR("Button"));
	compare(control, "push button");
	HiliteControl(control, kControlButtonPart);
	compare(control, "pressed push button");
	HiliteControl(control, kControlInactivePart);
	compare(control, "inactive push button");
	HiliteControl(control, 0);
	DisableControl(control);
	compare(control, "dimmed push button");
	EnableControl(control);
	DisposeControl(control);

	CreateCheckBoxControl(window, &r, CFSTR("Check box"), 1, false, &control);
	compare(control, "checked check box");
	HiliteControl(control, kControlCheckBoxPart);
	compare(control, "pressed check box");
	HiliteControl(control, 0);
	DisableControl(control);
	compare(control, "dimmed check box");
	DisposeControl(control);

	CreateRadioButtonControl(window, &r, CFSTR("Radio"), 1, false, &control);
	compare(control, "chosen radio button");
	DisableControl(control);
	compare(control, "dimmed radio button");
	DisposeControl(control);

	control = makePopup(window, &r, CFSTR(""), 0);
	check(control != NULL, "pop-up menu", "made");
	compare(control, "pop-up menu");
	DisableControl(control);
	compare(control, "dimmed pop-up menu");
	DisposeControl(control);

	CreateScrollBarControl(window, &r, 30, 0, 100, 20, false, NULL, &control);
	compare(control, "scroll bar");
	HiliteControl(control, kControlDownButtonPart);
	compare(control, "scroll bar with a pressed arrow");
	HiliteControl(control, kControlInactivePart);
	compare(control, "inactive scroll bar");
	DisposeControl(control);

	// A modern pop-up menu of 20 points is drawn whole: the theme's button is 22 high, and its top and bottom edges show
	setLook(kModern);
	Rect popupRect = rectAt(20, 80, kWidth, kHeight);
	ControlRef popup = makePopup(window, &popupRect, CFSTR(""), 0);
	Draw1Control(popup);
	runEvents(0.5);
	Rect contentBounds;
	GetWindowBounds(window, kWindowContentRgn, &contentBounds);
	check(screenShade(contentBounds.left + 20 + kWidth / 2, contentBounds.top + 80 - 1) < 240 &&
		screenShade(contentBounds.left + 20 + kWidth / 2, contentBounds.top + 80 + kHeight) < 240, "pop-up menu", "its frame is whole");
	DisposeControl(popup);

	// The default button of a window has the bold outline around it in the classic look, on the screen as well
	control = button(window, 20, 40, kWidth, CFSTR("OK"));
	setLook(kClassic);
	SetWindowDefaultButton(window, control);
	static Bitmap picture;
	draw(control, picture);
	check(isBlack(picture, kMargin - 3, kPictureHeight / 2) && isBlack(picture, kPictureWidth - kMargin + 2, kPictureHeight / 2),
		"default push button", "an outline outside the button");
	check(!isBlack(picture, kMargin - 1, kPictureHeight / 2), "default push button", "a gap between the outline and the button");
	Draw1Control(control);
	runEvents(0.5);
	Rect content;
	GetWindowBounds(window, kWindowContentRgn, &content);
	check(screenBlack(content.left + 20 - 3, content.top + 50), "default push button", "the outline is on the screen");
	// another button becomes the default one: the outline goes with it
	ControlRef other = button(window, 140, 40, kWidth, CFSTR("Other"));
	SetWindowDefaultButton(window, other);
	runEvents(0.5);
	check(!screenBlack(content.left + 20 - 3, content.top + 50), "default push button", "the outline is removed");
	check(screenBlack(content.left + 140 - 3, content.top + 50), "default push button", "the outline moves");

	lowButtons(window);
	systemFontTitle(window);

	if (!failures)
		printf("PASS classic_control_look\n");
	return failures ? 1 : 0;
}
#endif
