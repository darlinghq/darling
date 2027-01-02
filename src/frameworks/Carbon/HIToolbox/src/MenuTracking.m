/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Showing and tracking menus: the menu bar window at the top of the main display, the windows of
// the pull-down, pop-up and hierarchical menus, and the tracking loop of MenuSelect and
// PopUpMenuSelect.
//
// Menus are drawn with HITheme into a bitmap and shown in CoreGraphics windows (CGS), so the
// same code runs on every window system backend of CoreGraphics. Where a backend cannot place a
// window (Wayland), the window is a toplevel of the size of the menu that the compositor places;
// tracking works with the global coordinates the CoreGraphics events report, which are
// consistent for the windows of the process.
//
// The menu bar is shown as AppKit shows its main menu (see +[NSWindow _usesInWindowMenuBar] and
// NSMenuBarController): as a strip inside the application's main window (the active document window, see
// MacWindows.c; with the window style of the setting, inside each window that can carry one), and in a menu bar window along the top of the main display while the application owns the
// menu bar, it is visible (HideMenuBar, SetSystemUIMode) and no visible window carries a strip. Both are drawn with
// HITheme and tracked by MenuSelect(). The setting that decides between the strips and the bar is read by
// CoreGraphics for both frameworks (_CGSMenuBarUsesWindows(): DarlingMenuBarStyle), and the windows that carry
// a strip are told to it as well (_CGSMenuStripSetCarried()), so an application that has windows of both
// frameworks has no second menu bar. A Carbon application that has no menu bar of its own (it never drew one)
// shows nothing here, whichever frameworks its windows are from.

#include "HIViewPrivate.h"
#include <HIToolbox/Menus.h>
#include <HIToolbox/CarbonEventsCore.h>
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/HITheme.h>
#include <HIToolbox/Events.h>
#include <HIToolbox/MacApplication.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreGraphics/CoreGraphicsPrivate.h>
#import <CoreGraphics/CGSConnection.h>
#import <CoreGraphics/CGSNativeConnection.h>
#import <CoreGraphics/CGSWindow.h>
#include <CoreText/CoreText.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/CGLInternal.h>
#include <OpenGL/gl.h>
#include <AE/AEDataModel.h>
#include <CarbonCore/MacErrors.h>
#if !__LP64__
#include <QD/QD.h>
#endif
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "HIToolboxInternal.h"
#include "HIToolboxPrivate.h"
#include "MenusInternal.h"
#include "MenuColorTable.h"

// ---------------------------------------------------------------------------------------
// Windows
// ---------------------------------------------------------------------------------------

struct MenuWindow
{
	CGSConnectionID connection;
	CGSWindowID window;
	CGRect frame;           // in global coordinates (origin at the top-left of the main display)
	void* native;
	CGLWindowRef glWindow;
	CGLContextObj gl;
	CGContextRef bitmap;
	void* pixels;
	size_t width, height;
	GLuint texture;
	bool screen;            // on the classic screen: the bitmap is put into the screen (ClassicScreen.c), no window
	bool bar;               // the menu bar
	bool color;             // (screen) its pictures are shown in colour also at 8 bits: a menu that its definition function draws
	void* saved;            // the classic screen's pixels behind a menu
};

static bool g_registered;
// EGL_PLATFORM_WAYLAND_KHR
enum { kEGLPlatformWayland = 0x31D8 };

static void destroyMenuWindow(struct MenuWindow* win)
{
	if (!win)
		return;
	if (win->screen)
	{
		// What was behind a menu comes back; a menu bar that goes leaves the desk
		if (win->saved)
			_HIClassicScreenRestoreBits(win->saved);
		if (win->bar)
		{
			Rect place = { (short) win->frame.origin.y, (short) win->frame.origin.x, (short) (win->frame.origin.y + win->frame.size.height),
				(short) (win->frame.origin.x + win->frame.size.width) };

			_HIClassicScreenSetMenuBar(NULL, 0, 0, 0);
			_HIClassicScreenInvalidate(&place);
		}
	}
	if (win->gl)
	{
		CGLSetCurrentContext(win->gl);
		if (win->texture)
			glDeleteTextures(1, &win->texture);
		CGLSetCurrentContext(NULL);
		CGLReleaseContext(win->gl);
	}
	if (win->glWindow)
		CGLDestroyWindow(win->glWindow);
	if (win->window)
	{
		CGSOrderWindow(win->connection, win->window, kCGSOrderOut, 0);
		CGSReleaseWindow(win->connection, win->window);
	}
	if (win->bitmap)
		CGContextRelease(win->bitmap);
	free(win->pixels);
	free(win);
}

// The window of the menu bar (level) or of a menu. Which window system shows them follows from the
// window level: a window system that lets a client place its windows takes the position as it is (X11, as
// a window that no window manager decorates or places), the others place the window by what it is,
// the menu bar along the top of the screen and a menu next to it (see -[CGSWindowWayland role]).
static bool attachBitmap(struct MenuWindow* win);

static Rect rectOfFrame(CGRect frame)
{
	return (Rect) { (short) frame.origin.y, (short) frame.origin.x, (short) (frame.origin.y + frame.size.height),
		(short) (frame.origin.x + frame.size.width) };
}

// On the classic screen the menu bar and the menus are not windows: their bitmaps are put into the screen, and a menu saves the
// pixels behind it, which come back when it closes (Inside Macintosh volume I, Menu Manager)
static struct MenuWindow* createScreenMenuWindow(CGRect frame, CGWindowLevel level)
{
	struct MenuWindow* win = calloc(1, sizeof(*win));

	if (!win)
		return NULL;
	win->screen = true;
	win->bar = level == kCGMainMenuWindowLevel;
	win->frame = frame;
	win->width = (size_t) ceil(frame.size.width);
	win->height = (size_t) ceil(frame.size.height);
	if (!win->bar)
	{
		Rect behind = rectOfFrame(frame);

		win->saved = _HIClassicScreenSaveBits(&behind);
	}
	if (!attachBitmap(win))
		return NULL;
	return win;
}

static void menuDismissed(CGSWindow* window, const CGSToplevelEvent* event, void* info);

// A menu that is tracked holds the pointer and the keyboard of the window system where it can, so that a click anywhere
// else reaches the tracking and ends it. Asked for before the window is shown.
static void holdMenuInput(const struct MenuWindow* win)
{
	CGSWindow* window = [_CGSConnectionForID(win->connection) windowForId: win->window];

	[window setToplevelEventProc: menuDismissed info: NULL];
	[window setToplevelHoldsInputForMenu: YES];
}

static struct MenuWindow* createMenuWindow(CGRect frame, CGWindowLevel level)
{
	if (_HIClassicScreenOn())
		return createScreenMenuWindow(frame, level);

	CGSConnectionID connection = CGSMainConnectionID();

	if (connection == 0 || _CGSNativeDisplay(connection) == NULL)
		return NULL;

	struct MenuWindow* win = calloc(1, sizeof(*win));

	if (!win)
		return NULL;
	win->connection = connection;
	win->frame = frame;
	// the window system's place of the menu: the program's global space may be a part of the host display
	CGPoint hostOffset = _HIClassicHostOffset();

	frame = CGRectOffset(frame, hostOffset.x, hostOffset.y);
	win->width = (size_t) ceil(frame.size.width);
	win->height = (size_t) ceil(frame.size.height);

	bool x11 = _CGSNativeConnectionKind() == CGSNativeConnectionKindX11;

	if (!g_registered)
	{
		// The GL layer has to be told which window system the connection is to. AppKit tells it when
		// it is loaded; an application with no AppKit has nobody else to do it. The platforms are
		// the EGL ones: X11 and Wayland.
		g_registered = true;
		if (x11)
			CGLRegisterNativeDisplay(_CGSNativeDisplay(connection));
		else
			CGLRegisterNativeDisplayForPlatform(_CGSNativeDisplay(connection), kEGLPlatformWayland);
	}
	if (x11)
	{
		// A window that no window manager decorates or places
		// Neither the menu bar nor a menu is a window of the application: they take no keyboard focus from a window of the
		// program, so the active window stays as it is
		if (_CGSCreateDisplayOverlayWindowWithStyle(connection, frame, kCGSWindowStyleNoFocus, &win->window, &win->native) != kCGErrorSuccess)
		{
			free(win);
			return NULL;
		}
		CGSSetWindowLevel(connection, win->window, level);
		if (level == kCGPopUpMenuWindowLevel)
			holdMenuInput(win);
	}
	else
	{
		CGSRegionRef region = NULL;
		CGSSurfaceID surface = 0;

		if (CGSNewRegionWithRect(&frame, &region) != kCGErrorSuccess)
		{
			free(win);
			return NULL;
		}
		CGError error = CGSNewWindow(connection, 0, 0, 0, region, &win->window);

		CGSRegionRelease(region);
		// The level and the style decide what the window system makes of the window, so they are set
		// before it is first used
		if (error == kCGErrorSuccess)
			error = CGSSetWindowLevel(connection, win->window, level);
		if (error == kCGErrorSuccess)
			error = _CGSWindowSetStyle(connection, win->window,
				kCGSWindowStyleBorderless | kCGSWindowStyleNoFocus | kCGSWindowStyleUtility);
		if (error == kCGErrorSuccess && level == kCGPopUpMenuWindowLevel)
			holdMenuInput(win);
		if (error == kCGErrorSuccess)
			error = CGSAddSurface(connection, win->window, &surface);
		if (error == kCGErrorSuccess)
			error = CGSSetSurfaceBounds(connection, win->window, surface, CGRectMake(0, 0, frame.size.width, frame.size.height));
		if (error == kCGErrorSuccess)
		{
			win->native = _CGSNativeWindowForSurfaceID(connection, win->window, surface);
			CGSSetWindowTitle(connection, win->window, CFSTR(""));
			CGSOrderWindow(connection, win->window, kCGSOrderIn, 0);
		}
		if (error != kCGErrorSuccess || !win->native)
		{
			destroyMenuWindow(win);
			return NULL;
		}
	}

	win->glWindow = CGLGetWindow(win->native);
	if (!win->glWindow || CGLCreateContextForWindow(win->glWindow, &win->gl) != kCGLNoError)
	{
		destroyMenuWindow(win);
		return NULL;
	}
	if (!attachBitmap(win))
		return NULL;
	return win;
}

// The bitmap the menu is drawn into; false (and the window is gone) when there is none
static bool attachBitmap(struct MenuWindow* win)
{
	CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();

	win->pixels = calloc(win->width * 4, win->height);
	if (win->pixels)
		win->bitmap = CGBitmapContextCreate(win->pixels, win->width, win->height, 8, win->width * 4, colorSpace, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
	CGColorSpaceRelease(colorSpace);
	if (!win->bitmap)
	{
		destroyMenuWindow(win);
		return false;
	}
	// The drawing code works with the origin at the top-left
	CGContextTranslateCTM(win->bitmap, 0, win->height);
	CGContextScaleCTM(win->bitmap, 1, -1);
	// The classic screen has black and white pixels: no grays at the edges of the text and the lines
	if (win->screen)
	{
		CGContextSetShouldAntialias(win->bitmap, false);
		CGContextSetShouldSmoothFonts(win->bitmap, false);
	}
	return true;
}

// Puts the bitmap in the window
static void presentMenuWindow(struct MenuWindow* win)
{
	if (win->screen)
	{
		Rect place = rectOfFrame(win->frame);

		CGContextFlush(win->bitmap);
		if (win->bar)
			_HIClassicScreenSetMenuBar(win->pixels, win->width, win->height, win->width * 4);
		else
			_HIClassicScreenPutImage(&place, win->pixels, win->width * 4, win->color);
		return;
	}

	CGLContextObj previous = CGLGetCurrentContext();

	if (CGLContextMakeCurrentAndAttachToWindow(win->gl, win->glWindow) != kCGLNoError)
		return;
	if (!win->texture)
		glGenTextures(1, &win->texture);
	glViewport(0, 0, (GLsizei) win->width, (GLsizei) win->height);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, 1, 0, 1, -1, 1);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, win->texture);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	// The bitmap's bytes are B, G, R, A in memory (32-bit little-endian ARGB). GL_UNSIGNED_BYTE reads them in that
	// order on either byte order of the host; a packed 8_8_8_8 type reads words in the program's own byte order, which
	// turned the channels around in a big-endian (ppc) program.
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei) win->width, (GLsizei) win->height, 0, GL_BGRA, GL_UNSIGNED_BYTE, win->pixels);
	glDrawBuffer(GL_BACK);
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	glColor4f(1, 1, 1, 1);
	glBegin(GL_QUADS);
	glTexCoord2f(0, 0); glVertex2f(0, 1);
	glTexCoord2f(1, 0); glVertex2f(1, 1);
	glTexCoord2f(1, 1); glVertex2f(1, 0);
	glTexCoord2f(0, 1); glVertex2f(0, 0);
	glEnd();
	glDisable(GL_TEXTURE_2D);
	CGLFlushDrawable(win->gl);
	CGLSetCurrentContext(previous);
}

// ---------------------------------------------------------------------------------------
// Layout and drawing
// ---------------------------------------------------------------------------------------

