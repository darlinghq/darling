/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Help Manager (see MacHelp.h). Help tags: the content set for a control or window, or supplied by a callback, is shown in a small
   borderless window after the pointer has rested over it; an event loop timer of the main thread looks at the pointer. The content of
   menus is kept for callers. Balloon Help resources can supply Help Tags through the explicit conversion calls. */
#ifndef __LP64__

#include <HIToolbox/MacHelp.h>
#include <HIToolbox/Appearance.h>
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/CarbonEventsCore.h>
#include <HIToolbox/Events.h>
#include <HIToolbox/HITheme.h>
#include <HIToolbox/HIView.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/Resources.h>
#include <CarbonCore/TextUtils.h>
#include <CoreGraphics/CoreGraphics.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "HIToolboxInternal.h"
#include "MenusInternal.h"

enum
{
	kDefaultTagDelay = 1000,       // milliseconds
	kHoverPollMillis = 100,
	kMaxTextWidth = 300,
	kTagMargin = 4,
	kBalloonMargin = 10,
	kPointerOffset = 16,
};

enum ObjectKind { kKindControl, kKindWindow, kKindMenuItem };

// What the Help Manager keeps for a control, a window or a menu item (item 0: the menu's title)
struct HelpEntry
{
	struct HelpEntry* next;
	enum ObjectKind kind;
	void* object;
	MenuItemIndex item;
	bool hasContent;
	HMHelpContentRec content;      // the CFStrings in it are retained
	void* callback;                // the content callback; for a menu (item 0), that of the title
	void* itemCallback;            // the menu item content callback (menu, item 0)
};

// A tag or balloon window and what it draws
struct Bubble
{
	WindowRef window;
	CFStringRef text;
	PicHandle picture;             // drawn instead of text; not owned
	bool balloon;
};

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static Boolean g_balloons;
static Boolean g_tagsHidden;
static Duration g_delay = kDefaultTagDelay;
static struct HelpEntry* g_entries;
static SInt16 g_font = 3, g_fontSize = 9, g_dialogResID = -1;
static struct MenuResID { struct MenuResID* next; SInt16 menuID, resID; }* g_menuResIDs;
static MenuRef g_helpMenu;

// Used on the main thread
static struct Bubble g_tag, g_balloon;
static EventLoopTimerRef g_timer;
static void* g_hover;              // the control or window under the pointer that has help
static enum ObjectKind g_hoverKind;
static EventTime g_hoverStart;
static bool g_hoverDone;           // the tag of g_hover was shown (or dismissed)
static bool g_tagAutomatic;
static Rect g_tagHotRect;
static void* g_supplier;           // the callback that supplied the automatic tag, to be told to dispose of it
static HMHelpContentRec g_supplied;

// ---- the store ----

static bool holdsCFString(const HMHelpContent* c)
{
	return (c->contentType == kHMCFStringContent || c->contentType == kHMCFStringLocalizedContent) && c->u.tagCFString;
}

static void releaseContent(const HMHelpContentRec* content)
{
	for (int i = 0; i < 2; i++)
	{
		if (holdsCFString(&content->content[i]))
			CFRelease(content->content[i].u.tagCFString);
	}
}

static void retainContent(const HMHelpContentRec* content)
{
	for (int i = 0; i < 2; i++)
	{
		if (holdsCFString(&content->content[i]))
			CFRetain(content->content[i].u.tagCFString);
	}
}

// Called with g_lock held
static struct HelpEntry* findEntry(void* object, MenuItemIndex item, bool create, enum ObjectKind kind)
{
	for (struct HelpEntry* e = g_entries; e; e = e->next)
	{
		if (e->object == object && e->item == item && e->kind == kind)
			return e;
	}
	if (!create)
		return NULL;

	struct HelpEntry* e = calloc(1, sizeof(*e));

	if (e)
	{
		e->object = object;
		e->item = item;
		e->kind = kind;
		e->next = g_entries;
		g_entries = e;
	}
	return e;
}

void _HIHelpForget(void* object)
{
	pthread_mutex_lock(&g_lock);
	struct HelpEntry** link = &g_entries;

	while (*link)
	{
		struct HelpEntry* e = *link;

		if (e->object != object)
		{
			link = &e->next;
			continue;
		}
		*link = e->next;
		if (e->hasContent)
			releaseContent(&e->content);
		free(e);
	}
	// The next look at the pointer takes the tag away; the address may be given to another object
	if (g_hover == object)
	{
		g_hover = NULL;
		g_supplier = NULL;
	}
	pthread_mutex_unlock(&g_lock);
}

static void startTimer(void);

