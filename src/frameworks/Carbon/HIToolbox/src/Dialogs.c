/*
 This file is part of Darling.

 Copyright (C) 2026 fr4nck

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

// The Dialog Manager (Macintosh Toolbox Essentials, chapter 6). A dialog is a window of the Window Manager made from
// a 'DLOG' resource, or an 'ALRT' resource for an alert, with the items of a 'DITL' resource. The dialog's
// reference is its window's reference, as on Mac OS X.
//
// Every item is a control of the Control Manager in the window (GetDialogItemAsControl()). The buttons, check boxes,
// radio buttons and the controls of 'CNTL' resources draw themselves and are tracked by the window's standard
// handling of clicks. The other items (static and edit text, pictures, icons, user items) have a control that holds
// their data: its kind and its data tags are those of a static text, edit text, picture, icon or user pane control,
// and the text and selection of the text items are the item's (the control asks the Dialog Manager, which keeps the
// text in the item's handle). The Dialog Manager draws these items itself into the window's QuickDraw port, so their
// controls do not draw: static and edit text (word wrapped, with the dialog font, ParamText's ^0 to ^3 replaced in
// static text), the frame of edit text, the outline of the default button, 'PICT' pictures, 'ICON' icons, and user
// items through the procedure SetDialogItem() gave them.
//
// ModalDialog() runs the Carbon event loop until an enabled item is hit; the events go to their targets as usual,
// except clicks outside the dialog. Return and Enter hit the default item, Escape and Command-period the cancel
// item; other keys go to the edit text item that has the focus. The edit text of a dialog is edited by one TextEdit
// record, which GetDialogTextEditHandle() returns: it is moved over the item that has the focus (SelectDialogItemText(),
// a click, Tab) and gets the text of the item, which gets the text back when the focus goes or the text is asked for.
//
// Of the color tables of 'dctb' and 'actb' resources the content color is applied (the frame and controls keep the
// theme's colors). Not available: the item color tables of 'ictb' resources, the
// alert icons and sounds, and the later stages of an alert (each alert is at stage 1).

#include "HIAdoptedDialog.h"
#include <HIToolbox/Dialogs.h>
#include <HIToolbox/TextEdit.h>
#include <HIToolbox/TSMTE.h>
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/Controls.h>
#include <HIToolbox/ControlDefinitions.h>
#include <HIToolbox/MacWindows.h>
#include "ControlsInternal.h"
#include "HIToolboxPrivate.h"
#include "HIToolboxInternal.h"
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MacRecordHeap.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/Resources.h>
#include <AE/AEDataModel.h>
#include <CoreText/CoreText.h>
#include <stdlib.h>
#include <string.h>

ModalFilterUPP NewModalFilterUPP(ModalFilterProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeModalFilterUPP(ModalFilterUPP userUPP)
{
}

Boolean InvokeModalFilterUPP(DialogRef theDialog, EventRecord* theEvent, DialogItemIndex* itemHit, ModalFilterUPP userUPP)
{
	return userUPP ? (*_MixedModeCallableProc(userUPP))(theDialog, theEvent, itemHit) : false;
}

UserItemUPP NewUserItemUPP(UserItemProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeUserItemUPP(UserItemUPP userUPP)
{
}

void InvokeUserItemUPP(DialogRef theDialog, DialogItemIndex itemNo, UserItemUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(theDialog, itemNo);
}

#ifndef __LP64__
// the size of an 'ICON'
enum { kIconSize = 128 };

ModalFilterYDUPP NewModalFilterYDUPP(ModalFilterYDProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeModalFilterYDUPP(ModalFilterYDUPP userUPP)
{
}

Boolean InvokeModalFilterYDUPP(DialogRef theDialog, EventRecord* theEvent, short* itemHit, void* yourDataPtr, ModalFilterYDUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(theDialog, theEvent, itemHit, yourDataPtr) : false;
}

// QuickDraw calls that the public QuickDraw header of this tree does not declare
void GetPort(GrafPtr* port);
void SetPort(GrafPtr port);
RgnHandle NewRgn(void);
void DisposeRgn(RgnHandle region);
void ClipRect(const Rect* rect);
void GetClip(RgnHandle region);
void SetClip(RgnHandle region);
void EraseRect(const Rect* rect);
void TextFont(short font);
void TextSize(short size);

enum
{
	kHiddenOffset = 16384,	// HideDialogItem() moves an item this far to the right
	kEditInset = 3,			// the frame of edit text is outside the item's rectangle
	kTextSize = 12,
};

typedef struct DialogItem
{
	DialogItemType type;	// with itemDisable
	Rect bounds;
	Handle text;			// static and edit text
	Handle image;			// picture or icon handle supplied directly
	ControlRef control;		// buttons, check boxes, radio buttons and 'CNTL' controls
	ControlRef data;		// the other items: the control that holds the item's data (it does not draw)
	SInt16 selStart, selEnd;	// edit text: the selection when the record is not over the item
	SInt16 resourceID;		// pictures, icons and 'CNTL' controls
	UserItemUPP proc;		// user items
	CFStringRef string;		// the static text of a standard alert (its Handle is empty)
	SInt16 textSize;		// 0 for the size of the dialog font
	bool bold;
} DialogItem;

struct OpaqueDialogPtr;

Boolean _HIControlIsInWindow(const void* control, WindowRef window); // Controls.c

struct OldItems
{
	struct OldItems* next;
	DialogItem* items;
};

typedef struct Dialog
{
	WindowRef window;
	DialogItemIndex count;
	DialogItem* items;
	DialogItemIndex defaultItem, cancelItem;
	DialogItemIndexZeroBased focus;	// the edit text item that gets the keys, or -1
	DialogItemIndex hit;			// the item ModalDialog() returns, 0 while none
	int modal;						// ModalDialog() is running for this dialog
	SInt16 font;
	EventHandlerRef handler;
	TEHandle te;					// the record that edits the edit text; made with the dialog, covers the window when there is none
	TSMDocumentID tsmDocument;
	TSMTERecHandle tsmteRecord;
	int teItem;						// the item the record is over, or -1
	Handle ownedItems;				// the list of items NewDialog() was given: the dialog owns it
	SInt16 alertIcon;				// the icon drawn in the corner of a standard alert, or -1
	bool marksDefault;				// an alert, or SetDialogDefaultItem() was called: the default button is shown as such
	SInt16 timeoutButton;			// SetDialogTimeout()
	UInt32 timeoutSeconds;
	UInt32 timeoutStart;
	EventMask eventMask;
	bool tracksCursor;
	// CreateStandardSheet(): where the command of the button that closes the sheet goes
	EventTargetRef notifyTarget;
	EventHandlerRef sheetHandler;
	EventLoopTimerRef sheetTimer;	// the button that was hit is being acted on
	UInt32 sheetCommand;
	bool adopted;					// over a record that the program made (HIAdoptedDialog.h)
	int holds;						// the calls on such a record that are under way
	TEHandle programTE;				// its textH: another record in te is ours
	struct OldItems* oldItems;		// lists that a call inside such a call replaced: the outer one may still be reading them
	struct Dialog* next;
} Dialog;

// What a DialogRecord has after its WindowRecord (Inside Macintosh: Macintosh Toolbox Essentials, "Dialog Manager", "Dialog
// Records"; DialogRecord in Dialogs.h). The dialog's window has room for it right after the fields of a WindowRecord, so a
// program that uses a DialogPtr as a record (reading textH to call TEIdle, for one) finds them there.
#pragma pack(push, 2)
typedef struct DialogRecordFields
{
	Handle items;
	TEHandle textH;
	SInt16 editField;	// the number of the edit text item that has the focus, less one; -1 for none
	SInt16 editOpen;
	SInt16 aDefItem;
} DialogRecordFields;
#pragma pack(pop)

static void syncRecordFields(Dialog* d)
{
	DialogRecordFields* f = _HIWindowDialogFields(d->window);

	if (!f)
		return;
	f->items = d->ownedItems;
	f->textH = d->te;
	f->editField = (SInt16) d->focus;
	f->aDefItem = (SInt16) d->defaultItem;
}

static Dialog* g_dialogs;
// A program of the classic Mac OS (68k, or a fragment that imports InterfaceLib and not CarbonLib)
static bool g_classicProgram;

void _HIDialogsSetClassicProgram(Boolean classic)
{
	g_classicProgram = classic;
}

Boolean _HIDialogsClassicProgram(void)
{
	return g_classicProgram;
}
static SInt16 g_dialogFont;
static SInt16 g_alertStage;
static unsigned char g_paramText[4][256];

static unsigned be16(const unsigned char* p)
{
	return (unsigned) p[0] << 8 | p[1];
}

static Rect rectAt(const unsigned char* p)
{
	Rect r = { (SInt16) be16(p), (SInt16) be16(p + 2), (SInt16) be16(p + 4), (SInt16) be16(p + 6) };

	return r;
}

static Dialog* dialogOf(DialogRef ref)
{
	for (Dialog* d = g_dialogs; d; d = d->next)
	{
		if ((DialogRef) d->window == ref)
			return d;
	}
	return NULL;
}

static DialogRef refOf(Dialog* d)
{
	return (DialogRef) d->window;
}

static DialogItem* itemOf(Dialog* d, DialogItemIndex itemNo)
{
	return d && itemNo >= 1 && itemNo <= d->count ? &d->items[itemNo - 1] : NULL;
}

// The item that the handle names: the one GetDialogItem() gives, or the control GetDialogItemAsControl() gives, which a program passes to
// GetDialogItemText() and SetDialogItemText() when the dialog has an embedding hierarchy (Dialog Manager Reference, SetDialogItemText)
static DialogItem* itemOfHandle(Handle h, Dialog** owner)
{
	for (Dialog* d = g_dialogs; d && h; d = d->next)
	{
		if (d->adopted)
			continue;	// its handles are the program's and can have changed since the record was read
		for (int i = 0; i < d->count; i++)
		{
			if (d->items[i].text == h || d->items[i].image == h || (Handle) d->items[i].control == h || (Handle) d->items[i].data == h)
			{
				if (owner)
					*owner = d;
				return &d->items[i];
			}
		}
	}
	return NULL;
}

static unsigned kindOf(const DialogItem* item)
{
	return item->type & ~itemDisable;
}

// What GetDialogItem gives for the item
static Handle handleOf(const DialogItem* item)
{
	return item->control ? (Handle) item->control : kindOf(item) == userItem ? (Handle) item->proc : item->image ? item->image : item->text;
}

static bool isHidden(const DialogItem* item)
{
	return item->bounds.left >= kHiddenOffset / 2;
}

// An item that is not on view: hidden itself (HideDialogItem), or with a control embedded in a control that is hidden (Control Manager
// Reference: a hidden control's embedded controls are hidden with it). The Dialog Manager neither draws nor finds such an item.
static bool isConcealed(const DialogItem* item)
{
	if (isHidden(item))
		return true;
	for (ControlRef c = item->control ? item->control : item->data; c; c = HIViewGetSuperview(c))
	{
		if (!IsControlVisible(c))
			return true;
	}
	return false;
}

static bool isTextItem(const DialogItem* item)
{
	return kindOf(item) == statText || kindOf(item) == editText;
}

#pragma mark Edit text

static CTFontRef copyDialogFont(SInt16 font);

// The record that edits the edit text (a DialogRecord\x27s textH)
static void ensureTE(Dialog* d)
{
	// the record of an adopted dialog is the program's, and so is what it lacks
	if (d->te || d->adopted)
		return;

	int first = -1;

	for (int i = 0; i < d->count && first < 0; i++)
	{
		if (kindOf(&d->items[i]) == editText)
			first = i;
	}
	GrafPtr saved = NULL, port = (GrafPtr) GetWindowPort(d->window);
	Rect bounds;

	// A dialog without edit text has a record too (a DialogRecord\x27s textH is not NULL); it covers the window
	if (first >= 0)
		bounds = d->items[first].bounds;
	else
		GetWindowPortBounds(d->window, &bounds);
	GetPort(&saved);
	SetPort(port);
	TextFont(d->font);
	TextSize(kTextSize);
	d->te = TENew(&bounds, &bounds);
	SetPort(saved);
	d->teItem = -1;
	syncRecordFields(d);
}

// The text of the record goes back to the item it is over
static void saveTE(Dialog* d)
{
	if (!d->te || d->teItem < 0 || d->teItem >= d->count)
		return;

	DialogItem* item = &d->items[d->teItem];
	Size n = _RecordGetMMHandleSize((*d->te)->hText);

	item->selStart = (*d->te)->selStart;
	item->selEnd = (*d->te)->selEnd;

	if (n > 255)
		n = 255;
	_RecordSetMMHandleSize(item->text, (size_t) n);
	if (n)
		memcpy(*item->text, **(*d->te)->hText ? *(*d->te)->hText : "", n);
}

// The record is put over the item, with its text; the whole text is selected
static void loadTE(Dialog* d, int index)
{
	ensureTE(d);
	if (!d->te || index < 0 || index >= d->count || kindOf(&d->items[index]) != editText || d->teItem == index)
		return;
	saveTE(d);

	DialogItem* item = &d->items[index];
	TEPtr t;

	d->teItem = index;
	t = *d->te;
	t->destRect = t->viewRect = item->bounds;
	TESetText(*item->text, _RecordGetMMHandleSize(item->text), d->te);
	TESetSelect(0, 32767, d->te);
}

// A copy of a resource's data; the resource itself stays loaded for others that use it. A classic program that keeps its
// resources packed has them unpacked by its own check-load routine first (_HISetClassicResourceLoader).
static unsigned char* copyResource(ResType type, SInt16 id, Size* length)
{
	unsigned char* checked = _HICopyClassicResource(type, id, length);

	if (checked)
		return checked;

	Handle h = GetResource(type, id);

	*length = 0;
	if (!h || !*h)
		return NULL;

	Size n = GetHandleSize(h);
	unsigned char* copy = malloc(n ? n : 1);

	if (!copy)
		return NULL;
	memcpy(copy, *h, n);
	*length = n;
	return copy;
}

#pragma mark Text of the items

// The text of the items is the handle of the item (MacRoman); the control of the item asks for it and tells of
// changes (HIControlTextOwner)
static DialogItem* itemOfControl(Dialog* d, ControlRef control)
{
	for (int i = 0; i < d->count; i++)
	{
		if (d->items[i].data == control)
			return &d->items[i];
	}
	return NULL;
}

static void redrawItem(Dialog* d, int index);

// The window of a record of the program's own can be disposed of by the program's procedures, during a call on it
static bool windowGone(Dialog* d)
{
	return d->adopted && !IsValidWindowPtr(d->window);
}
static void setItemControlBounds(DialogItem* item);

static CFStringRef copyItemText(ControlRef control, void* refCon)
{
	Dialog* d = refCon;
	DialogItem* item = itemOfControl(d, control);

	if (!item)
		return NULL;
	if (item->string)
		return CFRetain(item->string);
	if (d->te && d->teItem == (int) (item - d->items))
		saveTE(d);

	Size n = item->text && *item->text ? _RecordGetMMHandleSize(item->text) : 0;

	return CFStringCreateWithBytes(NULL, n ? (const UInt8*) *item->text : (const UInt8*) "", n, kCFStringEncodingMacRoman, false);
}

// New text for the item: the handle (and the record, when it is over the item) get it and the item is drawn again
static OSStatus setItemBytes(Dialog* d, DialogItem* item, const unsigned char* bytes, size_t length)
{
	int index = (int) (item - d->items);

	if (!item->text || _RecordSetMMHandleSize(item->text, length) != 0)
		return memFullErr;
	if (length)
		memcpy(*item->text, bytes, length);
	if (d->te && d->teItem == index)
	{
		TESetText(length ? *item->text : "", length, d->te);
		TESetSelect(32767, 32767, d->te);
	}
	redrawItem(d, index);
	return noErr;
}

static OSStatus setItemText(ControlRef control, CFStringRef text, void* refCon)
{
	Dialog* d = refCon;
	DialogItem* item = itemOfControl(d, control);
	CFIndex length = 0, capacity = CFStringGetMaximumSizeForEncoding(CFStringGetLength(text), kCFStringEncodingMacRoman) + 1;
	OSStatus status;

	if (!item)
		return paramErr;

	UInt8* bytes = malloc(capacity);

	if (!bytes)
		return memFullErr;
	if (CFStringGetBytes(text, CFRangeMake(0, CFStringGetLength(text)), kCFStringEncodingMacRoman, '?', false, bytes, capacity, &length) <= 0)
		length = 0;
	if (item->string)
	{
		// the text of a standard alert
		CFRelease(item->string);
		item->string = CFStringCreateCopy(NULL, text);
		redrawItem(d, (int) (item - d->items));
		status = noErr;
	}
	else
		status = setItemBytes(d, item, bytes, (size_t) length);
	free(bytes);
	return status;
}

static OSStatus getItemSelection(ControlRef control, SInt16* start, SInt16* end, void* refCon)
{
	Dialog* d = refCon;
	DialogItem* item = itemOfControl(d, control);

	if (!item)
		return paramErr;
	if (d->te && d->teItem == (int) (item - d->items))
	{
		*start = (*d->te)->selStart;
		*end = (*d->te)->selEnd;
	}
	else
	{
		*start = item->selStart;
		*end = item->selEnd;
	}
	return noErr;
}

static OSStatus setItemSelection(ControlRef control, SInt16 start, SInt16 end, void* refCon)
{
	Dialog* d = refCon;
	DialogItem* item = itemOfControl(d, control);

	if (!item)
		return paramErr;
	if (d->te && d->teItem == (int) (item - d->items))
	{
		TESetSelect(start, end, d->te);
		redrawItem(d, (int) (item - d->items));
	}
	else
	{
		item->selStart = start;
		item->selEnd = end;
	}
	return noErr;
}

static const HIControlTextOwner kItemTextOwner = { copyItemText, setItemText, getItemSelection, setItemSelection };

#pragma mark Drawing

static CTFontRef copyDialogFont(SInt16 font)
{
	// The fonts of the classic font numbers; 0 and 1 are the system and application fonts
	static const struct { SInt16 number; CFStringRef name; } kFonts[] = {
		{ 2, CFSTR("New York") }, { 3, CFSTR("Geneva") }, { 4, CFSTR("Monaco") }, { 20, CFSTR("Times") },
		{ 21, CFSTR("Helvetica") }, { 22, CFSTR("Courier") },
	};
	CTFontRef result = NULL;

	for (size_t i = 0; i < sizeof(kFonts) / sizeof(kFonts[0]) && !result; i++)
	{
		if (kFonts[i].number == font)
			result = CTFontCreateWithName(kFonts[i].name, kTextSize, NULL);
	}
	if (!result)
		result = CTFontCreateUIFontForLanguage(font == 1 ? kCTFontUIFontApplication : kCTFontUIFontSystem, kTextSize, NULL);
	if (!result)
		result = CTFontCreateWithName(CFSTR("Helvetica"), kTextSize, NULL);
	return result;
}

static CTLineRef createLine(CTFontRef font, const unsigned char* bytes, CFIndex length)
{
	CFStringRef string = CFStringCreateWithBytes(NULL, bytes, length, kCFStringEncodingMacRoman, false);

	if (!string)
		return NULL;

	CGColorSpaceRef space = CGColorSpaceCreateDeviceGray();
	CGFloat comps[2] = { 0, 1 };
	CGColorRef color = CGColorCreate(space, comps);
	CFStringRef keys[2] = { kCTFontAttributeName, kCTForegroundColorAttributeName };
	CFTypeRef values[2] = { font, color };
	CFDictionaryRef attrs = CFDictionaryCreate(NULL, (const void**) keys, (const void**) values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef attributed = CFAttributedStringCreate(NULL, string, attrs);
	CTLineRef line = CTLineCreateWithAttributedString(attributed);

	CFRelease(attributed);
	CFRelease(attrs);
	CGColorRelease(color);
	CGColorSpaceRelease(space);
	CFRelease(string);
	return line;
}

static double lineWidth(CTFontRef font, const unsigned char* bytes, CFIndex length)
{
	CTLineRef line = createLine(font, bytes, length);
	double width = line ? CTLineGetTypographicBounds(line, NULL, NULL, NULL) : 0;

	if (line)
		CFRelease(line);
	return width;
}

// Lays out a string in the width of the rectangle, from its top; draws it when ctx is given. Returns the height.
static CGFloat layoutString(CGContextRef ctx, CTFontRef font, CFStringRef string, const Rect* r)
{
	CFStringRef keys[1] = { kCTFontAttributeName };
	CFTypeRef values[1] = { font };
	CFDictionaryRef attrs = CFDictionaryCreate(NULL, (const void**) keys, (const void**) values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef attributed = CFAttributedStringCreate(NULL, string, attrs);
	CTTypesetterRef typesetter = CTTypesetterCreateWithAttributedString(attributed);
	CGFloat ascent = CTFontGetAscent(font), lineHeight = ascent + CTFontGetDescent(font) + CTFontGetLeading(font);
	CGFloat y = 0;
	CFIndex start = 0, length = CFStringGetLength(string);

	while (start < length)
	{
		CFIndex count = CTTypesetterSuggestLineBreak(typesetter, start, r->right - r->left);

		if (count <= 0)
			break;
		if (ctx)
		{
			CTLineRef line = CTTypesetterCreateLine(typesetter, CFRangeMake(start, count));

			CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(1, -1));
			CGContextSetTextPosition(ctx, r->left, r->top + y + ascent);
			CTLineDraw(line, ctx);
			CFRelease(line);
		}
		y += lineHeight;
		start += count;
	}
	CFRelease(typesetter);
	CFRelease(attributed);
	CFRelease(attrs);
	return y;
}

static CTFontRef copyAlertFont(CGFloat size, bool bold)
{
	return CTFontCreateUIFontForLanguage(bold ? kCTFontUIFontEmphasizedSystem : kCTFontUIFontSystem, size, NULL);
}

// The icon in the corner of a standard alert: the stop sign, the caution triangle, or the note (a speech bubble)
static void drawAlertIcon(CGContextRef ctx, SInt16 kind)
{
	CGRect box = CGRectMake(20, 20, 64, 64);

	CGContextSaveGState(ctx);
	if (kind == kAlertStopAlert)
	{
		CGFloat c = 20 + 32, r = 30, k = r * 0.414;

		CGContextMoveToPoint(ctx, c - k, c - r);
		CGContextAddLineToPoint(ctx, c + k, c - r);
		CGContextAddLineToPoint(ctx, c + r, c - k);
		CGContextAddLineToPoint(ctx, c + r, c + k);
		CGContextAddLineToPoint(ctx, c + k, c + r);
		CGContextAddLineToPoint(ctx, c - k, c + r);
		CGContextAddLineToPoint(ctx, c - r, c + k);
		CGContextAddLineToPoint(ctx, c - r, c - k);
		CGContextClosePath(ctx);
		CGContextSetRGBFillColor(ctx, 0.85, 0.15, 0.12, 1);
		CGContextFillPath(ctx);
		CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
		CGContextFillRect(ctx, CGRectMake(c - 14, c - 4, 28, 8));
	}
	else if (kind == kAlertCautionAlert)
	{
		CGContextMoveToPoint(ctx, box.origin.x + 32, box.origin.y + 2);
		CGContextAddLineToPoint(ctx, box.origin.x + 62, box.origin.y + 58);
		CGContextAddLineToPoint(ctx, box.origin.x + 2, box.origin.y + 58);
		CGContextClosePath(ctx);
		CGContextSetRGBFillColor(ctx, 0.98, 0.78, 0.1, 1);
		CGContextFillPath(ctx);
		CGContextSetRGBFillColor(ctx, 0.15, 0.15, 0.15, 1);
		CGContextFillRect(ctx, CGRectMake(box.origin.x + 29, box.origin.y + 20, 6, 22));
		CGContextFillRect(ctx, CGRectMake(box.origin.x + 29, box.origin.y + 46, 6, 6));
	}
	else if (kind == kAlertNoteAlert)
	{
		CGContextSetRGBFillColor(ctx, 0.25, 0.5, 0.9, 1);
		CGContextFillEllipseInRect(ctx, CGRectInset(box, 2, 2));
		CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
		CGContextFillRect(ctx, CGRectMake(box.origin.x + 29, box.origin.y + 28, 6, 22));
		CGContextFillRect(ctx, CGRectMake(box.origin.x + 29, box.origin.y + 16, 6, 6));
	}
	CGContextRestoreGState(ctx);
}

// Draws text from the top left of the rectangle, wrapped at spaces and at returns. Returns the end of the text.
static CGPoint drawWrapped(CGContextRef ctx, CTFontRef font, const Rect* r, const unsigned char* s)
{
	CGFloat ascent = CTFontGetAscent(font), lineHeight = ascent + CTFontGetDescent(font) + CTFontGetLeading(font);
	CGFloat width = r->right - r->left, y = r->top + ascent;
	CGPoint end = CGPointMake(r->left, r->top);
	unsigned start = 1, length = s[0];

	if (lineHeight < 1)
		lineHeight = kTextSize + 3;
	while (start <= length)
	{
		unsigned stop = start, lastSpace = 0;

		// The longest run that fits, broken after a space when it does not fit
		while (stop <= length && s[stop] != '\r')
		{
			if (stop > start && lineWidth(font, s + start, stop - start + 1) > width)
			{
				if (lastSpace)
					stop = lastSpace + 1;
				break;
			}
			if (s[stop] == ' ')
				lastSpace = stop;
			stop++;
		}

		CTLineRef line = createLine(font, s + start, stop - start);

		end = CGPointMake(r->left, y - ascent);
		if (line)
		{
			if (ctx)
			{
				CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(1, -1));
				CGContextSetTextPosition(ctx, r->left, y);
				CTLineDraw(line, ctx);
			}
			end.x += CTLineGetTypographicBounds(line, NULL, NULL, NULL);
			CFRelease(line);
		}

		bool newline = stop <= length && s[stop] == '\r';
		unsigned next = newline ? stop + 1 : stop;

		if (newline || next <= length)
		{
			y += lineHeight;
			if (next > length)
				end = CGPointMake(r->left, y - ascent);
		}
		start = next;
	}
	return end;
}

// ParamText's ^0 to ^3 replaced in static text
static void substitute(const unsigned char* in, unsigned char* out)
{
	unsigned n = 0;

	for (unsigned i = 1; i <= in[0] && n < 255; i++)
	{
		if (in[i] == '^' && i < in[0] && in[i + 1] >= '0' && in[i + 1] <= '3')
		{
			const unsigned char* p = g_paramText[in[i + 1] - '0'];

			for (unsigned k = 1; k <= p[0] && n < 255; k++)
				out[++n] = p[k];
			i++;
		}
		else
			out[++n] = in[i];
	}
	out[0] = (unsigned char) n;
}

static void itemText(const DialogItem* item, unsigned char* out)
{
	Size n = item->text && *item->text ? _RecordGetMMHandleSize(item->text) : 0;

	if (n > 255)
		n = 255;
	out[0] = (unsigned char) n;
	if (n)
		memcpy(out + 1, *item->text, n);
}

// A QuickDraw context of the port in QuickDraw's coordinates (y down from the top left of portRect)
static CGContextRef beginContext(CGrafPtr port)
{
	CGContextRef ctx = NULL;
	Rect bounds;

	if (QDBeginCGContext(port, &ctx) != noErr || !ctx)
		return NULL;
	GetPortBounds(port, &bounds);
	CGContextSaveGState(ctx);
	CGContextTranslateCTM(ctx, 0, bounds.bottom - bounds.top);
	CGContextScaleCTM(ctx, 1, -1);
	return ctx;
}

static void endContext(CGrafPtr port, CGContextRef ctx)
{
	CGContextRestoreGState(ctx);
	QDEndCGContext(port, &ctx);
}

static CGRect cgRect(const Rect* r)
{
	return CGRectMake(r->left, r->top, r->right - r->left, r->bottom - r->top);
}

// An 'ICON' resource: 32 by 32 pixels, one bit each, scaled to the rectangle
// Whether there is a 'cicn' resource of that ID
static bool hasColorIcon(SInt16 id)
{
	Size size = 0;
	unsigned char* icon = copyResource('cicn', id, &size);

	free(icon);
	return icon != NULL;
}

static void drawIcon(CGContextRef ctx, const DialogItem* item)
{
	// a color icon is plotted with QuickDraw instead
	if (item->image || hasColorIcon(item->resourceID))
		return;

	Size size;
	unsigned char* checked = _HICopyClassicResource('ICON', item->resourceID, &size);
	Handle icon = checked ? NULL : GetResource('ICON', item->resourceID);

	if (!checked)
	{
		if (!icon || !*icon)
			return;
		size = GetHandleSize(icon);
	}
	if (size < 128)
	{
		free(checked);
		return;
	}

	const unsigned char* bits = checked ? checked : (const unsigned char*) *icon;
	CGFloat w = (item->bounds.right - item->bounds.left) / 32.0, h = (item->bounds.bottom - item->bounds.top) / 32.0;

	CGContextSetRGBFillColor(ctx, 0, 0, 0, 1);
	for (int y = 0; y < 32; y++)
	{
		for (int x = 0; x < 32; x++)
		{
			if (bits[y * 4 + x / 8] & (0x80 >> (x % 8)))
				CGContextFillRect(ctx, CGRectMake(item->bounds.left + x * w, item->bounds.top + y * h, w, h));
		}
	}
	free(checked);
}

// The bold outline of the default button of a classic program: a round-cornered frame with a pen of 3 pixels whose outer edge is 4
// pixels outside the button, its corner diameter half the frame's height and 2; gray while the button cannot be used ("Macintosh
// Toolbox Essentials", "Using an Application-Defined Item to Draw the Bold Outline for a Default Button"). The Dialog Manager
// draws it in alerts (same book) and for the item of SetDialogDefaultItem() (Dialog Manager Reference), in no other dialog.
static void drawDefaultOutline(CGContextRef ctx, Dialog* d, DialogItem* item)
{
	CGRect frame = CGRectInset(cgRect(&item->bounds), -4, -4);
	CGFloat radius = (floor(frame.size.height / 2) + 2) / 2;
	CGFloat shade = IsControlEnabled(item->control) && IsWindowHilited(d->window) ? 0 : 0.5;
	CGPathRef path = CGPathCreateWithRoundedRect(CGRectInset(frame, 1.5, 1.5), radius - 1.5, radius - 1.5, NULL);

	CGContextSetRGBStrokeColor(ctx, shade, shade, shade, 1);
	CGContextSetLineWidth(ctx, 3);
	CGContextAddPath(ctx, path);
	CGContextStrokePath(ctx);
	CGPathRelease(path);
}

// Another program's default button is the window's default button, which its control draws
static void markDefaultButton(Dialog* d)
{
	DialogItem* item = d->defaultItem > 0 && d->defaultItem <= d->count ? &d->items[d->defaultItem - 1] : NULL;

	if (!g_classicProgram && d->marksDefault)
		SetWindowDefaultButton(d->window, item && kindOf(item) == kButtonDialogItem ? item->control : NULL);
}

// The items the Dialog Manager draws (not the controls), into the dialog's port; only: one item, or -1 for all
// Whether the window is still there afterwards
static bool drawItems(Dialog* d, int only)
{
	CGrafPtr port = GetWindowPort(d->window);
	GrafPtr saved = NULL;

	if (!port)
		return true;
	GetPort(&saved);
	SetPort((GrafPtr) port);

	// What QuickDraw draws: pictures, color icons and user items, each clipped to its rectangle
	RgnHandle clip = NewRgn();

	GetClip(clip);
	for (int i = 0; i < d->count; i++)
	{
		DialogItem* item = &d->items[i];

		if ((only >= 0 && i != only) || isConcealed(item))
			continue;
		if (kindOf(item) == picItem)
		{
			Handle checked = item->image ? NULL : _HINewClassicResourceHandle('PICT', item->resourceID);
			Handle picture = item->image ? item->image : checked ? checked : (Handle) GetPicture(item->resourceID);

			ClipRect(&item->bounds);
			if (picture)
				DrawPicture((PicHandle) picture, &item->bounds);
			SetClip(clip);
			if (checked)
				DisposeHandle(checked);
		}
		else if (kindOf(item) == iconItem && (item->image || hasColorIcon(item->resourceID)))
		{
			CIconHandle icon = item->image ? (CIconHandle) item->image : GetCIcon(item->resourceID);

			if (item->image && GetHandleSize(item->image) == kIconSize)
				PlotIcon(&item->bounds, item->image);
			else if (icon)
			{
				PlotCIcon(&item->bounds, icon);
				if (!item->image)
					DisposeCIcon(icon);
			}
		}
		else if (kindOf(item) == userItem && item->proc)
		{
			InvokeUserItemUPP(refOf(d), (DialogItemIndex) (i + 1), item->proc);
			if (windowGone(d))
			{
				DisposeRgn(clip);
				if (saved != (GrafPtr) port)
					SetPort(saved);
				return false;
			}
		}
		else if (kindOf(item) == editText && d->te && d->teItem == i)
		{
			TEUpdate(&item->bounds, d->te);
			SetClip(clip);
		}
	}
	DisposeRgn(clip);

	// What Core Text and Core Graphics draw: text, frames and icons
	CGContextRef ctx = beginContext(port);

	if (ctx)
	{
		CTFontRef font = copyDialogFont(d->font);

		if (d->alertIcon >= 0)
			drawAlertIcon(ctx, d->alertIcon);
		for (int i = 0; i < d->count; i++)
		{
			DialogItem* item = &d->items[i];
			unsigned char text[256], shown[256];

			if ((only >= 0 && i != only) || isConcealed(item))
				continue;
			if (kindOf(item) == editText && d->te && d->teItem == i)
			{
				// the text is the record's: drawn above; the frame
				CGContextSetRGBStrokeColor(ctx, 0, 0, 0, 1);
				CGContextSetLineWidth(ctx, 1);
				CGContextStrokeRect(ctx, CGRectInset(cgRect(&item->bounds), -kEditInset + 0.5, -kEditInset + 0.5));
			}
			else if (item->string)
			{
				CTFontRef styled = copyAlertFont(item->textSize ? item->textSize : kTextSize, item->bold);

				CGContextSaveGState(ctx);
				CGContextSetRGBFillColor(ctx, 0, 0, 0, 1);
				CGContextClipToRect(ctx, cgRect(&item->bounds));
				if (styled)
				{
					layoutString(ctx, styled, item->string, &item->bounds);
					CFRelease(styled);
				}
				CGContextRestoreGState(ctx);
			}
			else if (isTextItem(item))
			{
				itemText(item, text);
				if (kindOf(item) == statText)
					substitute(text, shown);
				else
					memcpy(shown, text, text[0] + 1);
				CGContextSaveGState(ctx);
				CGContextClipToRect(ctx, cgRect(&item->bounds));
				CGPoint end = font ? drawWrapped(ctx, font, &item->bounds, shown) : CGPointMake(item->bounds.left, item->bounds.top);
				CGContextRestoreGState(ctx);
				if (kindOf(item) == editText)
				{
					CGContextSetRGBStrokeColor(ctx, 0, 0, 0, 1);
					CGContextSetLineWidth(ctx, 1);
					CGContextStrokeRect(ctx, CGRectInset(cgRect(&item->bounds), -kEditInset + 0.5, -kEditInset + 0.5));
					// The insertion point, at the end of the text
					if (d->focus == i)
					{
						CGFloat height = font ? CTFontGetAscent(font) + CTFontGetDescent(font) : kTextSize;

						CGContextFillRect(ctx, CGRectMake(end.x, end.y, 1, height));
					}
				}
			}
			else if (kindOf(item) == iconItem)
				drawIcon(ctx, item);
			else if (g_classicProgram && d->marksDefault && i + 1 == d->defaultItem && item->control &&
				kindOf(item) == kButtonDialogItem)
				drawDefaultOutline(ctx, d, item);
		}
		if (font)
			CFRelease(font);
		endContext(port, ctx);
	}
	SetPort(saved);
	return true;
}

// Draws an item again now: its area is erased, then drawn
static void redrawItem(Dialog* d, int index)
{
	DialogItem* item = &d->items[index];
	CGrafPtr port = GetWindowPort(d->window);
	GrafPtr saved = NULL;

	if (!port || !IsWindowVisible(d->window) || isConcealed(item))
		return;
	if (item->control)
	{
		Draw1Control(item->control);
		return;
	}

	Rect area = item->bounds;

	if (kindOf(item) == editText)
		InsetRect(&area, -kEditInset, -kEditInset);
	GetPort(&saved);
	SetPort((GrafPtr) port);
	EraseRect(&area);
	SetPort(saved);
	if (drawItems(d, index))
		QDFlushPortBuffer(port, NULL);
}

void DrawDialog(DialogRef theDialog)
{
	Dialog* d = dialogOf(theDialog);

	if (!d || !drawItems(d, -1))
		return;
	DrawControls(d->window);
	QDFlushPortBuffer(GetWindowPort(d->window), NULL);
}

// Draws the part of the dialog that the region covers: the items, user items and controls clipped to it. A user item procedure is called
// as DrawDialog() calls it, with the clip the region leaves.
void UpdateDialog(DialogRef theDialog, RgnHandle updateRgn)
{
	Dialog* d = dialogOf(theDialog);
	CGrafPtr port = d ? GetWindowPort(d->window) : NULL;

	if (!port || !updateRgn)
		return;

	GrafPtr saved = NULL;
	RgnHandle clip = NewRgn(), part = NewRgn();

	GetPort(&saved);
	SetPort((GrafPtr) port);
	GetClip(clip);
	SectRgn(clip, updateRgn, part);
	SetClip(part);
	if (drawItems(d, -1))
	{
		UpdateControls(d->window, updateRgn);
		SetClip(clip);
		QDFlushPortBuffer(port, NULL);
		SetPort(saved);
	}
	else if (saved != (GrafPtr) port)
		SetPort(saved);
	DisposeRgn(part);
	DisposeRgn(clip);
}

#pragma mark Events

// How deep the control of an item is in the embedding hierarchy of the window
static int embeddingDepth(const DialogItem* item)
{
	int depth = 0;

	for (ControlRef c = item->control ? item->control : item->data; c; c = HIViewGetSuperview(c))
		depth++;
	return depth;
}

// The item that contains the point (local coordinates), from 0, or -1: of the items on view there, the one whose control is embedded
// deepest, and of those the first. Where no control is embedded in another, that is the first item that contains the point, as the
// linear search of the item list finds it (Dialog Manager Reference, FindDialogItem).
DialogItemIndexZeroBased FindDialogItem(DialogRef theDialog, Point thePt)
{
	Dialog* d = dialogOf(theDialog);
	int found = -1, foundDepth = 0;

	for (int i = 0; d && i < d->count; i++)
	{
		const Rect* r = &d->items[i].bounds;

		if (!isConcealed(&d->items[i]) && thePt.h >= r->left && thePt.h < r->right && thePt.v >= r->top && thePt.v < r->bottom)
		{
			int depth = embeddingDepth(&d->items[i]);

			if (found < 0 || depth > foundDepth)
			{
				found = i;
				foundDepth = depth;
			}
		}
	}
	return (DialogItemIndexZeroBased) found;
}

static bool isEnabled(Dialog* d, DialogItemIndex itemNo)
{
	DialogItem* item = itemOf(d, itemNo);

	return item && !(item->type & itemDisable) && !isConcealed(item);
}

static void setFocus(Dialog* d, int index);

// The record of a dialog that was made with its focus on an edit text item is over the item, but not active yet; one that lists were
// put into afterwards may not be over it either
static void activateFocus(Dialog* d)
{
	if (d->focus < 0 || d->focus >= d->count || kindOf(&d->items[d->focus]) != editText)
		return;
	if (!d->te || d->teItem != d->focus)
	{
		int focus = d->focus;

		d->focus = -1;
		setFocus(d, focus);
	}
	else if (!(*d->te)->active)
		TEActivate(d->te);
}

static void setFocus(Dialog* d, int index)
{
	int old = d->focus;

	if (old == index)
		return;
	if (old >= 0 && d->te && d->teItem == old)
	{
		TEDeactivate(d->te);
		saveTE(d);
	}
	d->focus = index;
	syncRecordFields(d);
	if (index >= 0)
	{
		// the record was over no item yet
		bool first = old < 0 && d->teItem != index;

		loadTE(d, index);
		// QUIRK: when a dialog's first edit text item gets the focus by itself, its text is not selected and the insertion
		// point is before it, so that a typed character is added there. Only SelectDialogItemText() and a later move of the
		// focus select text. Not documented. Evidence: black-box observation on Mac OS X 10.14.4 i386 (tier 2) with
		// NewDialog, GetNewDialog and Alert. Test: tests/src/carbon_dialog_first_selection.c, tests/m68k-classic/dlgsel1
		if (first && d->te && d->teItem == index)
			TESetSelect(0, 0, d->te);
		if (d->te)
			TEActivate(d->te);
	}
	if (old >= 0)
		redrawItem(d, old);
	if (index >= 0)
		redrawItem(d, index);
}

// A click on an item that is not a control (local coordinates). Returns the item hit, or 0.
static DialogItemIndex clickItem(Dialog* d, Point local)
{
	int index = FindDialogItem(refOf(d), local);

	if (index < 0 || d->items[index].control)
		return 0;
	if (kindOf(&d->items[index]) == editText)
	{
		setFocus(d, index);
		if (d->te && d->teItem == index)
			TEClick(local, false, d->te);
	}
	return isEnabled(d, (DialogItemIndex) (index + 1)) ? (DialogItemIndex) (index + 1) : 0;
}

// A mouse-down in the content of the dialog (local coordinates): a control tracks the mouse and a part released in it is a hit (dialogHandler), any
// other item is clicked. Returns the item hit, or 0.
static DialogItemIndex mouseDownItem(Dialog* d, Point local, UInt32 modifiers)
{
	int index = FindDialogItem(refOf(d), local);
	DialogItemIndex hit = 0;

	if (index < 0)
		return 0;
	if (d->items[index].control)
	{
		d->hit = 0;
		ControlPartCode part = HandleControlClick(d->items[index].control, local, modifiers, NULL);

		hit = d->hit;
		d->hit = 0;
		if (d->adopted && !hit && part != kControlNoPart && isEnabled(d, (DialogItemIndex) (index + 1)))
			hit = (DialogItemIndex) (index + 1);
	}
	else
		hit = clickItem(d, local);
	return hit;
}

// A key typed in the dialog. Returns the item it hits, 0 for none, or -1 when the dialog does not take the key.
// Return and Enter (the default item), Escape and Command-period (the cancel item) only in a modal dialog.
static DialogItemIndex keyItem(Dialog* d, unsigned char ch, UInt32 modifiers, bool modal)
{
	if (modal)
	{
		if ((ch == '\r' || ch == 3) && d->defaultItem)
			return isEnabled(d, d->defaultItem) ? d->defaultItem : 0;
		if ((ch == 27 || (ch == '.' && (modifiers & cmdKey))) && d->cancelItem)
			return isEnabled(d, d->cancelItem) ? d->cancelItem : 0;
	}
	if (modifiers & cmdKey)
		return -1;

	// Tab gives the focus to the next edit text item
	if (ch == '\t')
	{
		for (int k = 1; k <= d->count; k++)
		{
			int i = (d->focus + k) % d->count;

			if (kindOf(&d->items[i]) == editText && !isConcealed(&d->items[i]))
			{
				setFocus(d, i);
				break;
			}
		}
		return 0;
	}
	activateFocus(d);
	if (d->focus < 0 || !d->te || d->teItem != d->focus)
		return -1;
	if (ch == 8 || ch == 127 || (ch >= 0x1C && ch <= 0x1F) || (ch >= 32 && ch != 127))
	{
		TEKey(ch, d->te);
		saveTE(d);
	}
	else
		return -1;
	return isEnabled(d, (DialogItemIndex) (d->focus + 1)) ? (DialogItemIndex) (d->focus + 1) : 0;
}

static Point localPoint(Dialog* d, Point global)
{
	Rect content;

	GetWindowBounds(d->window, kWindowContentRgn, &content);
	global.h -= content.left;
	global.v -= content.top;
	return global;
}

static bool containsGlobal(WindowRef window, Point global, WindowRegionCode region)
{
	Rect r;

	return GetWindowBounds(window, region, &r) == noErr && global.h >= r.left && global.h < r.right && global.v >= r.top && global.v < r.bottom;
}

// The handler of the dialog's window: what the Dialog Manager draws, item hits, and keys while ModalDialog() runs
static OSStatus dialogHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	Dialog* d = userData;
	UInt32 cls = GetEventClass(event), kind = GetEventKind(event);

	if (cls == kEventClassWindow && kind == kEventWindowDrawContent)
	{
		// The controls are drawn by the window's standard handling, after this
		drawItems(d, -1);
		return eventNotHandledErr;
	}
	if (cls == kEventClassControl && kind == kEventControlHit)
	{
		ControlRef control = NULL;
		ControlPartCode part = kControlNoPart;

		GetEventParameter(event, kEventParamDirectObject, typeControlRef, NULL, sizeof(control), NULL, &control);
		GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL, sizeof(part), NULL, &part);
		for (int i = 0; i < d->count; i++)
		{
			if (d->items[i].control == control && part != kControlNoPart && isEnabled(d, (DialogItemIndex) (i + 1)))
				d->hit = (DialogItemIndex) (i + 1);
		}
		return eventNotHandledErr;
	}
	if (!d->modal)
		return eventNotHandledErr;
	if (cls == kEventClassWindow && kind == kEventWindowClickContentRgn)
	{
		Point global;

		if (GetEventParameter(event, kEventParamMouseLocation, typeQDPoint, NULL, sizeof(global), NULL, &global) == noErr)
		{
			DialogItemIndex hit = clickItem(d, localPoint(d, global));

			if (hit)
				d->hit = hit;
		}
		return eventNotHandledErr;
	}
	if (cls == kEventClassKeyboard && (kind == kEventRawKeyDown || kind == kEventRawKeyRepeat))
	{
		char ch = 0;
		UInt32 modifiers = 0;

		GetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, NULL, sizeof(ch), NULL, &ch);
		GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);

		DialogItemIndex hit = keyItem(d, (unsigned char) ch, modifiers, true);

		if (hit < 0)
			return eventNotHandledErr;
		if (hit)
			d->hit = hit;
		return noErr;
	}
	return eventNotHandledErr;
}

// A window that is shown is asked to paint, one that is invalidated while it is shown to update: both are an update event
static bool isUpdateKind(UInt32 kind)
{
	return kind == kEventWindowUpdate || kind == kEventWindowPaint;
}

// The window whose update the event is, or NULL for another event
static WindowRef windowToUpdate(EventRef event)
{
	WindowRef window = NULL;

	if (!event || GetEventClass(event) != kEventClassWindow || !isUpdateKind(GetEventKind(event)))
		return NULL;
	GetEventParameter(event, kEventParamDirectObject, typeWindowRef, NULL, sizeof(window), NULL, &window);
	return window;
}

// Whether the program updates the window: not one that its standard handler or its views draw, nor one that the Window Manager draws
// the picture of (SetWindowPic)
static bool programUpdates(WindowRef window)
{
	return _HIWindowUpdatesThroughEventManager(window) && !_HIWindowHasPicture(window);
}

// The classic event of a Carbon event, for a modal filter procedure
static bool eventRecordOf(EventRef event, EventRecord* r)
{
	UInt32 cls = GetEventClass(event), kind = GetEventKind(event), modifiers = 0;

	memset(r, 0, sizeof(*r));
	r->when = TickCount();
	GetGlobalMouse(&r->where);
	GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);
	r->modifiers = (EventModifiers) modifiers;
	if (cls == kEventClassMouse && (kind == kEventMouseDown || kind == kEventMouseUp))
	{
		r->what = kind == kEventMouseDown ? mouseDown : mouseUp;
		GetEventParameter(event, kEventParamMouseLocation, typeQDPoint, NULL, sizeof(r->where), NULL, &r->where);
		return true;
	}
	if (cls == kEventClassKeyboard && (kind == kEventRawKeyDown || kind == kEventRawKeyRepeat))
	{
		char ch = 0;
		UInt32 code = 0;

		GetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, NULL, sizeof(ch), NULL, &ch);
		GetEventParameter(event, kEventParamKeyCode, typeUInt32, NULL, sizeof(code), NULL, &code);
		r->what = kind == kEventRawKeyDown ? keyDown : autoKey;
		r->message = (unsigned char) ch | (code & 0xFF) << 8;
		return true;
	}
	if (cls == kEventClassWindow && (isUpdateKind(kind) || kind == kEventWindowActivated || kind == kEventWindowDeactivated))
	{
		WindowRef window = NULL;

		GetEventParameter(event, kEventParamDirectObject, typeWindowRef, NULL, sizeof(window), NULL, &window);
		r->what = isUpdateKind(kind) ? updateEvt : activateEvt;
		r->message = (unsigned long) window;
		if (kind == kEventWindowActivated)
			r->modifiers |= activeFlag;
		return true;
	}
	return false;
}

// Runs the dialog until an enabled item is hit; the filter procedure sees each event first, and null events. The updates of the
// program's other windows are events for it too (Macintosh Toolbox Essentials, Dialog Manager, "Writing an Event Filter Function for
// Alert and Modal Dialog Boxes": the function updates the windows behind the dialog). The handlers of such a window come before the
// filter procedure, and the Dialog Manager leaves a window that neither of them updated as it is (observed on Mac OS X 10.14.4 i386).
static DialogItemIndex modalLoop(Dialog* d, ModalFilterUPP filter)
{
	DialogItemIndex hit = 0;
	WindowRef window = d->window;

	d->hit = 0;
	d->timeoutStart = TickCount();
	d->modal++;
	activateFocus(d);
	while (!hit)
	{
		EventRef event = NULL;
#ifndef __LP64__
		OSStatus status = _HIClassicReceiveModalEvent(kEventDurationSecond / 10, &event);
#else
		OSStatus status = ReceiveNextEvent(0, NULL, kEventDurationSecond / 10, true, &event);
#endif
		EventRecord record;
		WindowRef updated = windowToUpdate(event);
		bool behind = updated && updated != window && programUpdates(updated);

		if (status == eventLoopQuitErr)
			break;
		if (status != noErr && status != eventLoopTimedOutErr)
			break;
		if (d->te && d->teItem >= 0)
			TEIdle(d->te);
		if (d->timeoutSeconds && !hit && TickCount() - d->timeoutStart >= d->timeoutSeconds * 60)
			hit = d->timeoutButton;
		if (behind && _HIWindowOfferUpdate(updated, event) != eventNotHandledErr)
		{
			ReleaseEvent(event);
			event = NULL;
			behind = false;
		}
		if (filter)
		{
			// (a window that the program does not update is no business of the filter procedure)
			bool classic = event && (!updated || updated == window || behind) && eventRecordOf(event, &record);

			if (!classic)
			{
				memset(&record, 0, sizeof(record));
				record.what = nullEvent;
				record.when = TickCount();
				GetGlobalMouse(&record.where);
			}
			if (!event || classic)
			{
				DialogItemIndex filtered = 0;

				if ((*_MixedModeCallableProc(filter))(refOf(d), &record, &filtered))
				{
					hit = filtered;
					if (event)
					{
						if (updated)
							_HIWindowUpdateReported(updated);
						ReleaseEvent(event);
					}
					break;
				}
			}
		}
		if (hit)
		{
			if (event)
				ReleaseEvent(event);
			break;
		}
		if (behind)
		{
			_HIWindowHoldUpdate(updated);
			ReleaseEvent(event);
		}
		else if (event)
		{
			// The other windows do not take clicks while the dialog is modal
			bool outside = false;

			if (GetEventClass(event) == kEventClassMouse && GetEventKind(event) == kEventMouseDown)
			{
				Point global;

				if (GetEventParameter(event, kEventParamMouseLocation, typeQDPoint, NULL, sizeof(global), NULL, &global) == noErr)
					outside = !containsGlobal(window, global, kWindowStructureRgn);
			}
			if (!outside)
			{
				OSStatus handled = SendEventToEventTarget(event, GetEventDispatcherTarget());

				// On the classic screen the events of the mouse do not become window events (the windows are the program's own, not the window
				// system's): a mouse-down in the dialog that nothing took is an item click, as DialogSelect makes of it
				if (handled == eventNotHandledErr && GetEventClass(event) == kEventClassMouse && GetEventKind(event) == kEventMouseDown)
				{
					Point global;
					UInt32 modifiers = 0;

					GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);
					if (GetEventParameter(event, kEventParamMouseLocation, typeQDPoint, NULL, sizeof(global), NULL, &global) == noErr
						&& containsGlobal(window, global, kWindowContentRgn))
					{
						DialogItemIndex clicked = mouseDownItem(d, localPoint(d, global), modifiers);

						if (clicked)
							d->hit = clicked;
					}
				}
			}
			ReleaseEvent(event);
		}
		// The dialog may have been disposed of by a handler or the filter procedure
		if (dialogOf((DialogRef) window) != d)
			return hit;
		if (d->hit)
			hit = d->hit;
	}
	d->modal--;
	d->hit = 0;
	return hit;
}

static DialogItemIndex runModal(Dialog* d, ModalFilterUPP filter)
{
	static int depth;

	depth++;

	DialogItemIndex hit = modalLoop(d, filter);

	// What is left to update in the windows behind the dialog is the program's again
	if (--depth == 0)
		_HIWindowsPostHeldUpdates();
	return hit;
}

// The edit record of the dialog, made with the dialog, names the dialog's port as the program does (TextEdit.c)
void _HIDialogsProgramAddressChanged(WindowRef window)
{
	Dialog* d = dialogOf((DialogRef) window);

	if (d && d->te && *d->te)
		(*d->te)->inPort = _HIAddressForProgram(GetWindowPort(window));
}

void ModalDialog(ModalFilterUPP modalFilter, DialogItemIndex* itemHit)
{
	Dialog* d = dialogOf((DialogRef) FrontWindow());

	// The front dialog; else the newest visible one
	for (Dialog* p = g_dialogs; p && !d; p = p->next)
	{
		if (IsWindowVisible(p->window))
			d = p;
	}
	if (itemHit)
		*itemHit = 0;
	if (!d)
		return;

	DialogItemIndex hit = runModal(d, modalFilter);

	if (itemHit)
		*itemHit = hit;
}

static Dialog* dialogAt(Point global)
{
	// The frontmost visible window that contains the point
	for (WindowRef w = FrontWindow(); w; w = GetNextWindow(w))
	{
		if (IsWindowVisible(w) && containsGlobal(w, global, kWindowStructureRgn))
			return containsGlobal(w, global, kWindowContentRgn) ? dialogOf((DialogRef) w) : NULL;
	}
	return NULL;
}

// Events belong to a dialog by the window's kind (Inside Macintosh volume I, Dialog Manager, IsDialogEvent): a window that a program
// made a dialog record of itself and gave another kind keeps its events
static Dialog* ofDialogKind(Dialog* d)
{
	return d && d->adopted && GetWindowKind(d->window) != kDialogWindowKind ? NULL : d;
}

// QUIRK: DialogSelect() works on a record that the program made whatever the windowKind of its window, as long as that is not
// negative. Documented (Macintosh Toolbox Essentials, "Dialog Manager"): IsDialogEvent() looks at windowKind to tell whether the
// active window is a dialog (p. 6-138); DialogSelect(), which a program may call without IsDialogEvent() (pp. 6-89 to 6-92),
// states no condition (p. 6-139). Inferred (tier: inference, not observed on a Mac): programs that keep a kind of their own in
// windowKind and call DialogSelect() for such a window expect it to work. Open doubt: Technical Note 5 says that with the kind
// of a desk accessory (negative) restored "the Dialog Manager will ignore" the event, which may mean more than IsDialogEvent();
// negative kinds therefore stay ignored. System 7 and later interfaces. Test: tests/m68k-classic/dlgrec1.
static Dialog* ofSelectableKind(Dialog* d)
{
	return d && d->adopted && GetWindowKind(d->window) < 0 ? NULL : d;
}

static Dialog* dialogOfEvent(const EventRecord* e, Dialog* (*ofKind)(Dialog*))
{
	switch (e->what)
	{
		case mouseDown:
			return ofKind(dialogAt(e->where));
		case updateEvt:
		case activateEvt:
			return ofKind(dialogOf((DialogRef) e->message));
		case keyDown:
		case autoKey:
		case nullEvent:
			return ofKind(dialogOf((DialogRef) FrontWindow()));
	}
	return NULL;
}

Boolean IsDialogEvent(const EventRecord* theEvent)
{
	return theEvent && dialogOfEvent(theEvent, ofDialogKind) != NULL;
}

Boolean DialogSelect(const EventRecord* theEvent, DialogRef* theDialog, DialogItemIndex* itemHit)
{
	Dialog* d = theEvent ? dialogOfEvent(theEvent, ofSelectableKind) : NULL;

	if (!d)
		return false;
	if (theDialog)
		*theDialog = refOf(d);

	DialogItemIndex hit = 0;

	switch (theEvent->what)
	{
		case updateEvt:
			BeginUpdate(d->window);
			DrawDialog(refOf(d));
			if (!windowGone(d))
				EndUpdate(d->window);
			return false;
		case mouseDown:
		{
			hit = mouseDownItem(d, localPoint(d, theEvent->where), theEvent->modifiers);
			break;
		}
		case keyDown:
		case autoKey:
			hit = keyItem(d, (unsigned char) (theEvent->message & charCodeMask), theEvent->modifiers, false);
			if (hit < 0)
				hit = 0;
			break;
		case nullEvent:
			if (d->te && d->teItem >= 0)
				TEIdle(d->te);
			return false;
		default:
			return false;
	}
	if (itemHit && hit)
		*itemHit = hit;
	return hit != 0;
}

#pragma mark Making dialogs

static void disposeItemData(DialogItem* item)
{
	if (item->text)
		_RecordDisposeMMHandle(item->text);
}

// The picture or icon the program inserted stays its own, unless it asks for it to be disposed of with the item
static void disposeItemImage(DialogItem* item)
{
	if (!item->image)
		return;
	if (HomeResFile(item->image) >= 0)
		ReleaseResource(item->image);
	else if (kindOf(item) == iconItem && GetHandleSize(item->image) != kIconSize)
		DisposeCIcon((CIconHandle) item->image);
	else
		DisposeHandle(item->image);
}

static void disposeItems(Dialog* d)
{
	for (int i = 0; i < d->count; i++)
	{
		disposeItemData(&d->items[i]);
		if (d->items[i].string)
			CFRelease(d->items[i].string);
	}
	free(d->items);
	d->items = NULL;
	d->count = 0;
	if (d->te)
		TEDispose(d->te);
	d->te = NULL;
	if (d->ownedItems)
		_RecordDisposeMMHandle(d->ownedItems);
	d->ownedItems = NULL;
}

static void discard(Dialog* d)
{
	if (d->handler)
		RemoveEventHandler(d->handler);
	if (d->sheetHandler)
		RemoveEventHandler(d->sheetHandler);
	if (d->sheetTimer)
		RemoveEventLoopTimer(d->sheetTimer);
	if (d->window && IsValidWindowPtr(d->window))
		DisposeWindow(d->window);
	disposeItems(d);
	free(d);
}

// The byte order of a list of items: a 'DITL' resource is big-endian, the list of items a program makes in memory
// is in the byte order of the processor, and one a program got from the Resource Manager (which does not byte swap
// the data of resources) is big-endian. The size of a list says how many items it has, so the order that does not
// give a list of the size it is has no sense, and the rectangles of the items must have coordinates that are
// plausible.
static unsigned rd16(const unsigned char* p, bool big)
{
	return big ? (unsigned) p[0] << 8 | p[1] : (unsigned) p[1] << 8 | p[0];
}

static int ditlScore(const unsigned char* raw, Size size, bool big)
{
	if (size < 2)
		return -1;

	int count = (SInt16) rd16(raw, big) + 1, plausible = 0;
	Size p = 2;

	if (count < 1 || count > 1024)
		return -1;
	for (int i = 0; i < count; i++)
	{
		if (size - p < 14)
			return -1;

		unsigned n = raw[p + 13];
		bool ok = true;

		if (n > (unsigned) (size - p - 14))
			return -1;
		for (int k = 0; k < 4; k++)
		{
			SInt16 v = (SInt16) rd16(raw + p + 4 + 2 * k, big);

			ok = ok && v > -4096 && v < 24576;
		}
		plausible += ok;
		p += 14 + n;
		if (p & 1)
			p++;
	}
	return plausible;
}

static bool ditlIsBigEndian(const unsigned char* raw, Size size)
{
	// QUIRK: a list of items in memory is accepted in either byte order, the one of the processor first. On macOS
	// the Resource Manager turns the data of a 'DITL' resource into the byte order of the processor, so a program
	// only ever passes that; here the data of a resource is as it is in the file. Evidence: black-box observation on
	// Mojave 10.14.4 i386 (tier 2: NewDialog() read the items of a little-endian list, and the count of a big-endian
	// one as 513). Test: test_ditl_byte_order in tests/src/classic_dialog_manager.c
	int little = ditlScore(raw, size, false), big = ditlScore(raw, size, true);

#if defined(__BIG_ENDIAN__)
	return big >= 0 && big >= little;
#else
	return big >= 0 && big > little;
#endif
}

// The item list that the dialog's record names (items) is the program's to read: each item has the handle of its control or text, or the
// procedure of a user item, in the four bytes before its rectangle, and its rectangle and type as they are now (Macintosh Toolbox
// Essentials, Dialog Manager, "The Item List Resource" and "The Dialog Record"). A list that is shorter than the dialog's (AppendDITL)
// has the items that it was made with. GUESS: IL1
static void syncItemList(Dialog* d)
{
	if (!g_classicProgram || !d->ownedItems || !*d->ownedItems)
		return;

	unsigned char* list = (unsigned char*) *d->ownedItems;
	Size size = _RecordGetMMHandleSize(d->ownedItems), at = 2;

	for (int i = 0; i < d->count && size - at >= 14; i++)
	{
		const DialogItem* it = &d->items[i];
		UInt32 handle = (UInt32) handleOf(it);
		UInt16 field[6] = { handle >> 16, handle & 0xFFFF, it->bounds.top, it->bounds.left, it->bounds.bottom, it->bounds.right };

		for (int k = 0; k < 6; k++)
		{
			list[at + 2 * k] = field[k] >> 8;
			list[at + 2 * k + 1] = field[k] & 0xFF;
		}
		list[at + 12] = it->type;
		at += 14 + ((list[at + 13] + 1) & ~1);
	}
}

// Reads the items of a list of items (a 'DITL' resource) and appends them to the dialog, moved by (dh, dv), making
// the controls of the control items
static OSStatus addItems(Dialog* d, const unsigned char* raw, Size size, bool big, int dh, int dv)
{
	if (size < 2)
		return paramErr;

	int count = (SInt16) rd16(raw, big) + 1;
	Size p = 2;

	// the count of a 'DITL' is the number of items minus one: the two bytes 0xFFFF are a list with no items
	if (count < 0 || count > 1024 || d->count + count > 4096)
		return paramErr;
	if (count == 0)
		return noErr;

	DialogItem* grown = realloc(d->items, (d->count + count) * sizeof(DialogItem));

	if (!grown)
		return memFullErr;
	d->items = grown;
	for (int i = 0; i < count; i++)
	{
		DialogItem* item = &d->items[d->count];

		if (size - p < 14)
			return paramErr;

		unsigned n = raw[p + 13];
		const unsigned char* data = raw + p + 14;

		if (n > (unsigned) (size - p - 14))
			return paramErr;
		memset(item, 0, sizeof(*item));
		item->bounds = (Rect) { (SInt16) rd16(raw + p + 4, big) + dv, (SInt16) rd16(raw + p + 6, big) + dh,
			(SInt16) rd16(raw + p + 8, big) + dv, (SInt16) rd16(raw + p + 10, big) + dh };
		item->type = raw[p + 12];
		if ((kindOf(item) == picItem || kindOf(item) == iconItem || kindOf(item) == kResourceControlDialogItem) && n >= 2)
			item->resourceID = (SInt16) rd16(data, big);

		CFStringRef title = NULL;
		OSStatus status = noErr;

		switch (kindOf(item))
		{
			case kButtonDialogItem:
			case kCheckBoxDialogItem:
			case kRadioButtonDialogItem:
				title = CFStringCreateWithBytes(NULL, data, n, kCFStringEncodingMacRoman, false);
				if (kindOf(item) == kButtonDialogItem)
					status = CreatePushButtonControl(d->window, &item->bounds, title, &item->control);
				else if (kindOf(item) == kCheckBoxDialogItem)
					status = CreateCheckBoxControl(d->window, &item->bounds, title, 0, false, &item->control);
				else
					status = CreateRadioButtonControl(d->window, &item->bounds, title, 0, false, &item->control);
				if (title)
					CFRelease(title);
				break;
			case kResourceControlDialogItem:
				item->control = GetNewControl(item->resourceID, d->window);
				if (!item->control)
					status = resNotFound;
				else
					SetControlBounds(item->control, &item->bounds);
				break;
			case statText:
			case editText:
				item->text = _RecordNewMMHandle(n);   // a program reads and resizes it (GetDialogItem)
				if (!item->text)
					return memFullErr;
				memcpy(*item->text, data, n);
				if (kindOf(item) == statText)
					status = CreateStaticTextControl(d->window, &item->bounds, NULL, NULL, &item->data);
				else
					status = CreateEditTextControl(d->window, &item->bounds, NULL, false, false, NULL, &item->data);
				if (status == noErr)
					_HIControlSetTextOwner(item->data, &kItemTextOwner, d);
				break;
			case picItem:
				status = CreatePictureControl(d->window, &item->bounds, &(ControlButtonContentInfo) { kControlContentPictRes, { item->resourceID } }, true, &item->data);
				break;
			case iconItem:
			{
				// a 'cicn' resource of the item's ID is drawn instead of the 'ICON' of that ID (Macintosh Toolbox Essentials, Dialog Manager,
				// icon items)
				ControlContentType kind = hasColorIcon(item->resourceID) ? kControlContentCIconRes : kControlContentICONRes;

				status = CreateIconControl(d->window, &item->bounds, &(ControlButtonContentInfo) { kind, { item->resourceID } }, true, &item->data);
				break;
			}
			case userItem:
				status = CreateUserPaneControl(d->window, &item->bounds, 0, &item->data);
				break;
		}
		if (status == noErr && item->data)
			status = HIViewSetDrawingEnabled(item->data, false);   // the Dialog Manager draws the item
		if (status != noErr)
			return status;
		d->count++;
		p += 14 + n;
		if (p & 1)
			p++;
	}
	return noErr;
}

static OSStatus makeItems(Dialog* d, const unsigned char* raw, Size size)
{
	return addItems(d, raw, size, true, 0, 0);
}

static OSStatus windowClassOf(SInt16 procID, bool closeBox, WindowClass* cls, WindowAttributes* attributes)
{
	*attributes = closeBox ? kWindowCloseBoxAttribute : 0;
	switch (procID)
	{
		case 0: // documentProc
		case 8: // zoomDocProc
			*cls = kDocumentWindowClass;
			*attributes |= kWindowResizableAttribute | kWindowCollapseBoxAttribute | (procID == 8 ? kWindowFullZoomAttribute : 0);
			return noErr;
		case 4: // noGrowDocProc
		case 12: // zoomNoGrow
			*cls = kDocumentWindowClass;
			*attributes |= kWindowCollapseBoxAttribute | (procID == 12 ? kWindowFullZoomAttribute : 0);
			return noErr;
		case 1: // dBoxProc
			*cls = kModalWindowClass;
			*attributes = 0;
			return noErr;
		case 2: // plainDBox
		case 3: // altDBoxProc
			*cls = kPlainWindowClass;
			*attributes = 0;
			return noErr;
		case 5: // movableDBoxProc
			*cls = kMovableModalWindowClass;
			*attributes = 0;
			return noErr;
	}
	// The other window definitions (floating windows, the Appearance ones) are the Window Manager's: a dialog is made
	// with the window definition ID that NewWindow() takes
	WindowAttributes windowAttributes;

	if (_HIWindowClassOfProcID(procID, cls, &windowAttributes))
	{
		*attributes |= windowAttributes;
		return noErr;
	}
	return paramErr;
}

// The position word that ends a 'DLOG' or 'ALRT' resource
static void positionWindow(WindowRef window, WindowRef parent, UInt16 position)
{
	_HIWindowPositionByWord(window, parent, position);
}

// A dialog with the items of a list: in memory, or from a 'DITL' resource (itemsID)
static Dialog* makeDialogOfItems(const Rect* bounds, WindowClass cls, WindowAttributes attributes, const unsigned char* title,
	const unsigned char* items, Size size, int big, UInt16 position, bool visible, WindowRef behind, SRefCon refCon, SInt16 procID)
{
	WindowRef parent = FrontNonFloatingWindow();
	Dialog* d = items ? calloc(1, sizeof(Dialog)) : NULL;
	ControlRef root = NULL;

	if (!d)
		return NULL;
	d->focus = -1;
	d->defaultItem = ok;
	d->font = g_dialogFont;
	d->alertIcon = -1;
	d->eventMask = everyEvent;
	if (CreateNewWindow(cls, attributes, bounds, &d->window) != noErr || !d->window ||
		CreateRootControl(d->window, &root) != noErr || addItems(d, items, size, big < 0 ? ditlIsBigEndian(items, size) : big, 0, 0) != noErr)
	{
		discard(d);
		return NULL;
	}
#ifndef __LP64__
	// The font of SetDialogFont is the font of the dialog's graphics port, so it is also that of what the program draws in the dialog
	// (Inside Macintosh volume I, Dialog Manager, SetDAFont)
	GrafPtr saved;
	GetPort(&saved);
	SetPortWindowPort(d->window);
	TextFont(d->font);
	SetPort(saved);
	// Like the windows of NewWindow, the program gets the events of a dialog (WaitNextEvent) and passes them on to
	// DialogSelect; a modal dialog is run by ModalDialog, which takes them itself
	_HIWindowSetClassic(d->window);
	// windowKind of the window of a dialog (Macintosh Toolbox Essentials, "The Window Record")
	SetWindowKind(d->window, kDialogWindowKind);
#endif
	if (title && title[0])
	{
		CFStringRef string = CFStringCreateWithPascalString(NULL, title, kCFStringEncodingMacRoman);

		if (string)
		{
			SetWindowTitleWithCFString(d->window, string);
			CFRelease(string);
		}
	}
	SetWRefCon(d->window, refCon);
	// A window definition function of the classic environment is the window's own, as NewWindow() gives it
	if (procID >= 0)
		_HIWindowUseClassicDefinition(d->window, procID);

	// The first edit text item has the focus
	for (int i = 0; i < d->count && d->focus < 0; i++)
	{
		if (kindOf(&d->items[i]) == editText)
			d->focus = i;
	}
	ensureTE(d);
	// The record is over that item from the start: a program may put text into textH before the dialog is run (Inside Macintosh:
	// Macintosh Toolbox Essentials, Dialog Manager, "The Dialog Record"). The insertion point is before the text, see setFocus().
	if (d->focus >= 0 && d->te)
	{
		loadTE(d, d->focus);
		TESetSelect(0, 0, d->te);
	}
	syncRecordFields(d);

	static const EventTypeSpec kEvents[] = {
		{ kEventClassWindow, kEventWindowDrawContent }, { kEventClassWindow, kEventWindowClickContentRgn },
		{ kEventClassControl, kEventControlHit }, { kEventClassKeyboard, kEventRawKeyDown }, { kEventClassKeyboard, kEventRawKeyRepeat },
	};

	if (InstallEventHandler(GetWindowEventTarget(d->window), NewEventHandlerUPP(dialogHandler), sizeof(kEvents) / sizeof(kEvents[0]), kEvents, d, &d->handler) != noErr)
	{
		discard(d);
		return NULL;
	}
	positionWindow(d->window, parent, position);
	if (behind != (WindowRef) -1)
		SendBehind(d->window, behind);
	d->next = g_dialogs;
	g_dialogs = d;
	if (visible)
	{
		ShowWindow(d->window);
		if (behind == (WindowRef) -1)
			SelectWindow(d->window);
	}
	return d;
}

static Dialog* makeDialog(const Rect* bounds, WindowClass cls, WindowAttributes attributes, const unsigned char* title, SInt16 itemsID,
	UInt16 position, bool visible, WindowRef behind, SRefCon refCon, SInt16 procID)
{
	Size size = 0;
	unsigned char* items = copyResource('DITL', itemsID, &size);
	Dialog* d = items ? makeDialogOfItems(bounds, cls, attributes, title, items, size, 1, position, visible, behind, refCon, procID) : NULL;

	// The dialog's record names a copy of the item list (Macintosh Toolbox Essentials, Dialog Manager, GetNewDialog)
	if (d && g_classicProgram && (d->ownedItems = _RecordNewMMHandle(size)) != NULL)
	{
		memcpy(*d->ownedItems, items, size);
		syncItemList(d);
		syncRecordFields(d);
	}
	free(items);
	return d;
}

// A dialog from a 'DLOG' resource: bounds, procID, visibility, close box, reference constant, items, title and
// position (Macintosh Toolbox Essentials, 6-153). dStorage is not used on Mac OS X.
DialogRef GetNewDialog(SInt16 dialogID, void* dStorage, WindowRef behind)
{
	Size size = 0;
	unsigned char* raw = copyResource('DLOG', dialogID, &size);
	Dialog* d = NULL;

	if (raw && size >= 21 && raw[20] <= size - 21)
	{
		Rect bounds = rectAt(raw);
		WindowClass cls;
		WindowAttributes attributes;
		Size tail = 21 + raw[20];
		UInt16 position = 0;

		if (tail & 1)
			tail++;
		if (tail + 2 <= size)
			position = (UInt16) be16(raw + tail);
		if (bounds.bottom > bounds.top && bounds.right > bounds.left && windowClassOf((SInt16) be16(raw + 8), raw[12] != 0, &cls, &attributes) == noErr)
		{
			SRefCon refCon = (SRefCon) (uintptr_t) ((UInt32) be16(raw + 14) << 16 | be16(raw + 16));

			d = makeDialog(&bounds, cls, attributes, raw + 20, (SInt16) be16(raw + 18), position, raw[10] != 0, behind, refCon, (SInt16) be16(raw + 8));
			// The dialog color table of the same ID, when there is one, gives the colors of the dialog's window (Macintosh
			// Toolbox Essentials, Dialog Manager, "Including Color in Your Alert and Dialog Boxes")
			if (d)
				_HIWindowApplyColorTable(d->window, 'dctb', dialogID);
		}
	}
	free(raw);
	return d ? refOf(d) : NULL;
}

// keepItems: CloseDialog leaves the item list the program gave NewDialog to the program (Macintosh Toolbox
// Essentials, CloseDialog: it "does not dispose of the dialog resource or the item list resource")
static void disposeDialog(DialogRef theDialog, bool keepItems)
{
	for (Dialog** slot = &g_dialogs; *slot; slot = &(*slot)->next)
	{
		if ((DialogRef) (*slot)->window == theDialog)
		{
			Dialog* d = *slot;

			*slot = d->next;
			if (keepItems)
				d->ownedItems = NULL;
			discard(d);
			return;
		}
	}
}

void DisposeDialog(DialogRef theDialog)
{
	disposeDialog(theDialog, false);
}

// The program's own storage (dStorage) is not used here, so what CloseDialog leaves to the program is the item list
void CloseDialog(DialogRef theDialog)
{
	disposeDialog(theDialog, true);
}

WindowRef GetDialogWindow(DialogRef dialog)
{
	Dialog* d = dialogOf(dialog);

	return d ? d->window : NULL;
}

CGrafPtr GetDialogPort(DialogRef dialog)
{
	Dialog* d = dialogOf(dialog);

	return d ? GetWindowPort(d->window) : NULL;
}

DialogRef GetDialogFromWindow(WindowRef window)
{
	return dialogOf((DialogRef) window) ? (DialogRef) window : NULL;
}

Boolean IsTSMTEDialog(DialogRef dialog)
{
	// GUESS: the TSMTE record identifies the dialog before its text service document is active.
	return GetTSMTEDialogTSMTERecHandle(dialog) != NULL;
}

TSMDocumentID GetTSMTEDialogDocumentID(DialogRef dialog)
{
	const Dialog* d = dialogOf(dialog);

	return d ? d->tsmDocument : NULL;
}

TSMTERecHandle GetTSMTEDialogTSMTERecHandle(DialogRef dialog)
{
	const Dialog* d = dialogOf(dialog);

	return d ? d->tsmteRecord : NULL;
}

void SetTSMTEDialogDocumentID(DialogRef dialog, TSMDocumentID documentID)
{
	Dialog* d = dialogOf(dialog);

	if (d)
		d->tsmDocument = documentID;
}

void SetTSMTEDialogTSMTERecHandle(DialogRef dialog, TSMTERecHandle tsmteRecHandle)
{
	Dialog* d = dialogOf(dialog);

	if (d)
		d->tsmteRecord = tsmteRecHandle;
}

#pragma mark Items

uint8_t _HIDialogsAdopt(void* darlingWindow, const struct _HIAdoptedItem* items, int count, void* textH, int16_t editField, int16_t aDefItem)
{
	WindowRef window = darlingWindow;
	Dialog* d = dialogOf((DialogRef) window);

	if (!window || count < 0 || (d && !d->adopted))
		return false;

	// a control item is a control of this window: nothing else is taken for one
	for (int i = 0; i < count; i++)
	{
		int kind = items[i].type & ~itemDisable;

		// ctrlItem plus btnCtrl, chkCtrl, radCtrl or resCtrl (4 to 7)
		if (kind >= kButtonDialogItem && kind <= kButtonDialogItem + 3 && items[i].handle && !_HIControlIsInWindow(items[i].handle, window))
			return false;
	}

	DialogItem* list = calloc(count ? count : 1, sizeof(DialogItem));
	struct OldItems* old = d && d->holds > 0 ? malloc(sizeof(*old)) : NULL;

	if (!list || (d && d->holds > 0 && !old))
	{
		free(list);
		free(old);
		return false;
	}
	if (!d)
	{
		d = calloc(1, sizeof(Dialog));
		if (!d)
		{
			free(list);
			return false;
		}
		d->window = window;
		d->adopted = true;
		d->font = g_dialogFont;
		d->alertIcon = -1;
		d->eventMask = everyEvent;
		d->next = g_dialogs;
		g_dialogs = d;
	}
	for (int i = 0; i < count; i++)
	{
		DialogItem* item = &list[i];

		item->type = items[i].type;
		item->bounds = (Rect) { items[i].top, items[i].left, items[i].bottom, items[i].right };
		item->resourceID = items[i].resourceID;
		item->proc = (UserItemUPP) items[i].proc;
		if (isTextItem(item))
			item->text = items[i].handle;
		else
			item->control = (ControlRef) items[i].handle;
	}
	d->programTE = (TEHandle) textH;
	// Inside a call that is under way (a user item procedure that asks about its own dialog) the list it reads stays until the
	// outermost call is done, and the focus is the one that call has
	bool nested = old != NULL;

	if (old)
	{
		old->items = d->items;
		old->next = d->oldItems;
		d->oldItems = old;
	}
	else
		free(d->items);
	d->items = list;
	d->count = (DialogItemIndex) count;
	d->defaultItem = aDefItem;
	if (!nested || d->te != (TEHandle) textH)
	{
		d->te = (TEHandle) textH;
		// the record is over the edit text item that editField names, when it names one
		d->teItem = textH && editField >= 0 && editField < count && kindOf(&list[editField]) == editText ? editField : -1;
		d->focus = (DialogItemIndexZeroBased) d->teItem;
	}
	if (d->teItem >= count)
		d->teItem = -1;
	if (d->focus >= count)
		d->focus = -1;
	d->holds++;
	return true;
}

void _HIDialogsRelease(void* window, int16_t* editField)
{
	for (Dialog** slot = &g_dialogs; *slot; slot = &(*slot)->next)
	{
		Dialog* d = *slot;

		if ((void*) d->window == window && d->adopted)
		{
			if (editField)
				*editField = (int16_t) d->focus;
			if (--d->holds == 0)
			{
				*slot = d->next;
				if (d->te && d->te != d->programTE)
					TEDispose(d->te);
				while (d->oldItems)
				{
					struct OldItems* old = d->oldItems;

					d->oldItems = old->next;
					free(old->items);
					free(old);
				}
				free(d->items);
				free(d);
			}
			return;
		}
	}
}

void GetDialogItem(DialogRef theDialog, DialogItemIndex itemNo, DialogItemType* itemType, Handle* item, Rect* box)
{
	DialogItem* it = itemOf(dialogOf(theDialog), itemNo);

	if (itemType)
		*itemType = it ? it->type : 0;
	if (item)
		*item = it ? handleOf(it) : NULL;
	if (box)
	{
		if (it)
			*box = it->bounds;
		else
			memset(box, 0, sizeof(*box));
	}
}

// Changes an item's type (the itemDisable bit), its rectangle, and a user item's procedure
void SetDialogItem(DialogRef theDialog, DialogItemIndex itemNo, DialogItemType itemType, Handle item, const Rect* box)
{
	Dialog* d = dialogOf(theDialog);
	DialogItem* it = itemOf(d, itemNo);

	if (!it)
		return;
	if ((DialogItemType) (itemType & ~itemDisable) == kindOf(it))
		it->type = itemType;
	if (kindOf(it) == userItem)
		it->proc = (UserItemUPP) item;
	else if (it->image && item)
		it->image = item;
	if (box)
	{
		it->bounds = *box;
		setItemControlBounds(it);
	}
	syncItemList(d);
}

static OSStatus prepareInsertedItem(Dialog* d, DialogItem* item, Handle handle)
{
	OSStatus status;

	switch (kindOf(item))
	{
		case kButtonDialogItem:
		case kCheckBoxDialogItem:
		case kRadioButtonDialogItem:
		case kResourceControlDialogItem:
			if (!_HIControlIsInWindow(handle, d->window) || (ControlRef) handle == HIViewGetRoot(d->window))
				return errItemNotControl;
			item->control = (ControlRef) handle;
			return noErr;
		case statText:
		case editText:
			// (static text may be without a handle)
			if (!handle && kindOf(item) == editText)
				return paramErr;
			item->text = handle;
			if (kindOf(item) == statText)
				status = CreateStaticTextControl(d->window, &item->bounds, NULL, NULL, &item->data);
			else
				status = CreateEditTextControl(d->window, &item->bounds, NULL, false, false, NULL, &item->data);
			if (status == noErr)
				_HIControlSetTextOwner(item->data, &kItemTextOwner, d);
			break;
		case userItem:
			item->proc = (UserItemUPP) handle;
			status = CreateUserPaneControl(d->window, &item->bounds, 0, &item->data);
			break;
		case picItem:
			if (!handle)
				return paramErr;
			item->image = handle;
			status = CreatePictureControl(d->window, &item->bounds,
				&(ControlButtonContentInfo) { kControlContentPictHandle, { .picture = handle } }, true, &item->data);
			break;
		case iconItem:
			// an 'ICON' (128 bytes) or a color icon
			if (!handle)
				return paramErr;
			item->image = handle;
			status = CreateIconControl(d->window, &item->bounds,
				&(ControlButtonContentInfo) { kControlContentCIconHandle, { .cIconHandle = handle } }, true, &item->data);
			break;
		default:
			return paramErr;
	}
	if (status == noErr)
		status = HIViewSetDrawingEnabled(item->data, false);
	if (status != noErr && item->data)
		DisposeControl(item->data);
	return status;
}

OSStatus InsertDialogItem(DialogRef theDialog, DialogItemIndex afterItem, DialogItemType itemType, Handle itemHandle, const Rect* box)
{
	Dialog* d = dialogOf(theDialog);

	if (!d || !box || afterItem < 0)
		return paramErr;
	if (afterItem > d->count)
		afterItem = d->count;
	// Adopted dialogs use an item list maintained by the classic environment.
	if (d->adopted)
		return unimpErr;
	if (d->count == INT16_MAX)
		return memFullErr;

	DialogItem item = { .type = itemType, .bounds = *box };

	// (a picture or icon can be shown by several items)
	if (kindOf(&item) != kUserDialogItem && kindOf(&item) != picItem && kindOf(&item) != iconItem &&
	    itemOfHandle(itemHandle, NULL))
		return paramErr;

	DialogItem* grown = realloc(d->items, (d->count + 1) * sizeof(*grown));

	if (!grown)
		return memFullErr;
	d->items = grown;

	OSStatus status = prepareInsertedItem(d, &item, itemHandle);

	if (status != noErr)
		return status;
	memmove(grown + afterItem + 1, grown + afterItem, (d->count - afterItem) * sizeof(*grown));
	grown[afterItem] = item;
	d->count++;
	if (d->defaultItem > afterItem)
		d->defaultItem++;
	if (d->cancelItem > afterItem)
		d->cancelItem++;
	if (d->focus >= afterItem)
		d->focus++;
	if (d->teItem >= afterItem)
		d->teItem++;
	syncRecordFields(d);
	if (IsWindowVisible(d->window))
		InvalWindowRect(d->window, box);
	if (item.control)
		SetControlBounds(item.control, box);
	return noErr;
}

static int indexAfterRemoval(int index, int first, int count, int missing)
{
	if (index < first)
		return index;
	return index < first + count ? missing : index - count;
}

OSStatus RemoveDialogItems(DialogRef theDialog, DialogItemIndex itemNo, DialogItemIndex amountToRemove, Boolean disposeItemDataFlag)
{
	Dialog* d = dialogOf(theDialog);

	// QUIRK: a first item past the end removes nothing without an error; an amount past the end removes the rest. Not
	// documented. Evidence: black-box observation on Mac OS X 10.14.4 i386 (tier 2). Test: tests/src/carbon_cb_dialogs.c
	if (!d || itemNo < 1 || amountToRemove <= 0)
		return paramErr;
	if (itemNo > d->count)
		return noErr;
	if (d->adopted)
		return unimpErr;
	if (amountToRemove > d->count - itemNo + 1)
		amountToRemove = d->count - itemNo + 1;

	int first = itemNo - 1;
	int tail = first + amountToRemove;
	size_t bytes = amountToRemove * sizeof(*d->items);
	DialogItem* removed = malloc(bytes);

	if (!removed)
		return memFullErr;
	saveTE(d);
	memcpy(removed, d->items + first, bytes);
	memmove(d->items + first, d->items + tail, (d->count - tail) * sizeof(*d->items));
	d->count -= amountToRemove;
	d->defaultItem = indexAfterRemoval(d->defaultItem, itemNo, amountToRemove, 0);
	d->cancelItem = indexAfterRemoval(d->cancelItem, itemNo, amountToRemove, 0);
	d->focus = indexAfterRemoval(d->focus, first, amountToRemove, -1);
	d->teItem = indexAfterRemoval(d->teItem, first, amountToRemove, -1);
	syncRecordFields(d);
	markDefaultButton(d);
	if (IsWindowVisible(d->window))
		InvalWindowRect(d->window, &(Rect) { -32768, -32768, 32767, 32767 });
	for (int i = 0; i < amountToRemove; i++)
	{
		if (removed[i].data)
			DisposeControl(removed[i].data);
		if (removed[i].control)
		{
			if (disposeItemDataFlag)
				DisposeControl(removed[i].control);
			else
				HideControl(removed[i].control);
		}
		if (disposeItemDataFlag)
		{
			disposeItemData(&removed[i]);
			disposeItemImage(&removed[i]);
		}
		if (removed[i].string)
			CFRelease(removed[i].string);
	}
	free(removed);
	return noErr;
}

void GetDialogItemText(Handle item, Str255 text)
{
	Dialog* d = NULL;
	DialogItem* it = itemOfHandle(item, &d);

	if (!text)
		return;
	text[0] = 0;
	if (it && d && d->te && d->teItem == (int) (it - d->items))
		saveTE(d);
	if (it && it->control)
	{
		GetControlTitle(it->control, text);
		return;
	}
	if (it && ((Handle) it->data == item || it->image == item))
		item = it->text;	// NULL for an item without text
	if (item && *item)
	{
		Size n = _RecordGetMMHandleSize(item);

		if (n > 255)
			n = 255;
		text[0] = (unsigned char) n;
		memcpy(text + 1, *item, n);
	}
}

// The text is drawn again at once when the dialog is visible (Macintosh Toolbox Essentials, 6-125)
void SetDialogItemText(Handle item, ConstStr255Param text)
{
	Dialog* d = NULL;
	DialogItem* it = itemOfHandle(item, &d);

	if (!text)
		return;
	if (it && it->control)
	{
		SetControlTitle(it->control, text);
		return;
	}
	if (!item || (it && it->image == item))
		return;
	if (it && d && (it->text == item || (Handle) it->data == item))
	{
		// an item without text (a picture, an icon) is left as it is: its control's handle is not storage for a string
		setItemBytes(d, it, text + 1, text[0]);
		return;
	}
	if (_RecordSetMMHandleSize(item, text[0]) != 0)
		return;
	if (text[0])
		memcpy(*item, text + 1, text[0]);
	if (it)
		redrawItem(d, (int) (it - d->items));
}

static void setItemControlBounds(DialogItem* item);

// The rectangle of a control item is that of the item (Dialog Manager Reference, MoveDialogItem), also when the item was moved or sized while it
// was hidden: an item that is shown again puts its control back on its rectangle
static void setHidden(DialogRef theDialog, DialogItemIndex itemNo, bool hidden)
{
	Dialog* d = dialogOf(theDialog);
	DialogItem* it = itemOf(d, itemNo);

	if (!it || isHidden(it) == hidden)
		return;

	Rect area = it->bounds;

	InsetRect(&area, -kEditInset - 1, -kEditInset - 1);
	if (hidden)
		InvalWindowRect(d->window, &area);
	it->bounds.left += hidden ? kHiddenOffset : -kHiddenOffset;
	it->bounds.right += hidden ? kHiddenOffset : -kHiddenOffset;
	if (!hidden)
		setItemControlBounds(it);
	if (it->control)
	{
		if (hidden)
			HideControl(it->control);
		else
			ShowControl(it->control);
	}
	if (it->data)
	{
		if (hidden)
			HideControl(it->data);
		else
			ShowControl(it->data);
	}
	if (!hidden)
		InvalWindowRect(d->window, &area);
	syncItemList(d);
}

void HideDialogItem(DialogRef theDialog, DialogItemIndex itemNo)
{
	setHidden(theDialog, itemNo, true);
}

void ShowDialogItem(DialogRef theDialog, DialogItemIndex itemNo)
{
	setHidden(theDialog, itemNo, false);
}

DialogItemIndex CountDITL(DialogRef theDialog)
{
	Dialog* d = dialogOf(theDialog);

	return d ? d->count : 0;
}

OSStatus SetDialogDefaultItem(DialogRef theDialog, DialogItemIndex newItem)
{
	Dialog* d = dialogOf(theDialog);

	if (!d || newItem < 0 || newItem > d->count)
		return paramErr;
	d->defaultItem = newItem;
	d->marksDefault = true;
	syncRecordFields(d);
	markDefaultButton(d);
	if (IsWindowVisible(d->window))
		InvalWindowRect(d->window, &(Rect) { -32768, -32768, 32767, 32767 });
	return noErr;
}

OSStatus SetDialogCancelItem(DialogRef theDialog, DialogItemIndex newItem)
{
	Dialog* d = dialogOf(theDialog);

	if (!d || newItem < 0 || newItem > d->count)
		return paramErr;
	d->cancelItem = newItem;
	return noErr;
}

DialogItemIndex GetDialogDefaultItem(DialogRef dialog)
{
	Dialog* d = dialogOf(dialog);

	return d ? d->defaultItem : 0;
}

DialogItemIndex GetDialogCancelItem(DialogRef dialog)
{
	Dialog* d = dialogOf(dialog);

	return d ? d->cancelItem : 0;
}

DialogItemIndex GetDialogKeyboardFocusItem(DialogRef dialog)
{
	Dialog* d = dialogOf(dialog);

	return d && d->focus >= 0 ? (DialogItemIndex) (d->focus + 1) : -1;
}

// The font of the static and edit text of the dialogs made afterwards
void SetDialogFont(SInt16 fontNum)
{
	g_dialogFont = fontNum;
}

#pragma mark Alerts

void ParamText(ConstStr255Param param0, ConstStr255Param param1, ConstStr255Param param2, ConstStr255Param param3)
{
	ConstStr255Param params[4] = { param0, param1, param2, param3 };

	for (int i = 0; i < 4; i++)
	{
		if (params[i])
			memcpy(g_paramText[i], params[i], params[i][0] + 1);
		else
			g_paramText[i][0] = 0;
	}
}

// Each output is optional (Carbon Porting Guide, appendix A). Copy the Pascal length byte as well.
void GetParamText(StringPtr param0, StringPtr param1, StringPtr param2, StringPtr param3)
{
	StringPtr params[4] = { param0, param1, param2, param3 };

	for (int i = 0; i < 4; i++)
		if (params[i])
			memcpy(params[i], g_paramText[i], g_paramText[i][0] + 1);
}

// An alert from an 'ALRT' resource: bounds, items, stages and position. Stage 1 says whether the alert is shown (else
// -1 is returned) and its default button, item 1 or 2; the other one of the two is the cancel item when it is a
// button.
DialogItemIndex Alert(SInt16 alertID, ModalFilterUPP modalFilter)
{
	Size size = 0;
	unsigned char* raw = copyResource('ALRT', alertID, &size);

	if (!raw || size < 12)
	{
		free(raw);
		return -1;
	}

	Rect bounds = rectAt(raw);
	SInt16 itemsID = (SInt16) be16(raw + 8);
	unsigned stage = be16(raw + 10) & 0xF;
	UInt16 position = size >= 14 ? (UInt16) be16(raw + 12) : 0;

	free(raw);
	if (!(stage & 4))
		return -1;

	Dialog* d = makeDialog(&bounds, kAlertWindowClass, 0, NULL, itemsID, position, false, (WindowRef) -1, 0, -1);

	// and so the alert color table of an alert
	if (d)
		_HIWindowApplyColorTable(d->window, 'actb', alertID);

	if (!d)
		return -1;
	d->defaultItem = (stage & 8) ? 2 : 1;
	if (d->defaultItem > d->count)
		d->defaultItem = 1;

	DialogItemIndex other = d->defaultItem == 1 ? 2 : 1;

	if (other <= d->count && kindOf(&d->items[other - 1]) == kButtonDialogItem)
		d->cancelItem = other;
	d->marksDefault = true;
	markDefaultButton(d);
	ShowWindow(d->window);
	SelectWindow(d->window);

	WindowRef window = d->window;
	DialogItemIndex hit = runModal(d, modalFilter);

	DisposeDialog((DialogRef) window);
	return hit;
}

// ErrorSound sets the procedure that plays the sound of an alert (Inside Macintosh: Toolbox Essentials, Alerts: NIL is the system beep). Darling's
// alerts do not sound their stages, so the procedure is only remembered; a program that sets one and one that does not alert alike.
static SoundUPP gAlertSound;

void ErrorSound(SoundUPP soundProc)
{
	gAlertSound = soundProc;
}

DialogItemIndex StopAlert(SInt16 alertID, ModalFilterUPP modalFilter)
{
	return Alert(alertID, modalFilter);
}

DialogItemIndex NoteAlert(SInt16 alertID, ModalFilterUPP modalFilter)
{
	return Alert(alertID, modalFilter);
}

DialogItemIndex CautionAlert(SInt16 alertID, ModalFilterUPP modalFilter)
{
	return Alert(alertID, modalFilter);
}

#pragma mark Dialogs from items in memory

static OSStatus windowClassOfProc(SInt16 procID, bool closeBox, WindowClass* cls, WindowAttributes* attributes)
{
	return windowClassOf(procID, closeBox, cls, attributes);
}

static DialogRef newDialog(const Rect* boundsRect, ConstStr255Param title, Boolean visible, SInt16 procID, WindowRef behind, Boolean goAwayFlag, SInt32 refCon, Handle items)
{
	WindowClass cls;
	WindowAttributes attributes;

	if (!boundsRect || !items || !*items || windowClassOfProc(procID, goAwayFlag, &cls, &attributes) != noErr)
		return NULL;

	Size size = _RecordGetMMHandleSize(items);
	unsigned char* copy = malloc(size ? size : 1);
	Dialog* d;

	if (!copy)
		return NULL;
	memcpy(copy, *items, size);
	d = makeDialogOfItems(boundsRect, cls, attributes, title, copy, size, -1, 0, visible, behind, (SRefCon) refCon, procID);
	free(copy);
	// The list is the dialog's from now on (macOS disposes of it with the dialog, and the program must not)
	if (d)
	{
		d->ownedItems = items;
		syncItemList(d);
		syncRecordFields(d);
	}
	return d ? refOf(d) : NULL;
}

// The window is the one of the Window Manager; the storage is not used
DialogRef NewDialog(void* dStorage, const Rect* boundsRect, ConstStr255Param title, Boolean visible, SInt16 procID, WindowRef behind, Boolean goAwayFlag, SInt32 refCon, Handle items)
{
	return newDialog(boundsRect, title, visible, procID, behind, goAwayFlag, refCon, items);
}

DialogRef NewColorDialog(void* dStorage, const Rect* boundsRect, ConstStr255Param title, Boolean visible, SInt16 procID, WindowRef behind, Boolean goAwayFlag, SInt32 refCon, Handle items)
{
	return newDialog(boundsRect, title, visible, procID, behind, goAwayFlag, refCon, items);
}

// The flags ask for the Appearance Manager's look and controls and for the control hierarchy, which every dialog has here, and for
// ModalDialog() to move a movable modal dialog, which it always does (Dialog Manager Reference, Dialog Feature Flag Constants).
DialogRef NewFeaturesDialog(void* inStorage, const Rect* inBoundsRect, ConstStr255Param inTitle, Boolean inIsVisible, SInt16 inProcID, WindowRef inBehind, Boolean inGoAwayFlag, SInt32 inRefCon, Handle inItemListHandle, UInt32 inFlags)
{
	(void) inFlags;
	return newDialog(inBoundsRect, inTitle, inIsVisible, inProcID, inBehind, inGoAwayFlag, inRefCon, inItemListHandle);
}

// The extent of a list of items: the largest right and bottom of the rectangles
static void ditlExtent(const unsigned char* raw, Size size, bool big, int* right, int* bottom)
{
	int count = size >= 2 ? (SInt16) rd16(raw, big) + 1 : 0;
	Size p = 2;

	*right = *bottom = 0;
	for (int i = 0; i < count && size - p >= 14; i++)
	{
		unsigned n = raw[p + 13];

		if ((SInt16) rd16(raw + p + 8, big) > *bottom)
			*bottom = (SInt16) rd16(raw + p + 8, big);
		if ((SInt16) rd16(raw + p + 10, big) > *right)
			*right = (SInt16) rd16(raw + p + 10, big);
		p += 14 + n;
		if (p & 1)
			p++;
	}
}

// QUIRK: AppendDITL() with appendDITLRight (appendDITLBottom) puts the new items to the right of (below) the
// window's present size, and makes the window wider (taller) by the extent of the new items and 5 points. Not
// documented to that precision. Evidence: black-box observation on Mojave 10.14.4 i386 (tier 2: items that
// reached 90 across were appended to a window 300 wide, which became 395 wide, and the items began at 300).
// Test: test_ditl in tests/src/classic_dialog_manager.c
// Appends the items of a list (a copy, which this frees) to the dialog by the method of AppendDITL
static void appendItemList(Dialog* d, unsigned char* copy, Size size, DITLMethod method)
{
	Rect content;
	int right, bottom, dh = 0, dv = 0;
	bool big = ditlIsBigEndian(copy, size);

	GetWindowBounds(d->window, kWindowContentRgn, &content);
	ditlExtent(copy, size, big, &right, &bottom);
	if (method == appendDITLRight)
		dh = content.right - content.left;
	else if (method == appendDITLBottom)
		dv = content.bottom - content.top;
	else if (method < 0 && -method <= d->count)
	{
		// a negative method: the items are offset from the top left corner of the item whose number is its absolute value (Dialog
		// Manager Reference, AppendDITL)
		dh = d->items[-method - 1].bounds.left;
		dv = d->items[-method - 1].bounds.top;
	}
	if (addItems(d, copy, size, big, dh, dv) == noErr)
	{
		if (method == appendDITLRight)
			SizeWindow(d->window, (content.right - content.left) + right + 5, content.bottom - content.top, true);
		else if (method == appendDITLBottom)
			SizeWindow(d->window, content.right - content.left, (content.bottom - content.top) + bottom + 5, true);
		if (IsWindowVisible(d->window))
			InvalWindowRect(d->window, &(Rect) { -32768, -32768, 32767, 32767 });
	}
	free(copy);
}

void AppendDITL(DialogRef theDialog, Handle theHandle, DITLMethod method)
{
	Dialog* d = dialogOf(theDialog);

	if (!d || !theHandle || !*theHandle)
		return;

	Size size = _RecordGetMMHandleSize(theHandle);
	unsigned char* copy = malloc(size ? size : 1);

	if (!copy)
		return;
	memcpy(copy, *theHandle, size);
	appendItemList(d, copy, size, method);
}

// AppendDITL with the items of the 'DITL' resource of that ID (Dialog Manager Reference, AppendDialogItemList): resNotFound when there is
// no such resource
OSErr AppendDialogItemList(DialogRef dialog, SInt16 ditlID, DITLMethod method)
{
	Dialog* d = dialogOf(dialog);
	Size size = 0;
	unsigned char* copy;

	if (!d)
		return paramErr;
	copy = copyResource('DITL', ditlID, &size);
	if (!copy)
		return resNotFound;
	appendItemList(d, copy, size, method);
	return noErr;
}

// Removes the last items; the window stays as it is
void ShortenDITL(DialogRef theDialog, DialogItemIndex numberItems)
{
	Dialog* d = dialogOf(theDialog);

	if (!d || numberItems <= 0)
		return;
	if (numberItems > d->count)
		numberItems = d->count;
	for (int i = d->count - numberItems; i < d->count; i++)
	{
		DialogItem* item = &d->items[i];

		if (item->control)
			DisposeControl(item->control);
		if (item->data)
			DisposeControl(item->data);
		disposeItemData(item);
		if (item->string)
			CFRelease(item->string);
	}
	d->count -= numberItems;
	if (d->focus >= d->count)
		d->focus = -1;
	if (IsWindowVisible(d->window))
		InvalWindowRect(d->window, &(Rect) { -32768, -32768, 32767, 32767 });
}

#pragma mark Filter, accessors

// The standard filter: Return and Enter hit the default item, Escape and Command-period the cancel item
Boolean StdFilterProc(DialogRef theDialog, EventRecord* theEvent, DialogItemIndex* itemHit)
{
	Dialog* d = dialogOf(theDialog);

	if (!d || !theEvent || !itemHit || (theEvent->what != keyDown && theEvent->what != autoKey))
		return false;

	unsigned char ch = (unsigned char) (theEvent->message & charCodeMask);
	DialogItemIndex hit = 0;

	if ((ch == '\r' || ch == 3) && d->defaultItem && isEnabled(d, d->defaultItem))
		hit = d->defaultItem;
	else if ((ch == 27 || (ch == '.' && (theEvent->modifiers & cmdKey))) && d->cancelItem && isEnabled(d, d->cancelItem))
		hit = d->cancelItem;
	if (!hit)
		return false;
	*itemHit = hit;
	return true;
}

OSErr GetStdFilterProc(ModalFilterUPP* theProc)
{
	if (!theProc)
		return paramErr;
	*theProc = StdFilterProc;
	return noErr;
}

void SetPortDialogPort(DialogRef dialog)
{
	CGrafPtr port = GetDialogPort(dialog);

	if (port)
		SetPort((GrafPtr) port);
}

OSStatus SetDialogTracksCursor(DialogRef dialog, Boolean tracks)
{
	Dialog* d = dialogOf(dialog);

	if (!d)
		return paramErr;
	d->tracksCursor = tracks;
	return noErr;
}

SInt16 GetAlertStage(void)
{
	return g_alertStage;
}

void ResetAlertStage(void)
{
	g_alertStage = 0;
}

static void setItemControlBounds(DialogItem* item)
{
	if (item->control)
		SetControlBounds(item->control, &item->bounds);
	if (item->data)
		SetControlBounds(item->data, &item->bounds);
}

OSStatus GetDialogItemAsControl(DialogRef inDialog, SInt16 inItemNo, ControlRef* outControl)
{
	DialogItem* item = itemOf(dialogOf(inDialog), inItemNo);

	if (!outControl)
		return paramErr;
	if (!item || (!item->control && !item->data))
		return paramErr;
	*outControl = item->control ? item->control : item->data;
	return noErr;
}

OSStatus MoveDialogItem(DialogRef inDialog, SInt16 inItemNo, SInt16 inHoriz, SInt16 inVert)
{
	Dialog* d = dialogOf(inDialog);
	DialogItem* item = itemOf(d, inItemNo);

	if (!item)
		return paramErr;
	OffsetRect(&item->bounds, inHoriz - item->bounds.left, inVert - item->bounds.top);
	setItemControlBounds(item);
	if (IsWindowVisible(d->window))
		InvalWindowRect(d->window, &(Rect) { -32768, -32768, 32767, 32767 });
	return noErr;
}

OSStatus SizeDialogItem(DialogRef inDialog, SInt16 inItemNo, SInt16 inWidth, SInt16 inHeight)
{
	Dialog* d = dialogOf(inDialog);
	DialogItem* item = itemOf(d, inItemNo);

	if (!item)
		return paramErr;
	item->bounds.right = item->bounds.left + inWidth;
	item->bounds.bottom = item->bounds.top + inHeight;
	setItemControlBounds(item);
	if (IsWindowVisible(d->window))
		InvalWindowRect(d->window, &(Rect) { -32768, -32768, 32767, 32767 });
	return noErr;
}

static SInt16 staticTextHeight(Dialog* d, DialogItem* item)
{
	unsigned char text[256], shown[256];
	CTFontRef font = copyDialogFont(d->font);
	CGFloat height = item->bounds.bottom - item->bounds.top;

	if (!font)
		return (SInt16) height;
	itemText(item, text);
	substitute(text, shown);
	CGPoint end = drawWrapped(NULL, font, &item->bounds, shown);
	CGFloat lineHeight = CTFontGetAscent(font) + CTFontGetDescent(font) + CTFontGetLeading(font);
	CFRelease(font);
	if (lineHeight < 1)
		lineHeight = kTextSize + 3;
	height = end.y - item->bounds.top + lineHeight;
	if (height > 32767)
		return 32767;
	return (SInt16) (height + 0.999);
}

// For each static text item that needs more lines, enlarge it, move every item below it by the same amount, and
// enlarge the dialog at the bottom (Dialog Manager Reference, AutoSizeDialog).
OSStatus AutoSizeDialog(DialogRef inDialog)
{
	Dialog* d = dialogOf(inDialog);
	Rect content;
	SInt16 grown = 0;
	Boolean wasVisible, hidden = false;

	if (!d)
		return paramErr;
	GetWindowBounds(d->window, kWindowContentRgn, &content);
	wasVisible = IsWindowVisible(d->window);
	for (int i = 0; i < d->count; i++)
	{
		DialogItem* item = &d->items[i];
		if (kindOf(item) != statText || isHidden(item))
			continue;
		SInt16 needed = staticTextHeight(d, item);
		SInt16 present = item->bounds.bottom - item->bounds.top;
		if (needed <= present)
			continue;
		if (wasVisible && !hidden)
		{
			HideWindow(d->window);
			hidden = true;
		}
		SInt16 oldBottom = item->bounds.bottom;
		SInt16 delta = needed - present;
		item->bounds.bottom += delta;
		setItemControlBounds(item);
		for (int j = 0; j < d->count; j++)
		{
			DialogItem* below = &d->items[j];
			if (j != i && below->bounds.top >= oldBottom)
			{
				OffsetRect(&below->bounds, 0, delta);
				setItemControlBounds(below);
			}
		}
		grown += delta;
	}
	if (grown > 0)
		SizeWindow(d->window, content.right - content.left, content.bottom - content.top + grown, true);
	if (hidden)
		ShowWindow(d->window);
	return noErr;
}

OSStatus SetDialogTimeout(DialogRef inDialog, SInt16 inButtonToPress, UInt32 inSecondsToWait)
{
	Dialog* d = dialogOf(inDialog);

	if (!d)
		return paramErr;
	d->timeoutButton = inButtonToPress;
	d->timeoutSeconds = inSecondsToWait;
	d->timeoutStart = TickCount();
	return noErr;
}

OSStatus GetDialogTimeout(DialogRef inDialog, SInt16* outButtonToPress, UInt32* outSecondsToWait, UInt32* outSecondsRemaining)
{
	Dialog* d = dialogOf(inDialog);

	if (!d)
		return paramErr;
	if (outButtonToPress)
		*outButtonToPress = d->timeoutButton;
	if (outSecondsToWait)
		*outSecondsToWait = d->timeoutSeconds;
	if (outSecondsRemaining)
	{
		UInt32 elapsed = (TickCount() - d->timeoutStart) / 60;

		*outSecondsRemaining = d->modal && d->timeoutSeconds > elapsed ? d->timeoutSeconds - elapsed : 0;
	}
	return noErr;
}

OSStatus SetModalDialogEventMask(DialogRef inDialog, EventMask inMask)
{
	Dialog* d = dialogOf(inDialog);

	if (!d)
		return paramErr;
	d->eventMask = inMask;
	return noErr;
}

OSStatus GetModalDialogEventMask(DialogRef inDialog, EventMask* outMask)
{
	Dialog* d = dialogOf(inDialog);

	if (!d || !outMask)
		return paramErr;
	*outMask = d->eventMask;
	return noErr;
}

#pragma mark Edit text calls

void SelectDialogItemText(DialogRef theDialog, DialogItemIndex strtItem, SInt16 selStart, SInt16 selEnd)
{
	Dialog* d = dialogOf(theDialog);
	DialogItem* item = itemOf(d, strtItem);

	if (!item || kindOf(item) != editText)
		return;
	ensureTE(d);
	if (!d->te)
		return;
	setFocus(d, strtItem - 1);
	loadTE(d, strtItem - 1);
	TEActivate(d->te);
	TESetSelect(selStart, selEnd, d->te);
}

TEHandle GetDialogTextEditHandle(DialogRef dialog)
{
	Dialog* d = dialogOf(dialog);

	if (!d)
		return NULL;
	ensureTE(d);
	return d->te;
}

void DialogCut(DialogRef theDialog)
{
	Dialog* d = dialogOf(theDialog);

	if (d && d->te && d->teItem >= 0)
	{
		TECut(d->te);
		TEToScrap();
		saveTE(d);
	}
}

void DialogCopy(DialogRef theDialog)
{
	Dialog* d = dialogOf(theDialog);

	if (d && d->te && d->teItem >= 0)
	{
		TECopy(d->te);
		TEToScrap();
	}
}

void DialogPaste(DialogRef theDialog)
{
	Dialog* d = dialogOf(theDialog);

	if (d && d->te && d->teItem >= 0)
	{
		TEFromScrap();
		TEPaste(d->te);
		saveTE(d);
	}
}

void DialogDelete(DialogRef theDialog)
{
	Dialog* d = dialogOf(theDialog);

	if (d && d->te && d->teItem >= 0)
	{
		TEDelete(d->te);
		saveTE(d);
	}
}

#pragma mark Standard alerts

enum
{
	kAlertWidth = 474,
	kAlertTextLeft = 104,
	kAlertTextRight = 442,
	kAlertButtonHeight = 20,
	kAlertButtonGap = 12,
	kAlertMinButtonWidth = 70,
};

OSStatus GetStandardAlertDefaultParams(AlertStdCFStringAlertParamPtr param, UInt32 version)
{
	if (!param)
		return paramErr;
	memset(param, 0, sizeof(*param));
	param->version = kStdCFStringAlertVersionOne;
	param->movable = true;
	param->defaultText = kAlertDefaultOKText;
	param->defaultButton = kAlertStdAlertOKButton;
	return noErr;
}

// The title of a button: the standard one of the button for the special value (-1), and for no title
static CFStringRef buttonString(CFStringRef text, CFStringRef standard)
{
	return text == (CFStringRef) -1 || !text ? standard : text;
}

static CGFloat stringWidth(CTFontRef font, CFStringRef string)
{
	CFStringRef keys[1] = { kCTFontAttributeName };
	CFTypeRef values[1] = { font };
	CFDictionaryRef attrs = CFDictionaryCreate(NULL, (const void**) keys, (const void**) values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef attributed = CFAttributedStringCreate(NULL, string, attrs);
	CTLineRef line = CTLineCreateWithAttributedString(attributed);
	CGFloat width = CTLineGetTypographicBounds(line, NULL, NULL, NULL);

	CFRelease(line);
	CFRelease(attributed);
	CFRelease(attrs);
	return width;
}

static void putShort(unsigned char* p, int v)
{
	p[0] = (unsigned char) (v >> 8);
	p[1] = (unsigned char) v;
}

// Appends an item of a list of items in memory (big-endian); returns the new length
static size_t putItem(unsigned char* buf, size_t at, Rect r, unsigned char type, CFStringRef title)
{
	unsigned char* item = buf + at;
	CFIndex used = 0;
	unsigned n = 0;

	memset(item, 0, 14);
	putShort(item + 4, r.top);
	putShort(item + 6, r.left);
	putShort(item + 8, r.bottom);
	putShort(item + 10, r.right);
	item[12] = type;
	if (title)
		CFStringGetBytes(title, CFRangeMake(0, CFStringGetLength(title)), kCFStringEncodingMacRoman, '?', false, item + 14, 250, &used);
	n = (unsigned) used;
	item[13] = (unsigned char) n;
	at += 14 + n;
	if (at & 1)
		buf[at++] = 0;
	return at;
}

// A standard alert: three buttons (the default, the cancel and the other one), the help button, the text of the
// error and its explanation; the buttons without a title are hidden. The items are always these six.
// The layout (Mojave 10.14.4 i386, black-box observation): 474 points wide; the icon is 64 points from the corner;
// the texts are 338 points wide from 104; buttons are 20 high, at least 70 wide and as wide as their title and 32
// points; the default button ends 24 points from the right, the cancel button is 12 left of it, the other button
// begins at 112, the help button is at the left.
static OSStatus createStandardAlert(AlertType alertType, CFStringRef error, CFStringRef explanation, const AlertStdCFStringAlertParamRec* given,
	WindowClass windowClass, Dialog** result)
{
	AlertStdCFStringAlertParamRec param;
	CFStringRef titles[3];
	bool shown[3];

	if (given)
		param = *given;
	else
		GetStandardAlertDefaultParams(&param, kStdCFStringAlertVersionOne);
	// QUIRK: a standard alert has all three buttons, with the standard titles for the ones without a title; the
	// help button, and the ones without title, are hidden. A default or cancel button that is not one of the
	// three, or the help button, makes the alert paramErr; a default button that is hidden is no default button
	// (a cancel button that is hidden is none either). Not documented. Evidence: black-box observation on Mojave 10.14.4 i386
	// (tier 2: titles NULL, -1 and text; default and cancel buttons 0 to 4 and 7). Test: test_create_standard_alert
	// in tests/src/classic_dialog_manager.c
	if (param.defaultButton < 0 || param.defaultButton > kAlertStdAlertOtherButton || param.cancelButton < 0 || param.cancelButton > kAlertStdAlertOtherButton)
		return paramErr;
	titles[0] = buttonString(param.defaultText, CFSTR("OK"));
	titles[1] = buttonString(param.cancelText, CFSTR("Cancel"));
	titles[2] = buttonString(param.otherText, CFSTR("Don't Save"));
	shown[0] = true;
	shown[1] = param.cancelText != NULL;
	shown[2] = param.otherText != NULL;

	CTFontRef labelFont = copyAlertFont(13, false), errorFont = copyAlertFont(13, true), textFont = copyAlertFont(11, false);

	if (!labelFont || !errorFont || !textFont)
	{
		if (labelFont) CFRelease(labelFont);
		if (errorFont) CFRelease(errorFont);
		if (textFont) CFRelease(textFont);
		return memFullErr;
	}

	// The texts
	Rect textBox = { 15, kAlertTextLeft, 31, kAlertTextRight };
	CGFloat errorHeight = error ? layoutString(NULL, errorFont, error, &textBox) : 0;
	int errorBottom = 15 + (errorHeight > 16 ? (int) (errorHeight + 0.5) : 16);

	textBox.top = errorBottom + 8;
	textBox.bottom = textBox.top + 16;

	CGFloat explanationHeight = explanation ? layoutString(NULL, textFont, explanation, &textBox) : 0;
	int explanationBottom = textBox.top + (explanationHeight > 16 ? (int) (explanationHeight + 0.5) : 16);
	int buttonsTop = explanationBottom + 29, height = buttonsTop + kAlertButtonHeight + 20;
	int widths[3];

	for (int i = 0; i < 3; i++)
	{
		widths[i] = (int) (stringWidth(labelFont, titles[i]) + 32 + 0.5);
		if (widths[i] < kAlertMinButtonWidth)
			widths[i] = kAlertMinButtonWidth;
	}

	Rect buttons[3];

	buttons[0] = (Rect) { buttonsTop, kAlertWidth - 24 - widths[0], buttonsTop + kAlertButtonHeight, kAlertWidth - 24 };
	buttons[1] = (Rect) { buttonsTop, buttons[0].left - kAlertButtonGap - widths[1], buttonsTop + kAlertButtonHeight, buttons[0].left - kAlertButtonGap };
	buttons[2] = (Rect) { buttonsTop, 112, buttonsTop + kAlertButtonHeight, 112 + widths[2] };

	Rect help = { buttonsTop - 1, 20, buttonsTop + 19, 40 };
	Rect errorRect = { 15, kAlertTextLeft, errorBottom, kAlertTextRight };
	Rect explanationRect = { errorBottom + 8, kAlertTextLeft, explanationBottom, kAlertTextRight };
	unsigned char list[512];
	size_t length = 2;

	list[0] = 0;
	list[1] = 5;
	for (int i = 0; i < 3; i++)
		length = putItem(list, length, buttons[i], kButtonDialogItem, titles[i]);
	length = putItem(list, length, help, kButtonDialogItem, CFSTR("?"));
	length = putItem(list, length, errorRect, statText | itemDisable, NULL);
	length = putItem(list, length, explanationRect, statText | itemDisable, NULL);
	CFRelease(labelFont);
	CFRelease(errorFont);
	CFRelease(textFont);

	// The window class is that of a movable alert or of an alert sheet; the position is at a third of the screen's height
	Rect bounds = { 0, 0, height, kAlertWidth };
	Dialog* d = makeDialogOfItems(&bounds, windowClass, 0, NULL, list, (Size) length, 1,
		param.position ? param.position : 0x300A, false, (WindowRef) -1, 0, -1);

	if (!d)
		return memFullErr;
	d->alertIcon = alertType >= kAlertStopAlert && alertType <= kAlertPlainAlert ? alertType : kAlertPlainAlert;
	d->focus = -1;
	d->items[4].bold = true;
	d->items[4].textSize = 13;
	d->items[5].textSize = 11;
	d->items[4].string = error ? CFStringCreateCopy(NULL, error) : NULL;
	d->items[5].string = explanation ? CFStringCreateCopy(NULL, explanation) : NULL;
	for (int i = 0; i < 3; i++)
	{
		if (!shown[i])
			HideControl(d->items[i].control);
	}
	if (!param.helpButton)
		HideControl(d->items[3].control);
	d->defaultItem = param.defaultButton && shown[param.defaultButton - 1] ? param.defaultButton : 0;
	d->marksDefault = true;
	markDefaultButton(d);
	d->cancelItem = param.cancelButton && shown[param.cancelButton - 1] ? param.cancelButton : 0;

	*result = d;
	return noErr;
}

OSStatus CreateStandardAlert(AlertType alertType, CFStringRef error, CFStringRef explanation, const AlertStdCFStringAlertParamRec* param, DialogRef* outAlert)
{
	Dialog* d = NULL;
	OSStatus status;

	if (!outAlert)
		return paramErr;
	status = createStandardAlert(alertType, error, explanation, param, kMovableModalWindowClass, &d);
	if (status == noErr)
		*outAlert = refOf(d);
	return status;
}

static OSStatus sendSheetCommand(EventTargetRef target, UInt32 commandID, OptionBits options)
{
	HICommand command = { 0 };
	EventRef event;
	OSStatus status = CreateEvent(NULL, kEventClassCommand, kEventCommandProcess, GetCurrentEventTime(), kEventAttributeNone, &event);

	if (status != noErr)
		return status;
	command.commandID = commandID;
	status = SetEventParameter(event, kEventParamDirectObject, typeHICommand, sizeof(command), &command);
	if (status == noErr)
	{
		SendEventToEventTargetWithOptions(event, target, options);
	}
	ReleaseEvent(event);
	return status;
}

OSStatus CloseStandardSheet(DialogRef inSheet, UInt32 inResultCommand)
{
	Dialog* d = dialogOf(inSheet);
	WindowRef parent = NULL;

	if (!d)
		return paramErr;
	// QUIRK: CloseStandardSheet() of a dialog that is no standard sheet returns noErr. Not documented. Evidence:
	// black-box observation on Mac OS X 10.14.4 i386 (tier 2). Test: tests/src/carbon_cb_dialogs.c
	if (!d->sheetHandler)
		return noErr;
	EventTargetRef notify = d->notifyTarget;

	if (GetSheetWindowParent(d->window, &parent) == noErr)
	{
		OSStatus status = HideSheetWindow(d->window);

		if (status != noErr)
			return status;
	}

	DisposeDialog(inSheet);
	return notify ? sendSheetCommand(notify, inResultCommand, 0) : noErr;
}

// Give the sheet's own handlers the button command after tracking has finished.
static void closeSheet(EventLoopTimerRef timer, void* context)
{
	Dialog* d = context;
	DialogRef dialog = refOf(d);
	UInt32 commandID = d->sheetCommand;

	sendSheetCommand(GetWindowEventTarget(d->window), commandID, kEventTargetDontPropagate);

	d = dialogOf(dialog);
	if (d)
	{
		RemoveEventLoopTimer(d->sheetTimer);
		d->sheetTimer = NULL;
		CloseStandardSheet(dialog, commandID);
	}
}

static OSStatus sheetButtonHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	static const UInt32 kCommands[] = { kHICommandOK, kHICommandCancel, kHICommandOther };
	Dialog* d = userData;
	ControlRef control = NULL;
	ControlPartCode part = kControlNoPart;

	GetEventParameter(event, kEventParamDirectObject, typeControlRef, NULL, sizeof(control), NULL, &control);
	GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL, sizeof(part), NULL, &part);
	for (int i = 0; i < 3 && i < d->count; i++)
	{
		if (d->items[i].control == control && part != kControlNoPart && !d->sheetTimer)
		{
			d->sheetCommand = kCommands[i];
			InstallEventLoopTimer(GetMainEventLoop(), 0, 0, closeSheet, d, &d->sheetTimer);
		}
	}
	return eventNotHandledErr;
}

// A standard alert to be shown with ShowSheetWindow(); it is invisible until then
OSStatus CreateStandardSheet(AlertType alertType, CFStringRef error, CFStringRef explanation, const AlertStdCFStringAlertParamRec* param,
	EventTargetRef notifyTarget, DialogRef* outSheet)
{
	static const EventTypeSpec kHit = { kEventClassControl, kEventControlHit };
	Dialog* d = NULL;
	OSStatus status;

	if (!outSheet)
		return paramErr;
	status = createStandardAlert(alertType, error, explanation, param, kSheetAlertWindowClass, &d);
	if (status != noErr)
		return status;
	_HIWindowClearClassic(d->window);
	d->notifyTarget = notifyTarget;
	if (d->cancelItem)
		SetWindowCancelButton(d->window, d->items[d->cancelItem - 1].control);
	status = InstallEventHandler(GetWindowEventTarget(d->window), sheetButtonHandler, 1, &kHit, d, &d->sheetHandler);
	if (status != noErr)
	{
		DisposeDialog(refOf(d));
		return status;
	}
	*outSheet = refOf(d);
	return noErr;
}

// Runs the alert as a modal dialog, and disposes of it
OSStatus RunStandardAlert(DialogRef inAlert, ModalFilterUPP filterProc, DialogItemIndex* outItemHit)
{
	Dialog* d = dialogOf(inAlert);

	if (!d)
		return paramErr;
	ShowWindow(d->window);
	SelectWindow(d->window);

	WindowRef window = d->window;
	DialogItemIndex hit = runModal(d, filterProc ? filterProc : StdFilterProc);

	if (outItemHit)
		*outItemHit = hit;
	DisposeDialog((DialogRef) window);
	return noErr;
}

// The error and the explanation are Pascal strings, the buttons too ((ConstStringPtr) -1, -2 and -3 are the standard titles)
OSErr StandardAlert(AlertType inAlertType, ConstStr255Param inError, ConstStr255Param inExplanation, const AlertStdAlertParamRec* inAlertParam, SInt16* outItemHit)
{
	AlertStdCFStringAlertParamRec param;
	CFStringRef error = inError ? CFStringCreateWithPascalString(NULL, inError, kCFStringEncodingMacRoman) : NULL;
	CFStringRef explanation = inExplanation ? CFStringCreateWithPascalString(NULL, inExplanation, kCFStringEncodingMacRoman) : NULL;
	CFStringRef texts[3] = { NULL, NULL, NULL };
	ModalFilterUPP filter = NULL;
	DialogRef alert = NULL;
	DialogItemIndex hit = 0;
	OSStatus status;

	GetStandardAlertDefaultParams(&param, kStdCFStringAlertVersionOne);
	if (inAlertParam)
	{
		ConstStringPtr titlesP[3] = { inAlertParam->defaultText, inAlertParam->cancelText, inAlertParam->otherText };

		for (int i = 0; i < 3; i++)
		{
			if ((intptr_t) titlesP[i] == -1)
				texts[i] = (CFStringRef) -1;
			else if (titlesP[i])
				texts[i] = CFStringCreateWithPascalString(NULL, titlesP[i], kCFStringEncodingMacRoman);
		}
		param.movable = inAlertParam->movable;
		param.helpButton = inAlertParam->helpButton;
		param.defaultText = texts[0];
		param.cancelText = texts[1];
		param.otherText = texts[2];
		param.defaultButton = inAlertParam->defaultButton;
		param.cancelButton = inAlertParam->cancelButton;
		param.position = inAlertParam->position;
		filter = inAlertParam->filterProc;
	}
	status = CreateStandardAlert(inAlertType, error, explanation, &param, &alert);
	if (status == noErr)
		status = RunStandardAlert(alert, filter, &hit);
	if (outItemHit)
		*outItemHit = hit;
	for (int i = 0; i < 3; i++)
	{
		if (texts[i] && texts[i] != (CFStringRef) -1)
			CFRelease(texts[i]);
	}
	if (error)
		CFRelease(error);
	if (explanation)
		CFRelease(explanation);
	return (OSErr) status;
}
#endif