enum {
	kBarHeight = 22,
	kItemHeight = 19,
	kMenuPadding = 4,
	kMarkColumn = 21,
	kTitleExtra = 22,
	kBarLeading = 10,
	kMaxLevels = 10,
};

// The metrics of the classic screen's menu bar and menus: the bar is MBarHeight high (20 pixels, Inside Macintosh volume I, Menu
// Manager), an item 16 pixels (the height of a line of the 12-point system font that classic menus use), and a menu has a one-pixel
// outline instead of the padding; the font is 12 points. With a lower menu bar (_HIClassicScreenSetMenuBarHeight) the items are lower
// too: they have the menu bar's height without its line.
static CGFloat barHeight(void)
{
	return _HIClassicScreenOn() ? GetMBarHeight() : kBarHeight;
}

static CGFloat itemHeight(void)
{
	if (!_HIClassicScreenOn())
		return kItemHeight;

	SInt16 bar = _HIClassicScreenMenuBarHeight();

	return bar < 17 ? bar - 1 : 16;
}

// The columns of a menu of the classic screen: from its left side to the marks and to the titles. Where the pixels are half as wide, the
// marks are wider, and so are the columns. GUESS: how much, the books have only pictures.
static CGFloat classicMarkColumn(void)
{
	return _HIClassicScreenPixelsAcross() > 1 ? 6 : _HIClassicScreenIsLow() ? 2 : 4;
}

static CGFloat classicTitleColumn(void)
{
	return _HIClassicScreenPixelsAcross() > 1 ? 22 : 14;
}

// The middle of a line of text in the menu bar. In a low one the text is above the bar's line, with one free line between them if there is
// room, so that the descenders do not touch it. GUESS: one line. In a picture of a menu bar of 13 lines on an Apple IIGS, which has no
// descenders, 2 lines are free below the letters.
static CGFloat classicBarMiddle(void)
{
	CGFloat room = barHeight() - 1, text = room < 16 ? _HIClassicTextHeight() : 0;

	return text > 0 && text + 1 < room ? room - 1 - text / 2 : room / 2;
}

static CGFloat menuPadding(void)
{
	return _HIClassicScreenOn() ? 1 : kMenuPadding;
}

// The style of the item title that is measured or drawn (SetItemStyle); everything else of a menu is plain
static UInt8 g_textFace;

static CTFontRef menuFont(void)
{
	static CTFontRef font, classicFont;
	bool classic = _HIClassicScreenOn();
	CTFontRef* slot = classic ? &classicFont : &font;
	CGFloat size = classic ? 12 : 14;

	if (!*slot)
	{
		*slot = CTFontCreateUIFontForLanguage(kCTFontUIFontMenuItem, size, NULL);
		if (!*slot)
			*slot = CTFontCreateWithName(CFSTR("Helvetica"), size, NULL);
	}
	return *slot;
}

// The menu font in the bold or italic of the item; the plain one when the family has no such face.
// GUESS: outline, shadow, condense and extend are drawn on the classic screen only.
static CTFontRef createStyledMenuFont(void)
{
	CTFontSymbolicTraits traits = ((g_textFace & bold) ? kCTFontBoldTrait : 0) | ((g_textFace & italic) ? kCTFontItalicTrait : 0);
	CTFontRef styled = traits ? CTFontCreateCopyWithSymbolicTraits(menuFont(), 0, NULL, traits, traits) : NULL;

	return styled ? styled : (CTFontRef) CFRetain(menuFont());
}

static CTLineRef createLine(CFStringRef text, CGColorRef color)
{
	CFTypeRef keys[2] = { kCTFontAttributeName, kCTForegroundColorAttributeName };
	CTFontRef font = createStyledMenuFont();
	CFTypeRef values[2] = { font, color };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, color ? 2 : 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef string = CFAttributedStringCreate(NULL, text, attributes);
	CTLineRef line = CTLineCreateWithAttributedString(string);

	CFRelease(string);
	CFRelease(attributes);
	CFRelease(font);
	return line;
}

// Darling's logo takes the place of the Apple logo in a title or item: the Menu Manager's control character $14 (kAppleLogoCharCode,
// the title of the Apple menu), which the Menu Manager of the classic Mac OS drew as the Apple logo, and U+F8FF, which is where
// the Apple logo sits in Mac OS Roman. An outline font of the host has neither as a glyph (it would show its missing-glyph box),
// and the Apple logo is not ours to draw, so the text is split at these characters and the logo is drawn as a small picture
// of its own, one square cell of the picture per pixel of an 11 by 11 silhouette of misc/darling.svg (the same silhouette as the
// glyph of the system font of the classic screen, PROVENANCE.md FONT-2 of the Classic resources) at the size of the font's ascent
static const char* const kLogoRows[11] =
{
	"....###....",
	"...#####...",
	".#########.",
	".#.......#.",
	".#.#####.#.",
	".#.#####.#.",
	".#.#####.#.",
	".#.......#.",
	".#.......#.",
	"###########",
	"###.....###",
};

static bool isLogoChar(UniChar c)
{
	return c == 0x14 || c == 0xF8FF;
}

static CGFloat logoSide(void)
{
	CGFloat side = round(CTFontGetAscent(menuFont()));

	return side < 11 ? 11 : side;
}

// the room the logo takes in a line: its side and a pixel on each side
static CGFloat logoAdvance(void)
{
	return logoSide() + 2;
}

// The next run of the text from index *at: a range of ordinary text (*logo false) or one logo character (*logo true). False at
// the end of the text.
static bool nextRun(CFStringRef text, CFIndex* at, CFRange* range, bool* logo)
{
	CFIndex length = text ? CFStringGetLength(text) : 0;
	CFIndex i = *at;

	if (i >= length)
		return false;
	*logo = isLogoChar(CFStringGetCharacterAtIndex(text, i));
	for (CFIndex end = i + 1; ; end++)
	{
		if (*logo || end >= length || isLogoChar(CFStringGetCharacterAtIndex(text, end)))
		{
			*range = CFRangeMake(i, end - i);
			*at = end;
			return true;
		}
	}
}

static CGFloat runWidth(CFStringRef text)
{
	CTLineRef line = createLine(text, NULL);
	CGFloat width = (CGFloat) CTLineGetTypographicBounds(line, NULL, NULL, NULL);

	CFRelease(line);
	return width;
}

static CGFloat textWidth(CFStringRef text)
{
	CGFloat classicWidth;
	CGFloat width = 0;

	// the classic screen's menus are in the system font of the classic Mac OS, a bitmap font
	if (_HIClassicScreenOn() && _HIClassicTextWidth(text, g_textFace, &classicWidth))
		return classicWidth;

	CFIndex at = 0;
	CFRange range;
	bool logo;

	while (nextRun(text, &at, &range, &logo))
	{
		if (logo)
		{
			width += logoAdvance();
			continue;
		}
		CFStringRef part = CFStringCreateWithSubstring(NULL, text, range);

		width += runWidth(part);
		CFRelease(part);
	}
	return width;
}

// Draws the logo with its left edge at x (the room of logoAdvance() starts there) and its feet on the baseline, in the fill colour
// of the context
static void drawLogo(CGContextRef ctx, CGFloat x, CGFloat baseline)
{
	CGFloat side = logoSide();
	CGFloat cell = side / 11;
	CGFloat left = round(x + 1), top = round(baseline - side);

	CGContextSaveGState(ctx);
	CGContextSetShouldAntialias(ctx, false);
	for (int row = 0; row < 11; row++)
	{
		for (int column = 0; column < 11; column++)
		{
			int end = column;

			if (kLogoRows[row][column] != '#')
				continue;
			while (end < 11 && kLogoRows[row][end] == '#')
				end++;
			CGContextFillRect(ctx, CGRectMake(left + round(column * cell), top + round(row * cell),
				round(end * cell) - round(column * cell), round((row + 1) * cell) - round(row * cell)));
			column = end;
		}
	}
	CGContextRestoreGState(ctx);
}

// Draws the text with its left edge at x and the vertical middle of the line at midY, in the context
// with the origin at the top-left
static void drawTextColor(CGContextRef ctx, CFStringRef text, CGFloat x, CGFloat midY, CGColorRef color, bool rightAligned)
{
	if (_HIClassicScreenOn() && _HIClassicTextDraw(ctx, text, g_textFace, x, midY, color, rightAligned))
		return;

	CGFloat pen = rightAligned ? x - textWidth(text) : x;
	CGFloat baseline = midY + (CTFontGetAscent(menuFont()) - CTFontGetDescent(menuFont())) / 2;

	CFIndex at = 0;
	CFRange range;
	bool logo;

	while (nextRun(text, &at, &range, &logo))
	{
		if (logo)
		{
			CGContextSaveGState(ctx);
			CGContextSetFillColorWithColor(ctx, color);
			drawLogo(ctx, pen, baseline);
			CGContextRestoreGState(ctx);
			pen += logoAdvance();
			continue;
		}

		CFStringRef part = CFStringCreateWithSubstring(NULL, text, range);
		CTLineRef line = createLine(part, color);
		CGFloat ascent, descent;
		CGFloat width = (CGFloat) CTLineGetTypographicBounds(line, &ascent, &descent, NULL);

		CGContextSaveGState(ctx);
		CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(1, -1));
		CGContextSetTextPosition(ctx, pen, midY + (ascent - descent) / 2);
		CTLineDraw(line, ctx);
		if (g_textFace & underline)
		{
			CGContextSetFillColorWithColor(ctx, color);
			CGContextFillRect(ctx, CGRectMake(pen, floor(midY + (ascent - descent) / 2) + 1, width, 1));
		}
		CGContextRestoreGState(ctx);
		CFRelease(line);
		CFRelease(part);
		pen += width;
	}
}

static void drawText(CGContextRef ctx, CFStringRef text, CGFloat x, CGFloat midY, CGFloat gray, CGFloat alpha, bool rightAligned)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceGray();
	CGFloat components[2] = { gray, alpha };
	CGColorRef color = CGColorCreate(space, components);

	drawTextColor(ctx, text, x, midY, color, rightAligned);
	CGColorRelease(color);
	CGColorSpaceRelease(space);
}

struct ItemLayout
{
	CGFloat top;
	CGFloat height;
	bool visible;
};

struct MenuLayout
{
	CGFloat width;
	CGFloat height;       // of the window
	ItemCount count;
	struct ItemLayout* items;
};

static CFStringRef copyKeyEquivalentText(const struct HIMenuItemInfo* info)
{
	if (info->commandKey == 0 && info->glyph == 0)
		return NULL;

	CFMutableStringRef text = CFStringCreateMutable(NULL, 0);

	// The modifier symbols are appended as UTF-16 code units, not as CFSTR literals: the ppc slice is built by GCC, whose CFSTR is a
	// constant 8-bit ASCII string and shows the UTF-8 bytes of a literal that has other characters as Latin-1 characters.
	UniChar symbol;

	if (info->modifiers & kMenuControlModifier)
	{
		symbol = 0x2303; // control
		CFStringAppendCharacters(text, &symbol, 1);
	}
	if (info->modifiers & kMenuOptionModifier)
	{
		symbol = 0x2325; // option
		CFStringAppendCharacters(text, &symbol, 1);
	}
	if (info->modifiers & kMenuShiftModifier)
	{
		symbol = 0x21E7; // shift
		CFStringAppendCharacters(text, &symbol, 1);
	}
	if (!(info->modifiers & kMenuNoCommandModifier))
	{
		symbol = 0x2318; // command
		CFStringAppendCharacters(text, &symbol, 1);
	}

	UniChar key = 0;

	switch (info->glyph)
	{
		case kMenuReturnGlyph: key = 0x21A9; break;
		case kMenuDeleteLeftGlyph: key = 0x232B; break;
		case kMenuDeleteRightGlyph: key = 0x2326; break;
		case kMenuEscapeGlyph: key = 0x238B; break;
		case kMenuLeftArrowGlyph: key = 0x2190; break;
		case kMenuUpArrowGlyph: key = 0x2191; break;
		case kMenuRightArrowGlyph: key = 0x2192; break;
		case kMenuDownArrowGlyph: key = 0x2193; break;
		case kMenuSpaceGlyph: key = 0x2423; break;
		case kMenuTabRightGlyph: key = 0x21E5; break;
		case kMenuPageUpGlyph: key = 0x21DE; break;
		case kMenuPageDownGlyph: key = 0x21DF; break;
		default: break;
	}
	if (!key && info->glyph >= kMenuF1Glyph && info->glyph <= kMenuF12Glyph)
		CFStringAppendFormat(text, NULL, CFSTR("F%d"), info->glyph - kMenuF1Glyph + 1);
	else if (!key && !(info->attributes & kMenuItemAttrUseVirtualKey) && info->commandKey)
	{
		UniChar c = (UniChar) info->commandKey;

		if (c >= 'a' && c <= 'z')
			c = (UniChar) (c - 'a' + 'A');
		CFStringAppendCharacters(text, &c, 1);
	}
	else if (key)
		CFStringAppendCharacters(text, &key, 1);
	return text;
}