static OSStatus setContent(void* object, MenuItemIndex item, enum ObjectKind kind, const HMHelpContentRec* content)
{
	if (content && content->version != kMacHelpVersion)
		return hmWrongVersion;

	pthread_mutex_lock(&g_lock);
	struct HelpEntry* e = findEntry(object, item, content != NULL, kind);
	HMHelpContentRec old;
	bool hadOld = e && e->hasContent;

	if (content && !e)
	{
		pthread_mutex_unlock(&g_lock);
		return memFullErr;
	}
	if (hadOld)
		old = e->content;
	if (e)
	{
		e->hasContent = content != NULL;
		if (content)
		{
			e->content = *content;
			retainContent(&e->content);
		}
	}
	pthread_mutex_unlock(&g_lock);
	if (hadOld)
		releaseContent(&old);
	if (content && kind != kKindMenuItem)
		startTimer();
	return noErr;
}

static OSStatus getContent(void* object, MenuItemIndex item, enum ObjectKind kind, HMHelpContentRec* content)
{
	if (!content)
		return paramErr;
	if (content->version != kMacHelpVersion)
		return hmWrongVersion;

	pthread_mutex_lock(&g_lock);
	struct HelpEntry* e = findEntry(object, item, false, kind);

	if (e && e->hasContent)
		*content = e->content;   // the CFStrings stay the Help Manager's
	else
	{
		memset(content, 0, sizeof(*content));
		content->version = kMacHelpVersion;
		content->content[0].contentType = kHMNoContent;
		content->content[1].contentType = kHMNoContent;
	}
	pthread_mutex_unlock(&g_lock);
	return noErr;
}

static OSStatus setCallback(void* object, enum ObjectKind kind, void* callback, bool itemCallback)
{
	pthread_mutex_lock(&g_lock);
	struct HelpEntry* e = findEntry(object, 0, callback != NULL, kind);

	if (e)
	{
		if (itemCallback)
			e->itemCallback = callback;
		else
			e->callback = callback;
	}
	pthread_mutex_unlock(&g_lock);
	if (callback && !e)
		return memFullErr;
	if (callback && kind != kKindMenuItem)
		startTimer();
	return noErr;
}

OSStatus HMSetControlHelpContent(ControlRef inControl, const HMHelpContentRec* inContent)
{
	return _HIIsControl(inControl) ? setContent(inControl, 0, kKindControl, inContent) : paramErr;
}

OSStatus HMGetControlHelpContent(ControlRef inControl, HMHelpContentRec* outContent)
{
	return _HIIsControl(inControl) ? getContent(inControl, 0, kKindControl, outContent) : paramErr;
}

OSStatus HMSetWindowHelpContent(WindowRef inWindow, const HMHelpContentRec* inContent)
{
	return IsValidWindowPtr(inWindow) ? setContent(inWindow, 0, kKindWindow, inContent) : paramErr;
}

OSStatus HMGetWindowHelpContent(WindowRef inWindow, HMHelpContentRec* outContent)
{
	return IsValidWindowPtr(inWindow) ? getContent(inWindow, 0, kKindWindow, outContent) : paramErr;
}

// Item 0 stands for the menu's title
static bool isMenuItem(MenuRef menu, MenuItemIndex item)
{
	return _HIIsMenu(menu) && item <= CountMenuItems(menu);
}

OSStatus HMSetMenuItemHelpContent(MenuRef inMenu, MenuItemIndex inItem, const HMHelpContentRec* inContent)
{
	if (!isMenuItem(inMenu, inItem))
		return paramErr;
	OSStatus status = setContent(inMenu, inItem, kKindMenuItem, inContent);
	if (status == noErr && inItem)
		RemoveMenuItemProperty(inMenu, inItem, kHIMenuBalloonCreator, kHIMenuBalloonStatesTag);
	return status;
}

OSStatus HMGetMenuItemHelpContent(MenuRef inMenu, MenuItemIndex inItem, HMHelpContentRec* outContent)
{
	if (!isMenuItem(inMenu, inItem))
		return paramErr;
	OSStatus status = getContent(inMenu, inItem, kKindMenuItem, outContent);
	HMHelpContent states[4];
	ByteCount size = 0;
	if (status == noErr && inItem && GetMenuItemProperty(inMenu, inItem, kHIMenuBalloonCreator, kHIMenuBalloonStatesTag,
		sizeof(states), &size, states) == noErr && size == sizeof(states))
	{
		CharParameter mark = noMark;
		GetItemMark(inMenu, inItem, &mark);
		unsigned state = !IsMenuItemEnabled(inMenu, inItem) ? 1 :
			(mark == checkMark ? 2 : (mark != noMark ? 3 : 0));
		// Resource-backed entries contain strings or resource IDs, never pointers.
		switch (states[state].contentType)
		{
			case kHMNoContent:
			case kHMPascalStrContent:
			case kHMStringResContent:
			case kHMStrResContent:
			case kHMTextResContent:
				outContent->content[kHMMinimumContentIndex] = states[state];
				outContent->content[kHMMaximumContentIndex].contentType = kHMNoContent;
				break;
		}
	}
	return status;
}

OSStatus HMInstallControlContentCallback(ControlRef inControl, HMControlContentUPP inContentUPP)
{
	return _HIIsControl(inControl) ? setCallback(inControl, kKindControl, inContentUPP, false) : paramErr;
}

OSStatus HMInstallWindowContentCallback(WindowRef inWindow, HMWindowContentUPP inContentUPP)
{
	return IsValidWindowPtr(inWindow) ? setCallback(inWindow, kKindWindow, inContentUPP, false) : paramErr;
}

OSStatus HMInstallMenuTitleContentCallback(MenuRef inMenu, HMMenuTitleContentUPP inContentUPP)
{
	return _HIIsMenu(inMenu) ? setCallback(inMenu, kKindMenuItem, inContentUPP, false) : paramErr;
}

OSStatus HMInstallMenuItemContentCallback(MenuRef inMenu, HMMenuItemContentUPP inContentUPP)
{
	return _HIIsMenu(inMenu) ? setCallback(inMenu, kKindMenuItem, inContentUPP, true) : paramErr;
}

OSStatus HMGetControlContentCallback(ControlRef inControl, HMControlContentUPP* outContentUPP)
{
	if (!outContentUPP || !_HIIsControl(inControl))
		return paramErr;
	pthread_mutex_lock(&g_lock);
	struct HelpEntry* e = findEntry(inControl, 0, false, kKindControl);

	*outContentUPP = e ? (HMControlContentUPP) e->callback : NULL;
	pthread_mutex_unlock(&g_lock);
	return noErr;
}

HMControlContentUPP NewHMControlContentUPP(HMControlContentProcPtr userRoutine) { return userRoutine; }
HMWindowContentUPP NewHMWindowContentUPP(HMWindowContentProcPtr userRoutine) { return userRoutine; }
HMMenuTitleContentUPP NewHMMenuTitleContentUPP(HMMenuTitleContentProcPtr userRoutine) { return userRoutine; }
HMMenuItemContentUPP NewHMMenuItemContentUPP(HMMenuItemContentProcPtr userRoutine) { return userRoutine; }
void DisposeHMControlContentUPP(HMControlContentUPP userUPP) { (void) userUPP; }
void DisposeHMWindowContentUPP(HMWindowContentUPP userUPP) { (void) userUPP; }
void DisposeHMMenuTitleContentUPP(HMMenuTitleContentUPP userUPP) { (void) userUPP; }
void DisposeHMMenuItemContentUPP(HMMenuItemContentUPP userUPP) { (void) userUPP; }

OSStatus InvokeHMControlContentUPP(ControlRef inControl, Point inGlobalMouse, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent, HMControlContentUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(inControl, inGlobalMouse, inRequest, outContentProvided, ioHelpContent) : paramErr;
}

OSStatus InvokeHMWindowContentUPP(WindowRef inWindow, Point inGlobalMouse, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent, HMWindowContentUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(inWindow, inGlobalMouse, inRequest, outContentProvided, ioHelpContent) : paramErr;
}

OSStatus InvokeHMMenuTitleContentUPP(MenuRef inMenu, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent, HMMenuTitleContentUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(inMenu, inRequest, outContentProvided, ioHelpContent) : paramErr;
}

OSStatus InvokeHMMenuItemContentUPP(const MenuTrackingData* inTrackingData, HMContentRequest inRequest,
	HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent, HMMenuItemContentUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(inTrackingData, inRequest, outContentProvided, ioHelpContent) : paramErr;
}

OSStatus HMGetWindowContentCallback(WindowRef inWindow, HMWindowContentUPP* outContentUPP)
{
	if (!outContentUPP || !IsValidWindowPtr(inWindow))
		return paramErr;
	pthread_mutex_lock(&g_lock);
	struct HelpEntry* entry = findEntry(inWindow, 0, false, kKindWindow);

	*outContentUPP = entry ? (HMWindowContentUPP) entry->callback : NULL;
	pthread_mutex_unlock(&g_lock);
	return noErr;
}

OSStatus HMGetMenuTitleContentCallback(MenuRef inMenu, HMMenuTitleContentUPP* outContentUPP)
{
	if (!outContentUPP || !_HIIsMenu(inMenu))
		return paramErr;
	pthread_mutex_lock(&g_lock);
	struct HelpEntry* entry = findEntry(inMenu, 0, false, kKindMenuItem);

	*outContentUPP = entry ? (HMMenuTitleContentUPP) entry->callback : NULL;
	pthread_mutex_unlock(&g_lock);
	return noErr;
}