// The icon of an item, between the mark and the text (Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager, "Icons in Menu
// Items"): the resource whose ID is the icon number plus 256, a color icon ('cicn') before an 'ICON' of 32 by 32 pixels, either
// reduced to half, or an 'SICN' of 16 by 16; or what SetMenuItemIconHandle gave the item.
struct ItemIcon
{
	UInt8 type;             // a kMenu...Type of the picture; kMenuNoIcon for an item without an icon
	int width, height;      // as it is drawn, in points
	int bits;               // the side of a 1-bit picture
	Handle picture;         // NULL when it is missing, which leaves the room empty
	SInt16 colorID;         // a 'cicn' resource, when there is no picture
};

enum { kIconGap = 4 };

#if !__LP64__
extern int _HIIconRenderPixels(const void* icon, Boolean isSuite, int width, int height, IconTransformType transform, uint8_t* argb);
#endif

static struct ItemIcon bitmapIcon(Handle picture, int side, int bits)
{
	if (picture && (!*picture || GetHandleSize(picture) < bits * bits / 8))
		picture = NULL;
	return (struct ItemIcon) { kMenuIconType, side, side, bits, picture, 0 };
}

#if !__LP64__
// The size of the color icon of the resource, which is drawn as it is, or reduced to half
static bool colorIcon(SInt16 resourceID, int shrink, struct ItemIcon* icon)
{
	Handle resource = GetResource('cicn', resourceID);

	if (!resource || !*resource || GetHandleSize(resource) < 14)
		return false;

	// the bounds of the icon's pixel map, which the Resource Manager hands out in the byte order of this machine
	SInt16 bounds[4];

	memcpy(bounds, *resource + 6, sizeof(bounds));
	*icon = (struct ItemIcon) { kMenuColorIconType, (bounds[3] - bounds[1]) / shrink, (bounds[2] - bounds[0]) / shrink, 0, NULL, resourceID };
	return icon->width > 0 && icon->height > 0 && icon->width <= 1024 && icon->height <= 1024;
}
#endif

static struct ItemIcon itemIcon(const struct HIMenuItemInfo* info)
{
	struct ItemIcon icon = { kMenuNoIcon, 0, 0, 0, NULL, 0 };

	switch (info->iconType)
	{
		case kMenuIconType:
			return bitmapIcon(info->icon, 32, 32);
		case kMenuShrinkIconType:
			return bitmapIcon(info->icon, 16, 32);
		case kMenuSmallIconType:
			return bitmapIcon(info->icon, 16, 16);
#if !__LP64__
		case kMenuColorIconType:
		{
			CIconHandle color = (CIconHandle) info->icon;

			if (color && *color)
			{
				const Rect* r = &(*color)->iconPMap.bounds;

				if (r->right > r->left && r->bottom > r->top && r->right - r->left <= 1024 && r->bottom - r->top <= 1024)
					icon = (struct ItemIcon) { kMenuColorIconType, r->right - r->left, r->bottom - r->top, 0, info->icon, 0 };
			}
			return icon;
		}
#endif
		case kMenuIconSuiteType:
		case kMenuIconRefType:
			if (info->icon)
				icon = (struct ItemIcon) { info->iconType, 16, 16, 0, info->icon, 0 };
			return icon;
		case kMenuCGImageRefType:
		{
			CGImageRef image = (CGImageRef) info->icon;

			if (image && CGImageGetWidth(image) <= 1024 && CGImageGetHeight(image) <= 1024)
				icon = (struct ItemIcon) { kMenuCGImageRefType, (int) CGImageGetWidth(image), (int) CGImageGetHeight(image), 0, info->icon, 0 };
			return icon;
		}
		case kMenuNoIcon:
			break;
		default:
			// GUESS: system icon selectors and icon resources by type are not drawn and get no room
			return icon;
	}
	if (info->iconID == 0 || info->formCode == 0x1C)
		return icon;

	SInt16 resourceID = (SInt16) (info->iconID + 256);
	bool reduced = info->formCode == 0x1D || info->formCode == 0x1E;

#if !__LP64__
	if (colorIcon(resourceID, reduced ? 2 : 1, &icon))
		return icon;
#endif
	if (info->formCode == 0x1E)
		return bitmapIcon(GetResource('SICN', resourceID), 16, 16);
	return bitmapIcon(GetResource('ICON', resourceID), reduced ? 16 : 32, 32);
}

static CGFloat itemIconAdvance(const struct HIMenuItemInfo* info)
{
	int width = itemIcon(info).width;

	return width ? width + kIconGap : 0;
}

// QUIRK: an item with an icon is 4 points higher than the icon, and 21 points high with one of 16 points; the menu is wider by the
// icon and 4 points; a missing 'ICON' or 'SICN' keeps its room. The heights and the gap are not documented. Evidence: black-box
// observation on macOS 10.14.4 (i386, tier 2) with CalcMenuSize, for 'ICON', 'SICN', color icons of 12, 16, 32 and 48 pixels, icon
// suites, IconRefs and images of 16, 32 and 64 pixels. Test: carbon_menu_item_icons, carbon_menu_item_color_icons. GUESS: on the
// classic screen an item with an icon of 16 pixels keeps the 16 pixels of an item.
static CGFloat itemHeightWithIcon(const struct HIMenuItemInfo* info)
{
	int side = itemIcon(info).height;
	CGFloat height = side == 0 ? 0 : side == 16 ? (_HIClassicScreenOn() ? 16 : 21) : side + 4;

	return MAX(height, itemHeight());
}

// A 1-bit picture in the fill color of the context. A reduced icon has a pixel where one of the four pixels it stands for is set
// (GUESS).
static void drawBitmapIcon(CGContextRef ctx, struct ItemIcon icon, CGFloat x, CGFloat top)
{
	const UInt8* bits = (const UInt8*) *icon.picture;
	int rowBytes = icon.bits / 8, step = icon.bits / icon.width;

	for (int row = 0; row < icon.height; row++)
		for (int column = 0; column < icon.width; column++)
		{
			bool set = false;

			for (int i = 0; i < step * step; i++)
			{
				int px = column * step + i % step, py = row * step + i / step;

				if (bits[py * rowBytes + px / 8] >> (7 - px % 8) & 1)
					set = true;
			}
			if (set)
				CGContextFillRect(ctx, CGRectMake(x + column, top + row, 1, 1));
		}
}

// QuickDraw's color icons and the icon suites are 32-bit only
#if !__LP64__
// The picture of a color icon or of a suite, stretched to the size it is drawn in
static CGImageRef createIconImage(const void* picture, bool suite, int width, int height, bool dimmed)
{
	CFMutableDataRef data = CFDataCreateMutable(NULL, 0);

	CFDataSetLength(data, (CFIndex) width * height * 4);
	if (!_HIIconRenderPixels(picture, suite, width, height, dimmed ? kTransformDisabled : kTransformNone, CFDataGetMutableBytePtr(data)))
	{
		CFRelease(data);
		return NULL;
	}

	CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGImageRef image = CGImageCreate(width, height, 8, 32, (size_t) width * 4, space,
		kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Big, provider, NULL, false, kCGRenderingIntentDefault);

	CGColorSpaceRelease(space);
	CGDataProviderRelease(provider);
	CFRelease(data);
	return image;
}
#endif

// Draws the icon with its left edge at x, in the y-down context of a menu. A 1-bit picture takes the fill color of the context; the
// others have their own colors and are dimmed with the disabled transform of the Icon Manager (an image with half the opacity, GUESS).
static void drawItemIcon(CGContextRef ctx, struct ItemIcon icon, CGFloat x, CGFloat midY, bool dimmed)
{
	CGFloat top = floor(midY) - icon.height / 2;

	if (icon.type == kMenuIconType)
	{
		if (icon.picture)
			drawBitmapIcon(ctx, icon, x, top);
		return;
	}
	if (icon.type == kMenuNoIcon)
		return;

	CGImageRef image = NULL;

#if !__LP64__
	if (icon.type == kMenuColorIconType)
	{
		CIconHandle color = icon.picture ? (CIconHandle) icon.picture : GetCIcon(icon.colorID);

		if (color)
		{
			image = createIconImage(color, false, icon.width, icon.height, dimmed);
			if (!icon.picture)
				DisposeCIcon(color);
		}
	}
	else if (icon.type == kMenuIconSuiteType)
		image = createIconImage(icon.picture, true, icon.width, icon.height, dimmed);
	else
#endif
	if (icon.type == kMenuCGImageRefType)
		image = CGImageRetain((CGImageRef) icon.picture);

	CGContextSaveGState(ctx);
	CGContextTranslateCTM(ctx, x, top + icon.height);
	CGContextScaleCTM(ctx, 1, -1);

	CGRect bounds = CGRectMake(0, 0, icon.width, icon.height);

	if (icon.type == kMenuIconRefType)
		PlotIconRefInContext(ctx, &bounds, kAlignNone, dimmed ? kTransformDisabled : kTransformNone, NULL, kPlotIconRefNormalFlags,
			(IconRef) icon.picture);
	else if (image)
	{
		if (dimmed && icon.type == kMenuCGImageRefType)
			CGContextSetAlpha(ctx, 0.5);
		CGContextDrawImage(ctx, bounds, image);
	}
	CGContextRestoreGState(ctx);
	CGImageRelease(image);
}

static void computeLayout(MenuRef menu, struct MenuLayout* layout)
{
	ItemCount count = _HIMenuItemCount(menu);
	CGFloat maxText = 0, maxKey = 0, y = menuPadding();
	bool anySubmenu = false;
	SInt16 separatorHeight = 12;

	GetThemeMenuSeparatorHeight(&separatorHeight);
	if (_HIClassicScreenOn())
		separatorHeight = (SInt16) itemHeight();
	layout->count = count;
	layout->items = calloc(count + 1, sizeof(struct ItemLayout));
	for (ItemCount i = 0; i < count; i++)
	{
		struct HIMenuItemInfo info;

		_HIMenuGetItem(menu, (MenuItemIndex) (i + 1), &info);
		struct ItemLayout* item = &layout->items[i];

		item->visible = !(info.attributes & kMenuItemAttrHidden);
		if (!item->visible)
			continue;
		item->top = y;
		if (info.attributes & kMenuItemAttrSeparator)
			item->height = separatorHeight;
		else
		{
			item->height = itemHeightWithIcon(&info);
			g_textFace = info.style;
			CGFloat w = textWidth(info.title) + info.indent * 12 + itemIconAdvance(&info);
			g_textFace = 0;

			if (info.submenu)
				anySubmenu = true;

			if (w > maxText)
				maxText = w;
			CFStringRef key = copyKeyEquivalentText(&info);

			if (key)
			{
				CGFloat kw = textWidth(key);

				if (kw > maxKey)
					maxKey = kw;
				CFRelease(key);
			}
		}
		y += item->height;
	}
	// right of the widest title: 20 points; with key equivalents 23 points, the keys and 9 points; with a submenu
	// arrow its column of 39 points
	CGFloat trailing = 20;

	if (maxKey > 0 && 23 + maxKey + 9 > trailing)
		trailing = 23 + maxKey + 9;
	if (anySubmenu && trailing < 39)
		trailing = 39;
	CGFloat before = kMarkColumn;

	if (_HIClassicScreenOn() && _HIClassicScreenPixelsAcross() > 1)
	{
		// the wider column of the marks, lines and arrow
		before += classicTitleColumn() - 14;
		trailing += anySubmenu ? 8 : 4;
	}
	layout->width = ceil(before + maxText + trailing);
	if (layout->width < 80)
		layout->width = 80;
	layout->height = y + menuPadding() + (_HIClassicScreenOn() ? 1 : 0);	// (the shadow)
}

// menuWidth and menuHeight of a standard menu (CalcMenuSize): its width as it is drawn, and the height of its items
void _HIMenuStandardSize(MenuRef menu, SInt16* width, SInt16* height)
{
	struct MenuLayout layout;
	CGFloat h = 0;

	computeLayout(menu, &layout);
	for (ItemCount i = 0; i < layout.count; i++)
		if (layout.items[i].visible)
			h += layout.items[i].height;
	*width = (SInt16) layout.width;
	*height = (SInt16) ceil(h);
	free(layout.items);
}

// A pixel of the bitmap (32-bit, the first row the top one) of a menu of the classic screen
static uint8_t* bitmapPixel(struct MenuWindow* win, size_t x, size_t y)
{
	return (uint8_t*) win->pixels + y * win->width * 4 + x * 4;
}

// The text of a disabled item of the classic screen is dimmed as the Menu Manager of the classic Mac OS dims it: every other pixel
// takes the background color (white), in a checkerboard (Inside Macintosh volume I, Menu Manager: a disabled item is dimmed)
static void dimRect(struct MenuWindow* win, CGRect rect, CGFloat red, CGFloat green, CGFloat blue)
{
	// (the bitmap's bytes are B, G, R, A)
	const uint8_t pixel[4] = { (uint8_t) (blue * 255), (uint8_t) (green * 255), (uint8_t) (red * 255), 0xFF };

	CGContextFlush(win->bitmap);
	for (size_t y = (size_t) MAX(rect.origin.y, 0); y < (size_t) MIN(rect.origin.y + rect.size.height, win->height); y++)
		for (size_t x = (size_t) MAX(rect.origin.x, 0); x < (size_t) MIN(rect.origin.x + rect.size.width, win->width); x++)
			if ((x + y) & 1)
				memcpy(bitmapPixel(win, x, y), pixel, 4);
}