OSStatus HMGetMenuItemContentCallback(MenuRef inMenu, HMMenuItemContentUPP* outContentUPP)
{
	if (!outContentUPP || !_HIIsMenu(inMenu))
		return paramErr;
	pthread_mutex_lock(&g_lock);
	struct HelpEntry* entry = findEntry(inMenu, 0, false, kKindMenuItem);

	*outContentUPP = entry ? (HMMenuItemContentUPP) entry->itemCallback : NULL;
	pthread_mutex_unlock(&g_lock);
	return noErr;
}

// ---- the text of a content ----

static CFStringRef copyBytes(const void* bytes, long length)
{
	return CFStringCreateWithBytes(NULL, bytes, length, CFStringGetSystemEncoding(), false);
}

static CFStringRef copyPascal(const unsigned char* s)
{
	return copyBytes(s + 1, s[0]);
}

static CFStringRef copyStringResource(SInt16 resID, SInt16 index)
{
	Str255 s;

	s[0] = 0;
	GetIndString(s, resID, index);
	return s[0] ? copyPascal(s) : NULL;
}

static CFStringRef copySTRResource(SInt16 resID)
{
	StringHandle h = GetString(resID);

	return h && *h ? copyPascal(*h) : NULL;
}

static CFStringRef copyTextResource(SInt16 resID)
{
	Handle h = GetResource('TEXT', resID);

	return h && *h ? copyBytes(*h, GetHandleSize(h)) : NULL;
}

static CFStringRef copyTEText(TEHandle te)
{
	return te && *te && (*te)->hText && *(*te)->hText ? copyBytes(*(*te)->hText, (*te)->teLength) : NULL;
}

static CFStringRef copyContentText(const HMHelpContent* c)
{
	switch (c->contentType)
	{
		case kHMCFStringContent:
			return c->u.tagCFString ? CFRetain(c->u.tagCFString) : NULL;
		case kHMCFStringLocalizedContent:
			// The string is a key of the program's Localizable.strings
			return c->u.tagCFString ? CFCopyLocalizedString(c->u.tagCFString, NULL) : NULL;
		case kHMPascalStrContent:
			return copyPascal(c->u.tagString);
		case kHMStringResContent:
			return copyStringResource(c->u.tagStringRes.hmmResID, c->u.tagStringRes.hmmIndex);
		case kHMStrResContent:
			return copySTRResource(c->u.tagStrRes);
		case kHMTextResContent:
			return copyTextResource(c->u.tagTextRes);
		case kHMTEHandleContent:
			return copyTEText(c->u.tagTEHandle);
		default:
			return NULL;
	}
}

// ---- the windows of tags and balloons ----

static void textInfo(HIThemeTextInfo* info)
{
	memset(info, 0, sizeof(*info));
	info->version = kHIThemeTextInfoVersionZero;
	info->state = kThemeStateActive;
	info->fontID = kThemeSmallSystemFont;
}

static int marginOf(bool balloon)
{
	return balloon ? kBalloonMargin : kTagMargin;
}

// The size of the window that shows the text or the picture
static CGSize bubbleSize(CFStringRef text, PicHandle picture, bool balloon)
{
	CGFloat width = 0, height = 0;

	if (picture && *picture)
	{
		Rect frame = (*picture)->picFrame;

		width = frame.right - frame.left;
		height = frame.bottom - frame.top;
	}
	else if (text)
	{
		HIThemeTextInfo info;

		textInfo(&info);
		HIThemeGetTextDimensions(text, kMaxTextWidth, &info, &width, &height, NULL);
	}
	return CGSizeMake(width + 2 * marginOf(balloon), height + 2 * marginOf(balloon));
}

static void drawBubble(struct Bubble* bubble)
{
	CGrafPtr port = GetWindowPort(bubble->window);
	CGContextRef context = NULL;
	Rect content;

	if (!port || GetWindowBounds(bubble->window, kWindowContentRgn, &content) != noErr ||
		QDBeginCGContext(port, &context) != noErr)
		return;

	CGFloat width = content.right - content.left, height = content.bottom - content.top;
	CGColorRef background = NULL;
	int margin = marginOf(bubble->balloon);

	CGContextSaveGState(context);
	if (!bubble->balloon && HIThemeBrushCreateCGColor(kThemeBrushNotificationWindowBackground, &background) == noErr)
		CGContextSetFillColorWithColor(context, background);
	else
		CGContextSetRGBFillColor(context, 1, 1, 1, 1);
	CGContextFillRect(context, CGRectMake(0, 0, width, height));
	if (background)
		CGColorRelease(background);
	CGContextSetRGBStrokeColor(context, 0, 0, 0, bubble->balloon ? 1 : 0.4);
	CGContextStrokeRect(context, CGRectMake(0.5, 0.5, width - 1, height - 1));

	if (bubble->text && !bubble->picture)
	{
		HIThemeTextInfo info;

		textInfo(&info);
		// The text box is laid out from the top left
		CGContextTranslateCTM(context, 0, height);
		CGContextScaleCTM(context, 1, -1);
		HIRect box = CGRectMake(margin, margin, width - 2 * margin, height - 2 * margin);

		HIThemeDrawTextBox(bubble->text, &box, &info, context, kHIThemeOrientationNormal);
	}
	CGContextRestoreGState(context);
	QDEndCGContext(port, &context);

	if (bubble->picture && *bubble->picture)
	{
		GrafPtr previous;
		Rect frame = (*bubble->picture)->picFrame;

		OffsetRect(&frame, margin - frame.left, margin - frame.top);
		GetPort(&previous);
		SetPort((GrafPtr) port);
		DrawPicture(bubble->picture, &frame);
		SetPort(previous);
	}
}

static OSStatus bubbleHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	drawBubble(userData);
	return noErr;
}

static void closeBubble(struct Bubble* bubble)
{
	WindowRef window = bubble->window;

	bubble->window = NULL;
	if (window && IsValidWindowPtr(window))
		DisposeWindow(window);
	if (bubble->text)
		CFRelease(bubble->text);
	bubble->text = NULL;
	bubble->picture = NULL;
}

// Shows the text or picture in a window with its top left at origin, kept on the main display. The text is not consumed.
static OSStatus openBubble(struct Bubble* bubble, CFStringRef text, PicHandle picture, bool balloon, CGPoint origin, CGSize size)
{
	static const EventTypeSpec draw = { kEventClassWindow, kEventWindowDrawContent };
	static EventHandlerUPP handler;
	CGRect screen = CGDisplayBounds(CGMainDisplayID());

	closeBubble(bubble);
	origin.x = MAX(0, MIN(origin.x, screen.size.width - size.width));
	origin.y = MAX(0, MIN(origin.y, screen.size.height - size.height));

	Rect bounds = { (short) origin.y, (short) origin.x, (short) (origin.y + size.height), (short) (origin.x + size.width) };
	OSStatus status = CreateNewWindow(kHelpWindowClass, kWindowNoActivatesAttribute | kWindowIgnoreClicksAttribute, &bounds,
		&bubble->window);

	if (status != noErr)
		return status;
	bubble->text = text ? CFRetain(text) : NULL;
	bubble->picture = picture;
	bubble->balloon = balloon;
	if (!handler)
		handler = NewEventHandlerUPP(bubbleHandler);
	InstallEventHandler(GetWindowEventTarget(bubble->window), handler, 1, &draw, bubble, NULL);
	ShowWindow(bubble->window);
	drawBubble(bubble);
	return noErr;
}

// ---- help tags ----

static CGPoint mouseLocation(void)
{
	CGPoint where = { 0, 0 };
	CGEventRef current = CGEventCreate(NULL);

	if (current)
	{
		CGPoint offset = _HIClassicHostOffset();

		where = CGEventGetLocation(current);
		where.x -= offset.x;
		where.y -= offset.y;
		CFRelease(current);
	}
	return where;
}

// Calls the content callback of g_hover
static OSStatus callSupplier(void* callback, CGPoint mouse, HMContentRequest request, HMContentProvidedType* provided)
{
	Point global = { (short) mouse.y, (short) mouse.x };

	if (g_hoverKind == kKindControl)
		return ((HMControlContentProcPtr) callback)((ControlRef) g_hover, global, request, provided, &g_supplied);
	return ((HMWindowContentProcPtr) callback)((WindowRef) g_hover, global, request, provided, &g_supplied);
}

static void hideTag(void)
{
	void* supplier = g_supplier;

	g_supplier = NULL;
	closeBubble(&g_tag);
	if (supplier && g_hover)
	{
		HMContentProvidedType provided = kHMContentNotProvided;

		callSupplier(supplier, mouseLocation(), kHMDisposeContent, &provided);
	}
}