static void fillGray(CGContextRef ctx, CGRect rect, CGFloat gray)
{
	CGContextSetGrayFillColor(ctx, gray, 1);
	CGContextFillRect(ctx, rect);
}

// A color of the classic screen: the one of the menu color information table, or the standard black or white
struct MenuInk
{
	CGFloat red, green, blue;
};

static struct MenuInk menuInk(MenuRef menu, MenuItemIndex item, enum MCTablePart part, CGFloat standard)
{
	struct MenuInk ink = { standard, standard, standard };

#if !__LP64__
	RGBColor color;

	if (_HIMenuColor(menu ? GetMenuID(menu) : 0, item, part, &color))
		ink = (struct MenuInk) { color.red / 65535.0, color.green / 65535.0, color.blue / 65535.0 };
#endif
	return ink;
}

static void fillInk(CGContextRef ctx, CGRect rect, struct MenuInk ink)
{
	CGContextSetRGBFillColor(ctx, ink.red, ink.green, ink.blue, 1);
	CGContextFillRect(ctx, rect);
}

static void drawInkText(CGContextRef ctx, CFStringRef text, CGFloat x, CGFloat midY, struct MenuInk ink, CGFloat alpha, bool rightAligned)
{
	CGColorRef color = CGColorCreateGenericRGB(ink.red, ink.green, ink.blue, alpha);

	drawTextColor(ctx, text, x, midY, color, rightAligned);
	CGColorRelease(color);
}

// A menu of the classic screen (Inside Macintosh volume I, Menu Manager): white, a one-pixel black outline and a one-pixel shadow
// along the right and the bottom; the chosen item is inverted, a disabled one dimmed, a divider a dotted line
static void drawClassicMenu(struct MenuWindow* win, MenuRef menu, const struct MenuLayout* layout, MenuItemIndex hilited)
{
	CGContextRef ctx = win->bitmap;
	CGFloat w = layout->width, h = layout->height;
	CGFloat line = _HIClassicScreenPixelsAcross();	// the width of a vertical line

	CGContextClearRect(ctx, CGRectMake(0, 0, win->width, win->height));
	fillGray(ctx, CGRectMake(line, 1, w - line, h - 1), 0);	// the shadow
	fillGray(ctx, CGRectMake(0, 0, w - line, h - 1), 0);	// the outline
	struct MenuInk background = menuInk(menu, 0, kMCPartMenu, 1);

	fillInk(ctx, CGRectMake(line, 1, w - 3 * line, h - 3), background);
	for (ItemCount i = 0; i < layout->count; i++)
	{
		struct HIMenuItemInfo info;
		const struct ItemLayout* position = &layout->items[i];

		if (!position->visible)
			continue;
		_HIMenuGetItem(menu, (MenuItemIndex) (i + 1), &info);

		CGRect itemRect = CGRectMake(line, position->top, w - 3 * line, position->height);
		bool disabled = (info.attributes & kMenuItemAttrDisabled) != 0 || !_HIMenuIsEnabled(menu);
		CGFloat mid = position->top + position->height / 2;

		if (info.attributes & kMenuItemAttrSeparator)
		{
			for (CGFloat x = line; x < w - 2 * line; x += 2)
				fillGray(ctx, CGRectMake(x, floor(mid), 1, 1), 0);
			continue;
		}

		bool selected = !disabled && hilited == i + 1;
		MenuItemIndex index = (MenuItemIndex) (i + 1);
		struct MenuInk markInk = menuInk(menu, index, kMCPartMark, 0);
		struct MenuInk textInk = menuInk(menu, index, kMCPartText, 0);
		struct MenuInk keyInk = menuInk(menu, index, kMCPartKey, 0);

		// The chosen item is inverted: the background color on the color of its text
		if (selected)
		{
			fillInk(ctx, itemRect, textInk);
			markInk = textInk = keyInk = background;
		}
		if (info.mark)
		{
			UniChar mark = info.mark == checkMark ? 0x2713 : (UniChar) info.mark;
			CFStringRef text = CFStringCreateWithCharacters(NULL, &mark, 1);

			drawInkText(ctx, text, classicMarkColumn(), mid, markInk, 1, false);
			CFRelease(text);
		}
		// an icon with colors of its own is shown in them, also on a screen of 8 bits
		if (itemIcon(&info).type >= kMenuColorIconType)
			win->color = true;
		CGContextSetRGBFillColor(ctx, textInk.red, textInk.green, textInk.blue, 1);
		drawItemIcon(ctx, itemIcon(&info), classicTitleColumn() + info.indent * 12, mid, disabled || (info.attributes & kMenuItemAttrIconDisabled));
		g_textFace = info.style;
		drawInkText(ctx, info.title, classicTitleColumn() + info.indent * 12 + itemIconAdvance(&info), mid, textInk, 1, false);
		g_textFace = 0;

		CFStringRef key = copyKeyEquivalentText(&info);

		if (key)
		{
			drawInkText(ctx, key, w - (info.submenu ? 30 : 8) - 4 * (line - 1), mid, keyInk, 1, true);
			CFRelease(key);
		}
		// An item with a submenu has a triangle pointing right (Macintosh Toolbox Essentials, Menu Manager, "Hierarchical
		// Menus"). GUESS: 6 pixels wide, 11 high, 8 from the outline
		// (a lower one, 4 and 7, in the lower items of a low screen)
		int columns = position->height < 13 ? 4 : 6;

		if (info.submenu)
			for (int column = 0; column < columns; column++)
				fillInk(ctx, CGRectMake(w - (9 + columns - column) * line, floor(mid) - columns + 1 + column, line, 2 * (columns - column) - 1), textInk);
		if (disabled)
			dimRect(win, itemRect, background.red, background.green, background.blue);
	}
}

// The line around an open menu, as AppKit draws it (see kCGSWindowEdgeGrayLight): over the outermost pixels of the
// menu's window, after the items, so that the menu keeps its size and its items their places.
static void drawMenuEdge(CGContextRef ctx, CGFloat width, CGFloat height)
{
	fillGray(ctx, CGRectMake(0, 0, width, 1), kCGSWindowEdgeGrayLight);
	fillGray(ctx, CGRectMake(0, height - 1, width, 1), kCGSWindowEdgeGrayLight);
	fillGray(ctx, CGRectMake(0, 0, 1, height), kCGSWindowEdgeGrayLight);
	fillGray(ctx, CGRectMake(width - 1, 0, 1, height), kCGSWindowEdgeGrayLight);
}

static void drawMenu(struct MenuWindow* win, MenuRef menu, const struct MenuLayout* layout, MenuItemIndex hilited)
{
	CGContextRef ctx = win->bitmap;

	if (win->screen)
	{
		drawClassicMenu(win, menu, layout, hilited);
		return;
	}

	CGRect menuRect = CGRectMake(0, kMenuPadding, layout->width, layout->height - 2 * kMenuPadding);
	HIThemeMenuDrawInfo menuInfo = { kHIThemeMenuDrawInfoVersionZero, kThemeMenuTypePullDown, 0, 0, 0, 0, 0 };

	CGContextClearRect(ctx, CGRectMake(0, 0, win->width, win->height));
	HIThemeDrawMenuBackground(&menuRect, &menuInfo, ctx, kHIThemeOrientationInverted);

	for (ItemCount i = 0; i < layout->count; i++)
	{
		struct HIMenuItemInfo info;
		const struct ItemLayout* position = &layout->items[i];

		if (!position->visible)
			continue;
		_HIMenuGetItem(menu, (MenuItemIndex) (i + 1), &info);
		CGRect itemRect = CGRectMake(0, position->top, layout->width, position->height);
		bool disabled = (info.attributes & kMenuItemAttrDisabled) != 0 || !_HIMenuIsEnabled(menu);
		HIThemeMenuItemDrawInfo itemInfo;

		itemInfo.version = 0;
		itemInfo.itemType = info.submenu ? kThemeMenuItemHierarchical : kThemeMenuItemPlain;
		itemInfo.state = disabled ? kThemeMenuDisabled : (hilited == i + 1 ? kThemeMenuSelected : kThemeMenuActive);

		if (info.attributes & kMenuItemAttrSeparator)
		{
			HIThemeDrawMenuSeparator(&menuRect, &itemRect, &itemInfo, ctx, kHIThemeOrientationInverted);
			continue;
		}
		HIThemeDrawMenuItem(&menuRect, &itemRect, &itemInfo, ctx, kHIThemeOrientationInverted, NULL);

		bool selected = itemInfo.state == kThemeMenuSelected;
		CGFloat gray = selected ? 1 : 0;
		CGFloat alpha = disabled ? 0.247 : (selected ? 1 : 0.847);
		CGFloat mid = position->top + position->height / 2;

		if (info.mark)
		{
			UniChar mark = info.mark == checkMark ? 0x2713 : (UniChar) info.mark;
			CFStringRef text = CFStringCreateWithCharacters(NULL, &mark, 1);

			drawText(ctx, text, 6, mid, gray, alpha, false);
			CFRelease(text);
		}
		CGContextSetGrayFillColor(ctx, gray, alpha);
		drawItemIcon(ctx, itemIcon(&info), kMarkColumn + info.indent * 12, mid, disabled || (info.attributes & kMenuItemAttrIconDisabled));
		g_textFace = info.style;
		drawText(ctx, info.title, kMarkColumn + info.indent * 12 + itemIconAdvance(&info), mid, gray, alpha, false);
		g_textFace = 0;
		CFStringRef key = copyKeyEquivalentText(&info);

		if (key)
		{
			drawText(ctx, key, layout->width - (info.submenu ? 30 : 9), mid, gray, alpha, true);
			CFRelease(key);
		}
	}
	drawMenuEdge(ctx, win->width, win->height);
}

// ---------------------------------------------------------------------------------------
// The menu bar
// ---------------------------------------------------------------------------------------

struct BarTitle
{
	MenuRef menu;
	CGFloat left;
	CGFloat width;
	CGFloat inset;           // from the left end of the title to its text
	CFStringRef text;
};

static struct MenuWindow* g_barWindow;

static CGRect mainDisplayBounds(void)
{
	return CGDisplayBounds(CGMainDisplayID());
}

static ItemCount copyBarTitles(struct BarTitle** outTitles)
{
	MenuRef* menus;
	ItemCount count = _HICopyMenuBarMenus(&menus);
	struct BarTitle* titles = calloc(count + 1, sizeof(struct BarTitle));
	bool classic = _HIClassicScreenOn();
	CGFloat x = classic ? _HIClassicScreenMenuBarStart() : kBarLeading;

	for (ItemCount i = 0; i < count; i++)
	{
		CFStringRef title = _HIMenuTitle(menus[i]);

		titles[i].menu = menus[i];
		titles[i].text = title ? CFRetain(title) : CFSTR("");
		titles[i].left = x;
		SInt16 given = classic ? _HIMenuClassicTitleWidth(menus[i]) : 0;

		titles[i].width = given ? given : ceil(textWidth(titles[i].text)) + kTitleExtra;
		titles[i].inset = given ? 0 : kTitleExtra / 2;
		x += titles[i].width;
	}
	free(menus);
	*outTitles = titles;
	return count;
}

static void freeBarTitles(struct BarTitle* titles, ItemCount count)
{
	for (ItemCount i = 0; i < count; i++)
	{
		CFRelease(titles[i].text);
		CFRelease((CFTypeRef) titles[i].menu);
	}
	free(titles);
}

// The menu bar of the classic screen (Inside Macintosh volume I, Menu Manager): white with a black line along its bottom, the titles
// in black, the highlighted one inverted, a disabled one dimmed
static void drawClassicBar(CGContextRef ctx, size_t width, struct BarTitle* titles, ItemCount count, MenuRef selected)
{
	CGFloat height = barHeight();

	CGContextClearRect(ctx, CGRectMake(0, 0, width, height));
	struct MenuInk background = menuInk(NULL, 0, kMCPartBar, 1);

	fillInk(ctx, CGRectMake(0, 0, width, height), background);
	fillGray(ctx, CGRectMake(0, height - 1, width, 1), 0);
	for (ItemCount i = 0; i < count; i++)
	{
		bool isSelected = titles[i].menu == selected || (!selected && _HIHilitedMenuID() != 0 && GetMenuID(titles[i].menu) == _HIHilitedMenuID());
		bool disabled = !_HIMenuIsEnabled(titles[i].menu);

		struct MenuInk ink = menuInk(titles[i].menu, 0, kMCPartTitle, 0), behind = background;

		if (isSelected)
		{
			fillInk(ctx, CGRectMake(titles[i].left, 0, titles[i].width, height - 1), ink);
			behind = ink;
			ink = background;
		}
		drawInkText(ctx, titles[i].text, titles[i].left + titles[i].inset, classicBarMiddle(), ink, 1, false);
		// The letters of the classic screen have no gray in between: a disabled title is dimmed like a disabled item (dimRect)
		for (int y = 0; disabled && y < height - 1; y++)
			for (int x = (int) titles[i].left; x < titles[i].left + titles[i].width; x++)
				if ((x + y) & 1)
					fillInk(ctx, CGRectMake(x, y, 1, 1), behind);
	}
	// A low bar is that of the Apple IIGS, an outlined rectangle (Apple IIGS Toolbox Reference, volume 1, chapter 13, "Menu bars")
	if (height < 17)
	{
		CGFloat side = _HIClassicScreenPixelsAcross();

		fillGray(ctx, CGRectMake(0, 0, width, 1), 0);
		fillGray(ctx, CGRectMake(0, 0, side, height), 0);
		fillGray(ctx, CGRectMake(width - side, 0, side, height), 0);
	}
}