// The window position of a tag of the size, beside the hot rectangle (or below the pointer when the content has none)
static CGPoint tagOrigin(const HMHelpContentRec* content, CGSize size, CGPoint mouse)
{
	Rect r = content->absHotRect;

	if (r.right <= r.left || r.bottom <= r.top)
		return CGPointMake(mouse.x, mouse.y + kPointerOffset);

	CGFloat midX = (r.left + r.right - size.width) / 2, midY = (r.top + r.bottom - size.height) / 2;

	switch (content->tagSide)
	{
		case kHMOutsideTopScriptAligned:
		case kHMOutsideTopLeftAligned:
			return CGPointMake(r.left, r.top - size.height);
		case kHMOutsideTopRightAligned:
			return CGPointMake(r.right - size.width, r.top - size.height);
		case kHMOutsideTopCenterAligned:
			return CGPointMake(midX, r.top - size.height);
		case kHMOutsideLeftCenterAligned:
			return CGPointMake(r.left - size.width, midY);
		case kHMOutsideLeftTopAligned:
			return CGPointMake(r.left - size.width, r.top);
		case kHMOutsideLeftBottomAligned:
			return CGPointMake(r.left - size.width, r.bottom - size.height);
		case kHMOutsideRightCenterAligned:
			return CGPointMake(r.right, midY);
		case kHMOutsideRightTopAligned:
			return CGPointMake(r.right, r.top);
		case kHMOutsideRightBottomAligned:
			return CGPointMake(r.right, r.bottom - size.height);
		case kHMOutsideBottomRightAligned:
			return CGPointMake(r.right - size.width, r.bottom);
		case kHMOutsideBottomCenterAligned:
			return CGPointMake(midX, r.bottom);
		default:
			return CGPointMake(r.left, r.bottom);
	}
}

static OSStatus showTagContent(const HMHelpContentRec* content, CGPoint mouse)
{
	// The Command key asks for the maximum content, where there is one
	int index = (GetCurrentKeyModifiers() & cmdKey) && content->content[kHMMaximumContentIndex].contentType != kHMNoContent
		? kHMMaximumContentIndex : kHMMinimumContentIndex;
	CFStringRef text = copyContentText(&content->content[index]);

	g_tagHotRect = content->absHotRect;
	if (!text || CFStringGetLength(text) == 0)
	{
		if (text)
			CFRelease(text);
		closeBubble(&g_tag);
		return noErr;
	}

	CGSize size = bubbleSize(text, NULL, false);
	OSStatus status = openBubble(&g_tag, text, NULL, false, tagOrigin(content, size, mouse), size);

	CFRelease(text);
	return status;
}

static bool outsideRect(const Rect* r, CGPoint p)
{
	return r->right > r->left && r->bottom > r->top && (p.x < r->left || p.x >= r->right || p.y < r->top || p.y >= r->bottom);
}

static bool offersHelp(void* object, enum ObjectKind kind)
{
	pthread_mutex_lock(&g_lock);
	struct HelpEntry* e = findEntry(object, 0, false, kind);
	bool result = e && (e->hasContent || e->callback);

	pthread_mutex_unlock(&g_lock);
	return result;
}

// The control under the point, or the nearest view containing it that has help, or else the window
static void* helpObjectAt(CGPoint mouse, enum ObjectKind* kind)
{
	Point global = { (short) mouse.y, (short) mouse.x };
	WindowRef window = NULL;
	Rect content;

	if (FindWindow(global, &window) != inContent || !window || !IsWindowActive(window) ||
		GetWindowBounds(window, kWindowContentRgn, &content) != noErr)
		return NULL;

	Point local = { (short) (global.v - content.top), (short) (global.h - content.left) };
	ControlPartCode part;

	for (ControlRef c = FindControlUnderMouse(local, window, &part); c; c = HIViewGetSuperview(c))
	{
		if (offersHelp(c, kKindControl))
		{
			*kind = kKindControl;
			return c;
		}
	}
	*kind = kKindWindow;
	return offersHelp(window, kKindWindow) ? window : NULL;
}

// Shows the tag of g_hover: what its callback supplies, or else its content
static void showHoverTag(CGPoint mouse)
{
	HMHelpContentRec content;
	void* callback = NULL;
	bool have = false;

	pthread_mutex_lock(&g_lock);
	struct HelpEntry* e = findEntry(g_hover, 0, false, g_hoverKind);

	if (e)
	{
		callback = e->callback;
		if (!callback && e->hasContent)
		{
			content = e->content;
			retainContent(&content);
			have = true;
		}
	}
	pthread_mutex_unlock(&g_lock);

	g_tagAutomatic = true;
	if (callback)
	{
		HMContentProvidedType provided = kHMContentNotProvided;

		memset(&g_supplied, 0, sizeof(g_supplied));
		g_supplied.version = kMacHelpVersion;
		if (callSupplier(callback, mouse, kHMSupplyContent, &provided) != noErr || provided != kHMContentProvided || !g_hover)
			return;
		showTagContent(&g_supplied, mouse);
		g_supplier = callback;
	}
	else if (have)
	{
		showTagContent(&content, mouse);
		releaseContent(&content);
	}
}