static void drawBarInto(CGContextRef ctx, size_t width, struct BarTitle* titles, ItemCount count, MenuRef selected)
{
	HIRect bounds = CGRectMake(0, 0, width, kBarHeight);
	HIThemeMenuBarDrawInfo barInfo = { 0, kThemeMenuBarNormal, 0 };

	if (_HIClassicScreenOn())
	{
		drawClassicBar(ctx, width, titles, count, selected);
		return;
	}

	CGContextClearRect(ctx, bounds);
	HIThemeDrawMenuBarBackground(&bounds, &barInfo, ctx, kHIThemeOrientationInverted);
	for (ItemCount i = 0; i < count; i++)
	{
		HIRect titleRect = CGRectMake(titles[i].left, 0, titles[i].width, kBarHeight);
		bool isSelected = titles[i].menu == selected || (!selected && _HIHilitedMenuID() != 0 && GetMenuID(titles[i].menu) == _HIHilitedMenuID());
		HIThemeMenuTitleDrawInfo titleInfo = { 0, isSelected ? kThemeMenuSelected : kThemeMenuActive, 0, 0 };
		HIRect label;
		bool disabled = !_HIMenuIsEnabled(titles[i].menu);

		HIThemeDrawMenuTitle(&bounds, &titleRect, &titleInfo, ctx, kHIThemeOrientationInverted, &label);
		drawText(ctx, titles[i].text, titles[i].left + titles[i].inset, kBarHeight / 2, isSelected ? 1 : 0, disabled ? 0.247 : 0.847, false);
	}
}

struct StripDrawing
{
	struct BarTitle* titles;
	ItemCount count;
	MenuRef selected;
};

static void drawStrip(WindowRef window, CGRect strip, void* context)
{
	const struct StripDrawing* drawing = context;
	struct BarTitle* titles = drawing->titles;
	ItemCount count = drawing->count;
	MenuRef selected = drawing->selected;
	{
		size_t width = (size_t) ceil(strip.size.width), height = (size_t) ceil(strip.size.height);

		if (width == 0 || height == 0)
			return;

		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef ctx = CGBitmapContextCreate(NULL, width, height, 8, width * 4, space,
			kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);

		CGColorSpaceRelease(space);
		if (!ctx)
			return;
		// The drawing code works with the origin at the top-left
		CGContextTranslateCTM(ctx, 0, height);
		CGContextScaleCTM(ctx, 1, -1);
		drawBarInto(ctx, width, titles, count, selected);

		CGImageRef image = CGBitmapContextCreateImage(ctx);

		if (image)
		{
			_HIWindowDrawStrip(window, image);
			CGImageRelease(image);
		}
		CGContextRelease(ctx);
	}
}

// The strips of the windows that carry the menu bar: the same drawing, in the width of each window
static void drawStrips(struct BarTitle* titles, ItemCount count, MenuRef selected)
{
	struct StripDrawing drawing = { titles, count, selected };

	_HIWindowsForEachStrip(drawStrip, &drawing);
}

// Draws what is on screen of the menu bar: the menu bar window if there is one, and the strips
static void redrawBar(MenuRef selected)
{
	struct BarTitle* titles;
	ItemCount count = copyBarTitles(&titles);

	if (g_barWindow)
	{
		drawBarInto(g_barWindow->bitmap, g_barWindow->width, titles, count, selected);
		presentMenuWindow(g_barWindow);
	}
	drawStrips(titles, count, selected);
	freeBarTitles(titles, count);
}

// Where the menu bar is shown. The strips are wanted by the policy of AppKit (see the comment at the top of
// the file), fixed at first use because the frames of the windows depend on it.
static bool g_stripsPolicy;
static bool g_stripMainOnly;   // in the main window only, not in each window that can carry one

static void readStripsPolicy(void)
{
	g_stripsPolicy = _CGSMenuBarUsesWindows();
	g_stripMainOnly = g_stripsPolicy && _CGSMenuStripOnMainWindowOnly();
}

static bool stripsPolicy(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;

	pthread_once(&once, readStripsPolicy);
	return g_stripsPolicy;
}

static bool g_barRequested;        // DrawMenuBar() was called: the application has a menu bar to show
static bool g_barInvalid = true;
static char g_stripOwner;          // identifies this framework to _CGSMenuStripSetCarried()
static CFAbsoluteTime g_notOwnedSince;   // the menu bar owner is another application since then, or 0
static CFRunLoopTimerRef g_hideTimer;
static CFRunLoopObserverRef g_observer;
// How long the menu bar window stays after the application stopped owning the menu bar: the owner is often
// not known for a moment between two windows of the application (AppKit's NSMenuBarController waits as long)
static const CFTimeInterval kBarHideDelay = 0.5;

static ItemCount barMenuCount(void)
{
	MenuRef* menus = NULL;
	ItemCount count = _HICopyMenuBarMenus(&menus);

	for (ItemCount i = 0; i < count; i++)
		CFRelease((CFTypeRef) menus[i]);
	free(menus);
	return count;
}

bool _HIMenuStripsWanted(void)
{
	return g_barRequested && !_CGSMenuBarHidden() && stripsPolicy() && barMenuCount() > 0;
}

bool _HIMenuStripsMainWindowOnly(void)
{
	return stripsPolicy() && g_stripMainOnly;
}

bool _HIMenuStripGoesToMainWindow(bool haveWindow, bool madeMain)
{
	if (madeMain)
		_CGSMenuStripWindowMadeMain(&g_stripOwner);
	_CGSMenuStripSetHasMainWindow(&g_stripOwner, haveWindow);
	return haveWindow && _CGSMenuStripGoesToOwner(&g_stripOwner);
}

// Whether another application owns the menu bar. With no owner known (nothing reported to CoreGraphics) it is
// this one's, as this was the menu bar's only place before.
static bool ownedByOther(void)
{
	pid_t owner = 0;

	return _CGSGetMenuBarOwnerProcess(&owner) == kCGErrorSuccess && owner != getpid();
}

static void refreshMenuBars(void);
static void cancelHideTimer(void);

static void hideTimerFired(CFRunLoopTimerRef timer, void* info)
{
	cancelHideTimer();
	refreshMenuBars();
}

static void cancelHideTimer(void)
{
	if (g_hideTimer)
	{
		CFRunLoopTimerInvalidate(g_hideTimer);
		CFRelease(g_hideTimer);
		g_hideTimer = NULL;
	}
}

// Whether the menu bar window along the top of the main display is wanted: the application has a menu bar and
// it is visible, no visible window carries it as a strip, and the application owns it
static bool barWanted(void)
{
	if (!g_barRequested || !IsMenuBarVisible())
		return false;
	// The classic screen has its menu bar along its own top: no window of the window system, no strips
	if (_HIClassicScreenOn())
		return true;
	// A captured display shows nothing but what the application draws on it
	if (_CGSMenuBarHidden())
		return false;
	if (stripsPolicy() && (_HIWindowsAnyStripVisible() || _CGSMenuStripCarriedByOthers(&g_stripOwner)))
		return false;
	// The menu bar window of AppKit, in the same process, is the process's bar already
	if (!g_barWindow && _CGSMenuBarWindowShownByOthers(&g_stripOwner))
		return false;
	if (ownedByOther())
	{
		CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();

		// An application that does not own the menu bar any more gives its bar up after a moment, which
		// is no flicker for the moment between two windows
		if (g_notOwnedSince == 0)
			g_notOwnedSince = now;
		if (!g_hideTimer && g_barWindow)
		{
			g_hideTimer = CFRunLoopTimerCreate(NULL, now + kBarHideDelay, 0, 0, 0, hideTimerFired, NULL);
			CFRunLoopAddTimer(CFRunLoopGetMain(), g_hideTimer, kCFRunLoopCommonModes);
		}
		return g_barWindow && now - g_notOwnedSince < kBarHideDelay;
	}
	g_notOwnedSince = 0;
	cancelHideTimer();
	return true;
}

// Shows or hides the menu bar window
static void updateBarWindow(void)
{
	// The bar of the classic screen is as wide as the screen, which can change (_HIClassicScreenSetMode)
	bool otherWidth = g_barWindow && g_barWindow->screen && g_barWindow->frame.size.width != mainDisplayBounds().size.width;

	if (otherWidth || !barWanted())
	{
		if (g_barWindow)
		{
			// Taken out before it goes: the window system can deliver events (an activation) while the window is
			// destroyed, and what they do must not find it again
			struct MenuWindow* bar = g_barWindow;

			g_barWindow = NULL;
			destroyMenuWindow(bar);
		}
		if (!otherWidth)
			return;
	}
	if (!g_barWindow)
	{
		CGRect display = mainDisplayBounds();

		g_barWindow = createMenuWindow(CGRectMake(display.origin.x, display.origin.y, display.size.width, barHeight()), kCGMainMenuWindowLevel);
	}
}

// Tells the other frameworks of the process whether there is a menu bar window
static void publishBarWindow(void)
{
	_CGSMenuBarWindowSetShown(&g_stripOwner, g_barWindow != NULL && !g_barWindow->screen);
}

// The windows that are shown, the bar or the strips are not what they should be: with the policy, the
// application's windows (of any framework in the process) and the owner of the menu bar as they are now
static void observeBeforeWaiting(CFRunLoopObserverRef observer, CFRunLoopActivity activity, void* info)
{
	if (!g_barRequested)
		return;
	if (_HIWindowsUpdateStrips() || barWanted() != (g_barWindow != NULL))
		refreshMenuBars();
}

static void refreshMenuBars(void)
{
	// The window system can deliver events while the windows change (Wayland dispatches them when a window is ordered),
	// and an activation among them asks for the menu bars again: that is done once the change in progress is over
	static bool refreshing, again;

	if (refreshing)
	{
		again = true;
		return;
	}
	refreshing = true;
	if (!g_observer)
	{
		g_observer = CFRunLoopObserverCreate(NULL, kCFRunLoopBeforeWaiting, true, 0, observeBeforeWaiting, NULL);
		CFRunLoopAddObserver(CFRunLoopGetMain(), g_observer, kCFRunLoopCommonModes);
	}
	// (a few times at most: what is still asked for after that, the observer before the run loop waits does)
	for (int pass = 0; pass == 0 || (again && pass < 4); pass++)
	{
		again = false;
		_HIWindowsUpdateStrips();
		_CGSMenuStripSetCarried(&g_stripOwner, stripsPolicy() && _HIWindowsAnyStripVisible());
		updateBarWindow();
		publishBarWindow();
		redrawBar(NULL);
	}
	refreshing = false;
}

void _HIMenuStripsChanged(void)
{
	if (g_barRequested)
		refreshMenuBars();
}

void _HIMenuBarActivated(void)
{
	// The application that becomes the active one owns the menu bar
	_CGSSetMenuBarOwnerProcess(getpid());
	// No other program draws on the classic screen, so its bar is still there. A program may have drawn over it, as games do.
	if (!_HIClassicScreenOn())
		_HIMenuStripsChanged();
}

void _HIMenuBarChanged(void)
{
	g_barInvalid = true;
	// What is on screen is brought up to date by DrawMenuBar(), as the Menu Manager always did; the
	// windows only take or give up the room for their strips
	if (g_barRequested)
		_HIWindowsUpdateStrips();
}

void _HIRedrawMenuBar(void)
{
	// Only a menu bar that was drawn once follows; DrawMenuBar() starts it
	if (g_barRequested)
		refreshMenuBars();
}

void _HIMenuChanged(MenuRef menu)
{
	// As _HIMenuBarChanged(): the bar and the menus that are open follow at DrawMenuBar()
	g_barInvalid = true;
}

// FlashMenuBar on the classic screen (Inside Macintosh volume I, Menu Manager): inverts the title of the menu, or the whole menu
// bar for 0; a second call puts it back. False when it is not the classic screen's.
bool _HIFlashMenuBarOnScreen(MenuID menuID)
{
	if (!_HIClassicScreenOn())
		return false;
	if (!g_barWindow)
		return true;

	Rect place = rectOfFrame(g_barWindow->frame);

	if (menuID != 0)
	{
		struct BarTitle* titles;
		ItemCount count = copyBarTitles(&titles), i;

		for (i = 0; i < count && GetMenuID(titles[i].menu) != menuID; i++)
			;
		if (i < count)
		{
			place.left = (short) (place.left + titles[i].left);
			place.right = (short) (place.left + titles[i].width);
			place.bottom = (short) (place.bottom - 1);
		}
		freeBarTitles(titles, count);
		if (i == count)
			return true;
	}
	_HIClassicScreenInvert(&place);
	return true;
}

void DrawMenuBar(void)
{
	g_barRequested = true;
	refreshMenuBars();
	g_barInvalid = false;
}

void InvalMenuBar(void)
{
	g_barInvalid = true;
	_HIRedrawMenuBar();
}

#if !__LP64__
Boolean IsMenuBarInvalid(MenuRef rootMenu)
{
	return (!rootMenu || GetMenuType(rootMenu) == kMenuTypeBar) && g_barInvalid;
}
#endif

// ---------------------------------------------------------------------------------------
// Tracking
// ---------------------------------------------------------------------------------------

struct Level
{
	MenuRef menu;
	struct MenuWindow* window;
	struct MenuLayout layout;
	CGPoint origin;          // of the window, global
	MenuItemIndex hilited;   // 0 for none
	bool defined;            // drawn and tracked by the menu definition function of the application (see below)
	bool drawn;              // (a defined menu) its definition drew it
	void* port;              // (a defined menu) the QuickDraw port over the window's bitmap
	Rect menuRect;           // (a defined menu) the menu's rectangle, global
};

struct Tracking
{
	struct Level levels[kMaxLevels];
	int depth;               // the number of open menus
	bool fromBar;
	CGPoint barOrigin;       // the top-left of the menu bar being tracked (the bar window or a strip), global
	CGFloat barWidth;
	struct BarTitle* titles;
	ItemCount titleCount;
	MenuRef barSelected;     // the bar menu that is open
	bool sticky;             // the mouse was released over a title: the menus stay open
	bool popUp;              // PopUpMenuSelect(): the menu opened where a control or the program asked
	bool done;
	bool chosen;
	MenuRef chosenMenu;
	MenuItemIndex chosenItem;
	MenuRef root;            // the menu that gets the begin and end tracking events, retained
	CGPoint pointer;         // where the last tracked point was, global
};

// The tracking that runs now (the innermost, when a handler of the events starts another), for GetMenuTrackingData
static struct Tracking* g_tracking;

// What wakes the tracking loop after a dismissal: an event of this framework's own, which nothing else takes for input
enum
{
	kDismissalEventClass = 'HImd',
	kDismissalEventKind = 1,
};

static Boolean dismissalFilter(EventRef event, void* info)
{
	return GetEventClass(event) == kDismissalEventClass;
}

// A menu that the window system dismissed (a press outside the program, under a grab) ends the tracking it belongs to.
// The whole of it, also when it is a submenu: the grab is one for the chain of menus, and is gone with any of them. A
// menu that is no longer a level of the tracking (closed by the tracking itself) says nothing about it.
static void menuDismissed(CGSWindow* window, const CGSToplevelEvent* event, void* info)
{
	struct Tracking* tracking = g_tracking;
	EventRef wake = NULL;

	if (event->kind != kCGSToplevelEventDismissed || !tracking || tracking->done)
		return;
	for (int depth = 0; depth < tracking->depth; depth++)
	{
		const struct MenuWindow* menu = tracking->levels[depth].window;

		if (menu && menu->window == [window windowId])
		{
			tracking->done = true;
			if (CreateEvent(NULL, kDismissalEventClass, kDismissalEventKind, _HICurrentTime(), kEventAttributeNone, &wake) == noErr)
			{
				PostEventToQueue(GetMainEventQueue(), wake, kEventPriorityHigh);
				ReleaseEvent(wake);
			}
			return;
		}
	}
}

// ---- Menus of a menu definition function of the application ----
//
// A menu that has a menu definition function (SetMenuDefinition: the classic 'MDEF' of Inside Macintosh volume I and Macintosh
// Toolbox Essentials, Menu Manager, "The Menu Definition Procedure") is sized, drawn and tracked by it. The Menu Manager asks it for
// the menu's size (the size message, CalcMenuSize), places the menu's rectangle (under the title, or with the pop-up message where
// a pop-up menu goes), draws the frame around the rectangle (a one-pixel outline and a one-pixel shadow along the right and the
// bottom) and gives the definition a QuickDraw port whose local coordinates are global ones, like the Window Manager port of a Mac,
// and whose pixels are the menu's bitmap. The definition draws the menu there (the draw message) and, for every position of the
// pointer, highlights the item under it and says which one it is (the choose message, with the item highlighted until then): the
// Menu Manager knows nothing of the items of such a menu.

#if !__LP64__
static void callDefinition(struct Level* level, short message, Point hit, short* item)
{
	CGrafPtr savedPort = NULL;
	GDHandle savedDevice = NULL;
	Rect rect = level->menuRect;

	GetGWorld(&savedPort, &savedDevice);
	if (level->port)
		SetGWorld((CGrafPtr) level->port, NULL);
	InvokeMenuDefUPP(message, level->menu, &rect, hit, item, _HIMenuDefinition(level->menu));
	SetGWorld(savedPort, savedDevice);
}
#endif

// The definition's port has 32-bit pixels, whose fourth byte is unused: QuickDraw may leave 0 there, as the pictures of a classic
// program do (_QDSetUnusedPixelByteZero). In the window's bitmap that byte is the alpha, and a menu is opaque.
static void presentDefined(struct Level* level)
{
	struct MenuWindow* win = level->window;
	unsigned char* pixels = (unsigned char*) win->pixels;

	// within the frame: the corners outside of the shadow stay clear
	for (size_t y = 1; y + 2 < win->height; y++)
	{
		for (size_t x = 1; x + 2 < win->width; x++)
			pixels[(y * win->width + x) * 4 + 3] = 0xff;
	}
	win->color = true;
	presentMenuWindow(win);
}

// The definition finds the item at the global point and highlights it (0 for none)
static void chooseDefined(struct Level* level, CGPoint point)
{
#if !__LP64__
	short item = (short) level->hilited;

	callDefinition(level, kMenuChooseMsg, (Point) { (short) floor(point.y), (short) floor(point.x) }, &item);
	level->hilited = item > 0 ? (MenuItemIndex) item : 0;
	presentDefined(level);
#endif
}

// The frame and the definition's drawing of a defined menu
static void drawDefined(struct Level* level)
{
#if !__LP64__
	struct MenuWindow* win = level->window;
	CGContextRef ctx = win->bitmap;
	CGFloat w = win->width, h = win->height;
	short item = 0;

	CGContextClearRect(ctx, CGRectMake(0, 0, w, h));
	fillGray(ctx, CGRectMake(1, 1, w - 1, h - 1), 0);	// the shadow
	fillGray(ctx, CGRectMake(0, 0, w - 1, h - 1), 0);	// the outline
	fillGray(ctx, CGRectMake(1, 1, w - 3, h - 3), 1);
	CGContextFlush(ctx);
	callDefinition(level, kMenuDrawMsg, (Point) { 0, 0 }, &item);
	level->hilited = 0;
#endif
}

static void redrawLevel(struct Level* level)
{
	if (level->defined)
	{
		// The definition draws a highlight change itself (chooseDefined)
		if (!level->drawn)
			drawDefined(level);
		level->drawn = true;
		presentDefined(level);
		return;
	}
	drawMenu(level->window, level->menu, &level->layout, level->hilited);
	presentMenuWindow(level->window);
}

#if !__LP64__
void _HIRedrawTrackingMenu(MenuRef menu)
{
	if (!g_tracking)
		return;
	for (int i = 0; i < g_tracking->depth; i++)
	{
		struct Level* level = &g_tracking->levels[i];

		if (level->menu == menu)
		{
			level->drawn = false;
			redrawLevel(level);
			return;
		}
	}
}
#endif

static void closeLevels(struct Tracking* tracking, int toDepth)
{
	while (tracking->depth > toDepth)
	{
		struct Level* level = &tracking->levels[--tracking->depth];

#if !__LP64__
		if (level->port)
			DisposeGWorld((GWorldPtr) level->port);
#endif
		destroyMenuWindow(level->window);
		free(level->layout.items);
		_HISendMenuEvent(kEventMenuClosed, level->menu, 0, false, false);
		CFRelease((CFTypeRef) level->menu);
		memset(level, 0, sizeof(*level));
	}
}

static CGRect clampToDisplay(CGRect frame)
{
	CGRect display = mainDisplayBounds();

	if (frame.origin.x + frame.size.width > display.origin.x + display.size.width)
		frame.origin.x = display.origin.x + display.size.width - frame.size.width;
	if (frame.origin.y + frame.size.height > display.origin.y + display.size.height)
		frame.origin.y = display.origin.y + display.size.height - frame.size.height;
	if (frame.origin.x < display.origin.x)
		frame.origin.x = display.origin.x;
	if (frame.origin.y < display.origin.y)
		frame.origin.y = display.origin.y;
	return frame;
}

// Opens the menu as the next level, with the top-left corner of the window at origin; popUpItem
// moves the window so that the item is at origin
static bool openLevel(struct Tracking* tracking, MenuRef menu, CGPoint origin, MenuItemIndex popUpItem)
{
	if (tracking->depth >= kMaxLevels)
		return false;

	struct Level* level = &tracking->levels[tracking->depth];

	memset(level, 0, sizeof(*level));
	CFRetain((CFTypeRef) menu);
	level->menu = menu;
	_HISendMenuEvent(kEventMenuOpening, menu, 0, false, true);
	_HIUpdateMenuItems(menu, false);
	CGRect frame;

#if !__LP64__
	if (_HIMenuDefinition(menu))
	{
		// The definition's size (the size message, when it has not given one yet), and the frame around it
		if (GetMenuWidth(menu) == 0 || GetMenuHeight(menu) == 0)
			CalcMenuSize(menu);
		level->defined = true;
		level->layout.items = calloc(1, sizeof(struct ItemLayout));
		level->layout.width = GetMenuWidth(menu) + 3;
		level->layout.height = GetMenuHeight(menu) + 3;
		if (tracking->popUp && tracking->depth == 0)
		{
			// The definition places a pop-up menu: the item popUpItem at the point (top, left), the menu's rectangle in
			// menuRect (the pop-up message)
			short item = (short) popUpItem;

			level->menuRect = (Rect) { (short) origin.y, (short) origin.x, (short) origin.y, (short) origin.x };
			callDefinition(level, kMenuPopUpMsg, (Point) { (short) origin.y, (short) origin.x }, &item);
			origin = CGPointMake(level->menuRect.left - 1, level->menuRect.top - 1);
			if (level->menuRect.right > level->menuRect.left && level->menuRect.bottom > level->menuRect.top)
			{
				level->layout.width = level->menuRect.right - level->menuRect.left + 3;
				level->layout.height = level->menuRect.bottom - level->menuRect.top + 3;
			}
		}
		frame = clampToDisplay(CGRectMake(origin.x, origin.y, level->layout.width, level->layout.height));
		level->menuRect = (Rect) { (short) (frame.origin.y + 1), (short) (frame.origin.x + 1),
			(short) (frame.origin.y + frame.size.height - 2), (short) (frame.origin.x + frame.size.width - 2) };
	}
	else
#endif
	{
		computeLayout(menu, &level->layout);
		if (popUpItem >= 1 && popUpItem <= level->layout.count)
			origin.y -= level->layout.items[popUpItem - 1].top;
		frame = clampToDisplay(CGRectMake(origin.x, origin.y, level->layout.width, level->layout.height));
	}

	level->origin = frame.origin;
	level->window = createMenuWindow(frame, kCGPopUpMenuWindowLevel);
#if !__LP64__
	if (level->window && level->defined)
	{
		// The port of the definition: the window's bitmap, with global coordinates
		Rect bounds = { (short) frame.origin.y, (short) frame.origin.x, (short) (frame.origin.y + level->window->height),
			(short) (frame.origin.x + level->window->width) };
		GWorldPtr world = NULL;

		if (NewGWorldFromPtr(&world, k32BGRAPixelFormat, &bounds, NULL, NULL, 0, (Ptr) level->window->pixels,
				(SInt32) (level->window->width * 4)) == noErr)
			level->port = world;
		else
		{
			destroyMenuWindow(level->window);
			level->window = NULL;
		}
	}
#endif
	if (!level->window)
	{
		free(level->layout.items);
		CFRelease((CFTypeRef) menu);
		memset(level, 0, sizeof(*level));
		return false;
	}
	tracking->depth++;
	redrawLevel(level);
	return true;
}

static bool itemSelectable(const struct HIMenuItemInfo* info, MenuRef menu)
{
	if (info->attributes & (kMenuItemAttrSeparator | kMenuItemAttrHidden | kMenuItemAttrSectionHeader))
		return false;
	return !(info->attributes & kMenuItemAttrDisabled) && _HIMenuIsEnabled(menu);
}

// The item of the level at the global point, or 0
static MenuItemIndex itemAtPoint(const struct Level* level, CGPoint point)
{
	CGFloat x = point.x - level->origin.x, y = point.y - level->origin.y;

	if (x < 0 || x >= level->layout.width || y < 0 || y >= level->layout.height)
		return 0;
	// a defined menu: the item its definition found at the pointer's last position
	if (level->defined)
		return level->hilited;
	for (ItemCount i = 0; i < level->layout.count; i++)
	{
		const struct ItemLayout* position = &level->layout.items[i];

		if (position->visible && y >= position->top && y < position->top + position->height)
			return (MenuItemIndex) (i + 1);
	}
	return 0;
}

// Whether the point is on one of the open menus. A menu is in front of the menu bar it opened from: one that is too tall to go under
// its title is moved up to fit the display, and then it covers part of the bar, where a point belongs to the menu and not to a title.
static bool pointInOpenMenu(const struct Tracking* tracking, CGPoint point)
{
	for (int depth = 0; depth < tracking->depth; depth++)
	{
		const struct Level* level = &tracking->levels[depth];

		if (point.x >= level->origin.x && point.x < level->origin.x + level->layout.width && point.y >= level->origin.y && point.y < level->origin.y + level->layout.height)
			return true;
	}
	return false;
}