static void hoverTimer(EventLoopTimerRef timer, void* userData)
{
	CGPoint mouse = mouseLocation();

	if (g_tag.window && !g_tagAutomatic)
	{
		// A tag of HMDisplayTag() stays until it is hidden, a click, or the pointer leaves its hot rectangle
		if (GetCurrentButtonState() || outsideRect(&g_tagHotRect, mouse))
			hideTag();
		return;
	}
	// The tag of an object that is gone
	if (g_tag.window && !g_hover)
		hideTag();
	if (g_tagsHidden)
		return;

	Point global = { (short) mouse.y, (short) mouse.x };
	WindowRef over = NULL;

	// The pointer over the tag itself changes nothing
	if (g_tag.window && FindWindow(global, &over) != inDesk && over == g_tag.window)
		return;

	enum ObjectKind kind = kKindWindow;
	void* object = helpObjectAt(mouse, &kind);

	if (object != g_hover || kind != g_hoverKind)
	{
		hideTag();
		g_hover = object;
		g_hoverKind = kind;
		g_hoverStart = GetCurrentEventTime();
		g_hoverDone = false;
	}
	if (!g_hover)
		return;
	if (GetCurrentButtonState() || (g_tag.window && outsideRect(&g_tagHotRect, mouse)))
	{
		hideTag();
		g_hoverDone = true;
		return;
	}

	// Duration: milliseconds, or microseconds when negative
	EventTime delay = g_delay >= 0 ? g_delay / 1000.0 : -(g_delay / 1000000.0);

	if (!g_hoverDone && GetCurrentEventTime() - g_hoverStart >= delay)
	{
		g_hoverDone = true;
		showHoverTag(mouse);
	}
}

static void startTimer(void)
{
	static EventLoopTimerUPP upp;

	pthread_mutex_lock(&g_lock);
	if (!g_timer)
	{
		if (!upp)
			upp = NewEventLoopTimerUPP(hoverTimer);
		InstallEventLoopTimer(GetMainEventLoop(), kHoverPollMillis / 1000.0, kHoverPollMillis / 1000.0, upp, NULL, &g_timer);
	}
	pthread_mutex_unlock(&g_lock);
}

OSStatus HMSetHelpTagsDisplayed(Boolean inDisplayTags)
{
	g_tagsHidden = !inDisplayTags;
	if (!inDisplayTags)
		hideTag();
	return noErr;
}

Boolean HMAreHelpTagsDisplayed(void)
{
	return !g_tagsHidden;
}

OSStatus HMSetTagDelay(Duration inDelay)
{
	g_delay = inDelay;
	return noErr;
}

OSStatus HMGetTagDelay(Duration* outDelay)
{
	if (!outDelay)
		return paramErr;
	*outDelay = g_delay;
	return noErr;
}

OSStatus HMDisplayTag(const HMHelpContentRec* inContent)
{
	if (!inContent)
		return paramErr;
	if (inContent->version != kMacHelpVersion)
		return hmWrongVersion;
	hideTag();
	g_tagAutomatic = false;

	OSStatus status = showTagContent(inContent, mouseLocation());

	startTimer();
	return status;
}

OSStatus HMHideTag(void)
{
	hideTag();
	g_hoverDone = true;
	return noErr;
}

OSStatus HMHideTagWithOptions(OptionBits inOptions)
{
	// There is no fade: a tag always goes at once
	return HMHideTag();
}

// ---- balloon help ----

Boolean HMGetBalloons(void)
{
	Boolean on;

	pthread_mutex_lock(&g_lock);
	on = g_balloons;
	pthread_mutex_unlock(&g_lock);
	return on;
}

OSErr HMSetBalloons(Boolean flag)
{
	pthread_mutex_lock(&g_lock);
	g_balloons = flag != 0;
	pthread_mutex_unlock(&g_lock);
	if (!flag)
		closeBubble(&g_balloon);
	return noErr;
}

Boolean HMIsBalloon(void)
{
	return g_balloon.window != NULL;
}

OSErr HMRemoveBalloon(void)
{
	closeBubble(&g_balloon);
	return noErr;
}

OSErr HMGetBalloonWindow(WindowRef* window)
{
	if (!window)
		return paramErr;
	*window = g_balloon.window;
	return g_balloon.window ? noErr : hmNoBalloonUp;
}

// The text (owned by the caller) or the picture of a message
static OSErr copyMessage(const HMMessageRecord* message, CFStringRef* text, PicHandle* picture)
{
	*text = NULL;
	*picture = NULL;
	switch (message->hmmHelpType)
	{
		case khmmString:
			*text = copyPascal(message->u.hmmString);
			break;
		case khmmStringRes:
			*text = copyStringResource(message->u.hmmStringRes.hmmResID, message->u.hmmStringRes.hmmIndex);
			break;
		case khmmSTRRes:
			*text = copySTRResource(message->u.hmmSTRRes);
			break;
		case khmmTERes:
			*text = copyTextResource(message->u.hmmTERes);
			break;
		case khmmTEHandle:
			*text = copyTEText(message->u.hmmTEHandle);
			break;
		case khmmPict:
			*picture = GetPicture(message->u.hmmPict);
			break;
		case khmmPictHandle:
			*picture = message->u.hmmPictHandle;
			break;
		default:
			return hmUnknownHelpType;
	}
	return *text || *picture ? noErr : resNotFound;
}

OSErr HMBalloonRect(const HMMessageRecord* message, Rect* rect)
{
	CFStringRef text;
	PicHandle picture;

	if (!message || !rect)
		return paramErr;

	OSErr status = copyMessage(message, &text, &picture);

	if (status != noErr)
		return status;

	CGSize size = bubbleSize(text, picture, true);

	SetRect(rect, 0, 0, (short) size.width, (short) size.height);
	if (text)
		CFRelease(text);
	return noErr;
}

OSErr HMShowBalloon(const HMMessageRecord* message, Point tip, Rect* alternateRect, Ptr tipProc, SInt16 theProc, SInt16 variant,
	SInt16 method)
{
	CFStringRef text;
	PicHandle picture;

	// The balloon is a window of its own: the tip function, the window definition, its variant and the method are not used
	if (!HMGetBalloons())
		return hmHelpDisabled;
	if (!message)
		return paramErr;

	OSErr status = copyMessage(message, &text, &picture);

	if (status != noErr)
		return status;

	CGSize size = bubbleSize(text, picture, true);
	OSStatus opened = openBubble(&g_balloon, text, picture, true, CGPointMake(tip.h + kBalloonMargin, tip.v + kBalloonMargin), size);

	if (text)
		CFRelease(text);
	return opened;
}

OSErr HMGetHelpMenuHandle(MenuRef* menu)
{
	if (!menu)
		return paramErr;

	MenuRef help = GetMenuHandle(kHMHelpMenuID);

	if (!help)
	{
		if (!g_helpMenu)
		{
			if (CreateNewMenu(kHMHelpMenuID, 0, &g_helpMenu) != noErr)
				return hmHelpManagerNotInited;
			SetMenuTitleWithCFString(g_helpMenu, CFSTR("Help"));
		}
		InsertMenu(g_helpMenu, 0);
		help = g_helpMenu;
	}
	*menu = help;
	return noErr;
}

OSStatus HMGetHelpMenu(MenuRef* outHelpMenu, MenuItemIndex* outFirstCustomItemIndex)
{
	MenuRef menu;
	OSStatus status = HMGetHelpMenuHandle(&menu);

	if (status != noErr)
		return status;
	if (outHelpMenu)
		*outHelpMenu = menu;
	// No built-in items are inserted before the caller's items.
	if (outFirstCustomItemIndex)
		*outFirstCustomItemIndex = 1;
	return noErr;
}

// The font and size are kept for the program; balloons are drawn in the system's small font
OSErr HMGetFont(SInt16* font)
{
	if (!font)
		return paramErr;
	*font = g_font;
	return noErr;
}

OSErr HMGetFontSize(SInt16* size)
{
	if (!size)
		return paramErr;
	*size = g_fontSize;
	return noErr;
}

OSErr HMSetFont(SInt16 font)
{
	g_font = font;
	return noErr;
}

OSErr HMSetFontSize(SInt16 size)
{
	g_fontSize = size;
	return noErr;
}

OSErr HMSetDialogResID(SInt16 resID)
{
	g_dialogResID = resID;
	return noErr;
}

OSErr HMGetDialogResID(SInt16* resID)
{
	if (!resID)
		return paramErr;
	*resID = g_dialogResID;
	return noErr;
}

// A resource ID of -1 takes the menu's association away
OSErr HMSetMenuResID(SInt16 menuID, SInt16 resID)
{
	OSErr status = noErr;

	pthread_mutex_lock(&g_lock);
	struct MenuResID** link = &g_menuResIDs;

	while (*link && (*link)->menuID != menuID)
		link = &(*link)->next;
	if (resID == -1)
	{
		struct MenuResID* old = *link;

		if (old)
		{
			*link = old->next;
			free(old);
		}
	}
	else
	{
		if (!*link)
		{
			*link = calloc(1, sizeof(**link));
			if (*link)
				(*link)->menuID = menuID;
		}
		if (*link)
			(*link)->resID = resID;
		else
			status = memFullErr;
	}
	pthread_mutex_unlock(&g_lock);
	return status;
}

OSErr HMGetMenuResID(SInt16 menuID, SInt16* resID)
{
	if (!resID)
		return paramErr;
	pthread_mutex_lock(&g_lock);
	struct MenuResID* m = g_menuResIDs;

	while (m && m->menuID != menuID)
		m = m->next;
	*resID = m ? m->resID : -1;
	pthread_mutex_unlock(&g_lock);
	return noErr;
}

#endif