static ItemCount titleAtPoint(const struct Tracking* tracking, CGPoint point)
{
	if (!tracking->fromBar || point.y < tracking->barOrigin.y || point.y >= tracking->barOrigin.y + barHeight() || pointInOpenMenu(tracking, point))
		return (ItemCount) -1;

	CGFloat x = point.x - tracking->barOrigin.x;

	for (ItemCount i = 0; i < tracking->titleCount; i++)
	{
		if (x >= tracking->titles[i].left && x < tracking->titles[i].left + tracking->titles[i].width)
			return i;
	}
	return (ItemCount) -1;
}

static void openBarMenu(struct Tracking* tracking, ItemCount title)
{
	closeLevels(tracking, 0);
	tracking->barSelected = tracking->titles[title].menu;
	redrawBar(tracking->barSelected);
	// A program of the classic environment can pull down a menu that it disabled: its items are dimmed and none can be chosen
	// (Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager, "About Menus"). A program of the Carbon environment is
	// left as it was: its disabled menu does not open.
	bool pullDown = _HIMenuIsEnabled(tracking->barSelected);

#if !__LP64__
	pullDown = pullDown || _HIClassicEventsEnabled();
#endif
	if (pullDown)
		openLevel(tracking, tracking->barSelected, CGPointMake(tracking->barOrigin.x + tracking->titles[title].left,
		// below the bar, not over the title that is lit; on the classic screen the frame shares the bar's last line
		tracking->barOrigin.y + barHeight() - (_HIClassicScreenOn() ? menuPadding() : 0)), 0);
}

static void setHilite(struct Tracking* tracking, int depth, MenuItemIndex item)
{
	struct Level* level = &tracking->levels[depth];

	if (level->hilited == item)
		return;
	if (level->defined)
	{
		// Only the definition highlights its items: it takes the highlight away for a point outside the menu
		if (item == 0)
			chooseDefined(level, CGPointMake(-32768, -32768));
		return;
	}
	level->hilited = item;
	redrawLevel(level);
	if (item)
		_HISendMenuEvent(kEventMenuTargetItem, level->menu, item, false, false);
}

// The pointer is over the point (or the keyboard moved to an item): updates the highlight, and
// opens or closes the submenus
// MenuChoice(): the menu and item under the pointer, a disabled item too; item 0 in the menu bar and outside the menus
static void noteChoice(MenuRef menu, MenuItemIndex item)
{
#if !__LP64__
	_HISetMenuChoice(menu ? GetMenuID(menu) : 0, item);
#endif
}

static void trackPoint(struct Tracking* tracking, CGPoint point)
{
	tracking->pointer = point;
	ItemCount title = titleAtPoint(tracking, point);

	if (title != (ItemCount) -1)
	{
		noteChoice(tracking->titles[title].menu, 0);
		if (tracking->titles[title].menu != tracking->barSelected)
			openBarMenu(tracking, title);
		else if (tracking->depth > 0)
			setHilite(tracking, 0, 0);
		return;
	}

	// The deepest level the point is in
	for (int depth = tracking->depth - 1; depth >= 0; depth--)
	{
		struct Level* level = &tracking->levels[depth];

		if (level->defined)
		{
			MenuItemIndex before = level->hilited;

			chooseDefined(level, point);
			if (level->hilited == 0)
				continue;
			noteChoice(level->menu, level->hilited);
			closeLevels(tracking, depth + 1);
			if (level->hilited != before)
				_HISendMenuEvent(kEventMenuTargetItem, level->menu, level->hilited, false, false);
			return;
		}

		MenuItemIndex item = itemAtPoint(level, point);

		if (item == 0)
			continue;

		noteChoice(level->menu, item);

		struct HIMenuItemInfo info;

		_HIMenuGetItem(level->menu, item, &info);
		if (!itemSelectable(&info, level->menu) && !(info.submenu && !(info.attributes & kMenuItemAttrDisabled)))
		{
			closeLevels(tracking, depth + 1);
			setHilite(tracking, depth, 0);
			return;
		}
		if (tracking->depth > depth + 1 && level->hilited != item)
			closeLevels(tracking, depth + 1);
		setHilite(tracking, depth, item);
		if (info.submenu && tracking->depth == depth + 1)
		{
			CGPoint origin = CGPointMake(level->origin.x + level->layout.width - 4, level->origin.y + level->layout.items[item - 1].top - menuPadding());

			openLevel(tracking, info.submenu, origin, 0);
		}
		else if (!info.submenu)
			closeLevels(tracking, depth + 1);
		return;
	}

	// Outside every menu: nothing is highlighted in the deepest level
	noteChoice(tracking->depth > 0 ? tracking->levels[tracking->depth - 1].menu : NULL, 0);
	if (tracking->depth > 0)
		setHilite(tracking, tracking->depth - 1, 0);
}

#if !__LP64__
// A chosen item blinks only in an application that asked for it
static short g_menuFlashCount;

void SetMenuFlashCount(short count)
{
	g_menuFlashCount = count > 0 ? count : 0;
}
#endif

static void chooseItem(struct Tracking* tracking, int depth)
{
	struct Level* level = &tracking->levels[depth];
	struct HIMenuItemInfo info;

	if (level->hilited == 0)
		return;
	// no item of a disabled menu can be chosen, whatever its definition highlights
	if (!_HIMenuIsEnabled(level->menu))
		return;
	// the definition of a defined menu highlights only the items that can be chosen
	if (!level->defined)
	{
		_HIMenuGetItem(level->menu, level->hilited, &info);
		if (!itemSelectable(&info, level->menu) || info.submenu)
			return;
	}
#if !__LP64__
	if (!level->defined)
	{
		MenuItemIndex chosen = level->hilited;
		for (short i = 0; i < g_menuFlashCount; i++)
		{
			level->hilited = 0;
			redrawLevel(level);
			Delay(2, NULL);
			level->hilited = chosen;
			redrawLevel(level);
			Delay(2, NULL);
		}
	}
#endif
	tracking->chosen = true;
	tracking->chosenMenu = level->menu;
	tracking->chosenItem = level->hilited;
	CFRetain((CFTypeRef) level->menu);
	tracking->done = true;
}

static MenuItemIndex nextItem(MenuRef menu, MenuItemIndex from, int direction)
{
	ItemCount count = _HIMenuItemCount(menu);

	if (count == 0)
		return 0;
	MenuItemIndex item = from;

	for (ItemCount tries = 0; tries <= count; tries++)
	{
		if (item == 0)
			item = direction > 0 ? 1 : (MenuItemIndex) count;
		else
		{
			int next = (int) item + direction;

			item = next < 1 || next > (int) count ? 0 : (MenuItemIndex) next;
			if (item == 0)
				item = direction > 0 ? 1 : (MenuItemIndex) count;
		}
		struct HIMenuItemInfo info;

		_HIMenuGetItem(menu, item, &info);
		if (itemSelectable(&info, menu) || (info.submenu && !(info.attributes & kMenuItemAttrDisabled)))
			return item;
	}
	return 0;
}

static void trackKey(struct Tracking* tracking, UInt32 keyCode)
{
	enum { kKeyReturn = 0x24, kKeyEnter = 0x4C, kKeyEscape = 0x35, kKeyLeft = 0x7B, kKeyRight = 0x7C, kKeyDown = 0x7D, kKeyUp = 0x7E };

	switch (keyCode)
	{
		case kKeyEscape:
			tracking->done = true;
			break;
		case kKeyDown:
		case kKeyUp:
			if (tracking->depth > 0)
			{
				int depth = tracking->depth - 1;

				setHilite(tracking, depth, nextItem(tracking->levels[depth].menu, tracking->levels[depth].hilited, keyCode == kKeyDown ? 1 : -1));
			}
			else if (tracking->fromBar && tracking->titleCount > 0)
				openBarMenu(tracking, 0);
			break;
		case kKeyRight:
		case kKeyLeft:
		{
			int depth = tracking->depth - 1;

			if (depth < 0)
				break;
			struct Level* level = &tracking->levels[depth];

			if (keyCode == kKeyRight && level->hilited && !level->defined)
			{
				struct HIMenuItemInfo info;

				_HIMenuGetItem(level->menu, level->hilited, &info);
				if (info.submenu && !(info.attributes & kMenuItemAttrDisabled))
				{
					CGPoint origin = CGPointMake(level->origin.x + level->layout.width - 4, level->origin.y + level->layout.items[level->hilited - 1].top - menuPadding());

					if (openLevel(tracking, info.submenu, origin, 0))
						setHilite(tracking, tracking->depth - 1, nextItem(info.submenu, 0, 1));
					break;
				}
			}
			if (keyCode == kKeyLeft && depth > 0)
			{
				closeLevels(tracking, depth);
				break;
			}
			if (tracking->fromBar && depth == 0)
			{
				for (ItemCount i = 0; i < tracking->titleCount; i++)
				{
					if (tracking->titles[i].menu != tracking->barSelected)
						continue;
					ItemCount next = keyCode == kKeyRight ? (i + 1) % tracking->titleCount : (i + tracking->titleCount - 1) % tracking->titleCount;

					openBarMenu(tracking, next);
					break;
				}
			}
			break;
		}
		case kKeyReturn:
		case kKeyEnter:
			if (tracking->depth > 0)
				chooseItem(tracking, tracking->depth - 1);
			break;
		default:
			break;
	}
}

static Boolean trackingFilter(EventRef event, void* info)
{
	OSType eventClass = GetEventClass(event);

	return eventClass == kEventClassMouse || eventClass == kEventClassKeyboard || eventClass == kDismissalEventClass;
}

// Runs the tracking until a choice or a cancellation. The mouse button is down when it starts
// (mouseDown), or the menus were started by the keyboard.
static void runTracking(struct Tracking* tracking, bool mouseDown, CGPoint start)
{
	struct Tracking* outer = g_tracking;

	g_tracking = tracking;
	// Where the pointer was when the first mouse event came, and whether it moved since: a click that did
	// not move the pointer is a click, not a drag
	CGPoint first = CGPointZero;
	bool haveFirst = false, moved = false;

	// A menu bar menu starts with the press, so the pointer has been where the press was from the start: a release
	// where it was pressed is a click even when the menu that opened lies over the title (a menu too tall for the
	// display is moved up over the bar)
	if (tracking->fromBar && mouseDown)
	{
		first = start;
		haveFirst = true;
	}

	_HISendMenuEvent(kEventMenuBeginTracking, tracking->root, 0, false, false);
	noteChoice(NULL, 0);
	trackPoint(tracking, start);

	while (!tracking->done)
	{
		EventRef event;
		OSStatus status = _HIReceiveNextEventMatching(trackingFilter, NULL, NULL, kEventDurationForever, true, &event);

		if (status != noErr)
		{
			if (status == eventLoopQuitErr)
				break;
			continue;
		}

		OSType eventClass = GetEventClass(event);
		UInt32 kind = GetEventKind(event);

		// Input that arrived with the dismissal is not for the menus
		if (tracking->done)
		{
			ReleaseEvent(event);
			break;
		}
		if (eventClass == kEventClassMouse)
		{
			HIPoint location;

			if (GetEventParameter(event, kEventParamMouseLocation, typeHIPoint, NULL, sizeof(location), NULL, &location) == noErr)
			{
				CGPoint point = CGPointMake(location.x, location.y);

				if (kind == kEventMouseMoved || kind == kEventMouseDragged || kind == kEventMouseUp)
				{
					if (!haveFirst)
					{
						first = point;
						haveFirst = true;
					}
					else if (fabs(point.x - first.x) > 3 || fabs(point.y - first.y) > 3)
						moved = true;
				}
				switch (kind)
				{
					case kEventMouseDown:
						tracking->sticky = false;
						// A click outside every menu ends the tracking
						{
							bool inside = titleAtPoint(tracking, point) != (ItemCount) -1;

							for (int depth = 0; depth < tracking->depth && !inside; depth++)
								inside = itemAtPoint(&tracking->levels[depth], point) != 0 || (point.x >= tracking->levels[depth].origin.x && point.x < tracking->levels[depth].origin.x + tracking->levels[depth].layout.width && point.y >= tracking->levels[depth].origin.y && point.y < tracking->levels[depth].origin.y + tracking->levels[depth].layout.height);
							if (!inside)
								tracking->done = true;
							else
								trackPoint(tracking, point);
						}
						break;
					case kEventMouseMoved:
					case kEventMouseDragged:
						trackPoint(tracking, point);
						break;
					case kEventMouseUp:
						if ((titleAtPoint(tracking, point) != (ItemCount) -1 || (tracking->fromBar && !moved && tracking->depth > 0)) && !tracking->sticky && mouseDown)
						{
							// A click on a title leaves the menu open until the next click
							tracking->sticky = true;
							mouseDown = false;
						}
						else if (tracking->popUp && mouseDown && !moved && !tracking->sticky && tracking->depth > 0 &&
							itemAtPoint(&tracking->levels[tracking->depth - 1], point) == 0 && titleAtPoint(tracking, point) == (ItemCount) -1)
						{
							// A quick click on what opened a pop-up menu (the pointer is not on one of its items and
							// did not move) leaves the menu open until the next click, as a click on the title of a
							// menu bar menu does
							tracking->sticky = true;
							mouseDown = false;
						}
						else if (tracking->depth > 0 && itemAtPoint(&tracking->levels[tracking->depth - 1], point) == 0 && titleAtPoint(tracking, point) == (ItemCount) -1 && !tracking->sticky)
							tracking->done = true;
						else if (!tracking->sticky || itemAtPoint(&tracking->levels[tracking->depth > 0 ? tracking->depth - 1 : 0], point) != 0)
						{
							trackPoint(tracking, point);
							if (tracking->depth > 0)
								chooseItem(tracking, tracking->depth - 1);
							if (!tracking->done && !tracking->sticky)
								tracking->done = true;
						}
						break;
					default:
						break;
				}
			}
		}
		else if (kind == kEventRawKeyDown || kind == kEventRawKeyRepeat)
		{
			UInt32 keyCode;

			if (GetEventParameter(event, kEventParamKeyCode, typeUInt32, NULL, sizeof(keyCode), NULL, &keyCode) == noErr)
				trackKey(tracking, keyCode);
		}
		ReleaseEvent(event);
	}
	// The wake of a dismissal that other input overtook does not stay in the queue
	EventRef wake;

	while (_HIReceiveNextEventMatching(dismissalFilter, NULL, NULL, kEventDurationNoWait, true, &wake) == noErr)
		ReleaseEvent(wake);
	g_tracking = outer;
}

// (outChosen, when given, gets the menu of the chosen item, retained: menus can share a menu ID)
static UInt32 finishTracking(struct Tracking* tracking, bool highlightResult, MenuRef* outChosen)
{
	UInt32 choice = 0;
	MenuRef chosenMenu = tracking->chosenMenu;
	MenuID barMenuID = tracking->barSelected ? GetMenuID(tracking->barSelected) : 0;

	closeLevels(tracking, 0);
	if (outChosen)
	{
		*outChosen = tracking->chosen ? chosenMenu : NULL;
		if (*outChosen)
			CFRetain((CFTypeRef) *outChosen);
	}
	if (tracking->chosen)
	{
		choice = ((UInt32) (UInt16) GetMenuID(chosenMenu) << 16) | tracking->chosenItem;
		if (highlightResult)
			HiliteMenu(barMenuID ? barMenuID : GetMenuID(chosenMenu));
	}
	if (tracking->fromBar)
	{
		redrawBar(NULL);
		freeBarTitles(tracking->titles, tracking->titleCount);
	}
	_HISendMenuEvent(kEventMenuEndTracking, tracking->root, 0, false, false);
	if (chosenMenu)
		CFRelease((CFTypeRef) chosenMenu);
	CFRelease((CFTypeRef) tracking->root);
	return choice;
}

static UInt32 menuSelect(Point startPt, MenuRef* outChosen)
{
	struct Tracking tracking;

	if (outChosen)
		*outChosen = NULL;

	memset(&tracking, 0, sizeof(tracking));

	// The menu bar that was clicked: the strip of a window if the point is in one, else the menu bar window
	CGRect strip;

	if (_HIWindowsStripAtPoint(CGPointMake(startPt.h, startPt.v), &strip))
	{
		tracking.barOrigin = strip.origin;
		tracking.barWidth = strip.size.width;
	}
	else
	{
		updateBarWindow();
		if (!g_barWindow)
			return 0;
		tracking.barOrigin = mainDisplayBounds().origin;
		tracking.barWidth = mainDisplayBounds().size.width;
	}
	tracking.fromBar = true;
	tracking.root = AcquireRootMenu();
	tracking.titleCount = copyBarTitles(&tracking.titles);
	runTracking(&tracking, true, CGPointMake(startPt.h, startPt.v));
	return finishTracking(&tracking, true, outChosen);
}

UInt32 MenuSelect(Point startPt)
{
	return menuSelect(startPt, NULL);
}

UInt32 PopUpMenuSelect(MenuRef menu, SInt16 top, SInt16 left, SInt16 popUpItem)
{
	struct Tracking tracking;

	if (!_HIIsMenu(menu))
		return 0;
	memset(&tracking, 0, sizeof(tracking));
	CFRetain((CFTypeRef) menu);
	tracking.root = menu;
	tracking.popUp = true;
	if (!openLevel(&tracking, menu, CGPointMake(left, top), popUpItem > 0 ? (MenuItemIndex) popUpItem : 0))
	{
		CFRelease((CFTypeRef) menu);
		return 0;
	}
	if (popUpItem > 0)
		setHilite(&tracking, 0, (MenuItemIndex) popUpItem);
	// The pointer is where the menu was asked to appear, usually; the click that opened the pop-up has
	// been released when the user does not hold the button, hence the first release does not choose
	tracking.sticky = false;
	runTracking(&tracking, true, CGPointMake(left, top));
	return finishTracking(&tracking, false, NULL);
}

OSStatus CancelMenuTracking(MenuRef inRootMenu, Boolean inImmediate, UInt32 inDismissalReason)
{
	// The tracking loop of a menu that is open runs below the caller (it is called from a handler of the
	// events of the tracking): a cancel key event ends it
	EventRef event = NULL;
	UInt32 modifiers = 0;
	UInt32 keyCode = 0x35;

	if (CreateEvent(NULL, kEventClassKeyboard, kEventRawKeyDown, _HICurrentTime(), kEventAttributeNone, &event) != noErr)
		return memFullErr;
	SetEventParameter(event, kEventParamKeyCode, typeUInt32, sizeof(keyCode), &keyCode);
	SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
	PostEventToQueue(GetMainEventQueue(), event, kEventPriorityHigh);
	ReleaseEvent(event);
	return noErr;
}

// Gets the state of the menu that is open: the innermost level of the tracking that runs, or the level of the menu
// given. A call outside menu tracking, or for a menu that is not open, gives menuNotFoundErr as the header says.
// The rectangle is the item's, in global coordinates (QuickDraw Rect, rounded outwards); the virtual menu top
// and bottom are the top and bottom of the menu's window, as nothing here scrolls a menu.
OSStatus GetMenuTrackingData(MenuRef theMenu, MenuTrackingData* outData)
{
	struct Tracking* tracking = g_tracking;
	const struct Level* found = NULL;

	for (int depth = tracking ? tracking->depth - 1 : -1; depth >= 0; depth--)
	{
		if (!theMenu || tracking->levels[depth].menu == theMenu)
		{
			found = &tracking->levels[depth];
			break;
		}
	}
	// Outside menu tracking the answer is menuNotFoundErr whether or not outData is given, and outData is left
	// alone (observed on macOS 26.7.3 and 10.14.4, called with NULL as the menu)
	if (!found)
		return menuNotFoundErr;
	if (!outData)
		return paramErr;
	memset(outData, 0, sizeof(*outData));

	outData->menu = found->menu;
	outData->itemSelected = found->hilited;
	outData->itemUnderMouse = itemAtPoint(found, tracking->pointer);
	if (outData->itemSelected && outData->itemSelected <= found->layout.count)
	{
		const struct ItemLayout* position = &found->layout.items[outData->itemSelected - 1];

		outData->itemRect.top = (short) floor(found->origin.y + position->top);
		outData->itemRect.bottom = (short) ceil(found->origin.y + position->top + position->height);
		outData->itemRect.left = (short) floor(found->origin.x);
		outData->itemRect.right = (short) ceil(found->origin.x + found->layout.width);
	}
	outData->virtualMenuTop = (SInt32) floor(found->origin.y);
	outData->virtualMenuBottom = (SInt32) ceil(found->origin.y + found->layout.height);
	return noErr;
}

#if !__LP64__
struct MenuView {
	MenuRef owner;
};

static OSStatus menuViewEvent(EventHandlerCallRef call, EventRef event, void* data)
{
	struct MenuView* view = data;
	UInt32 kind = GetEventKind(event);
	if (GetEventClass(event) == kEventClassHIObject)
	{
		if (kind == kEventHIObjectConstruct)
		{
			void* storage;
			HIViewRef control;
			return hiConstructStorage(event, sizeof(*view), &storage, &control);
		}
		if (kind == kEventHIObjectDestruct)
		{
			free(view);
			return noErr;
		}
	}
	if (kind == kEventControlDraw && view->owner)
	{
		CGContextRef context;
		OSStatus status = GetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, NULL,
			sizeof(context), NULL, &context);
		if (status != noErr)
			return status;
		struct MenuLayout layout;
		computeLayout(view->owner, &layout);
		struct MenuWindow drawing = { .bitmap = context, .width = layout.width, .height = layout.height };
		drawMenu(&drawing, view->owner, &layout, 0);
		free(layout.items);
		return noErr;
	}
	return eventNotHandledErr;
}

static pthread_once_t menuViewOnce = PTHREAD_ONCE_INIT;
static OSStatus menuViewStatus;

static void registerMenuView(void)
{
	const EventTypeSpec events[] = {
		{ kEventClassHIObject, kEventHIObjectDestruct }, { kEventClassControl, kEventControlDraw },
	};
	menuViewStatus = HIObjectRegisterSubclass(kHIMenuViewClassID, kHIViewClassID, 0,
		menuViewEvent, GetEventTypeCount(events), events, NULL, NULL);
}

MenuRef HIMenuViewGetMenu(HIViewRef view)
{
	struct MenuView* data = HIObjectDynamicCast((HIObjectRef) view, kHIMenuViewClassID);
	return data ? data->owner : NULL;
}

void _HIClearMenuViewOwner(HIViewRef view)
{
	struct MenuView* data = HIObjectDynamicCast((HIObjectRef) view, kHIMenuViewClassID);
	if (data)
		data->owner = NULL;
}
#endif

OSStatus HIMenuGetContentView(MenuRef inMenu, UInt16 inMenuType, struct OpaqueControlRef** outView)
{
	if (!outView)
		return paramErr;
	*outView = NULL;
	if (!_HIIsMenu(inMenu))
		return menuInvalidErr;
#if !__LP64__
	// A menu with a definition function of the application's own has no content view
	if (_HIMenuDefinition(inMenu))
		return noErr;
	HIViewRef view = _HIMenuContentView(inMenu);
	if (!view)
	{
		pthread_once(&menuViewOnce, registerMenuView);
		if (menuViewStatus)
			return menuViewStatus;
		OSStatus status = hiCreateView(kHIMenuViewClassID, kControlKindHIStandardMenuView, NULL, &view);
		if (status)
			return status;
		struct MenuView* data = HIObjectDynamicCast((HIObjectRef) view, kHIMenuViewClassID);
		data->owner = inMenu;
		_HISetMenuContentView(inMenu, view);
	}
	struct MenuLayout layout;
	computeLayout(inMenu, &layout);
	CGRect frame = CGRectMake(0, 0, layout.width, layout.height);
	free(layout.items);
	HIViewSetFrame(view, &frame);
	*outView = view;
#endif
	return noErr;
}

// ---------------------------------------------------------------------------------------
// The standard handling of the menu bar
// ---------------------------------------------------------------------------------------

// Whether a global point is in the menu bar window that lies along the top of the display (no window carries the
// menu bar as a strip): FindWindow reports it as inMenuBar, as for the bar along the top of the classic screen.
bool _HIMenuIsBarWindow(CGSWindowID window)
{
	return g_barWindow && g_barWindow->window == window;
}

bool _HIMenuBarWindowAtPoint(Point point)
{
	if (!g_barWindow || g_barWindow->screen)
		return false;

	CGRect display = mainDisplayBounds();

	return point.v >= display.origin.y && point.v < display.origin.y + barHeight();
}

// A mouse down in the menu bar window that the application did not handle: the menus are tracked
// and the command of the chosen item processed
OSStatus _HIHandleMenuBarMouseDown(EventRef event)
{
	HIPoint location;
	EventMouseButton button = kEventMouseButtonPrimary;

	if (GetEventParameter(event, kEventParamMouseLocation, typeHIPoint, NULL, sizeof(location), NULL, &location) != noErr)
		return eventNotHandledErr;
	GetEventParameter(event, kEventParamMouseButton, typeMouseButton, NULL, sizeof(button), NULL, &button);
	if (button != kEventMouseButtonPrimary)
		return eventNotHandledErr;
	// Another window of the application that covers the menu bar, such as a file panel, gets its own clicks
	if (_HIEventIsInForeignWindow(event))
		return eventNotHandledErr;

	CGRect display = mainDisplayBounds();

	if (!_HIWindowsStripAtPoint(CGPointMake(location.x, location.y), NULL) &&
		(!g_barWindow || location.y < display.origin.y || location.y >= display.origin.y + barHeight()))
		return eventNotHandledErr;

	Point point = { (short) location.y, (short) location.x };
	MenuRef menu = NULL;
	UInt32 choice = menuSelect(point, &menu);

	// The menu is the one that was chosen from: its ID is not enough, menus may share one
	if (choice && menu)
		_HIProcessMenuCommand(menu, (MenuItemIndex) (choice & 0xffff));
	if (menu)
		CFRelease((CFTypeRef) menu);
	HiliteMenu(0);
	return noErr;
}
