/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The graphics state of a port that has no calls of its own in the drawing code (32-bit only, as on macOS): the
// Get/Set accessors of the port record that the Carbon headers offer in place of direct field access, the port
// rectangle calls (SetOrigin, MovePortTo, PortSize, SetPortBounds), the colors that have no drawing call of their own
// (OpColor, HiliteColor), the low-memory highlight globals and the dirty region of buffered ports.
// Reference: the Mac OS X QuickDraw Reference (Carbon), "Getting and Setting Port Fields" and "Deprecated QuickDraw
// Functions". The defaults and the corner cases were observed black-box on Mac OS X 10.14.4 (i386); see
// tests/src/qd_port_state.c.
#ifndef __LP64__

#include "QDPortPrivate.h"
#include <stdlib.h>

// The highlight color of the system, which is the initial one of every port and of the global one
const RGBColor kQDSystemHilite = {0xB2B2, 0xD7CE, 0xFFFF};

static RGBColor gHiliteRGB = {0xB2B2, 0xD7CE, 0xFFFF};
// Bit 7 of the highlight mode is set when the highlight color is not to be used (Inside Macintosh: Imaging With
// QuickDraw, "Highlighting"); that is the initial value.
static UInt8 gHiliteMode = 0x80;

static struct QDPort *live(CGrafPtr port)
{
	struct QDPort *p = PORT_FROM(port);
	return p != NULL && QDPortIsLive(p) ? p : NULL;
}

// ---------------------------------------------------------------- colors

RGBColor *GetPortBackColor(CGrafPtr port, RGBColor *backColor)
{
	struct QDPort *p = live(port);
	if (p && backColor) *backColor = p->bkColor;
	return backColor;
}

RGBColor *GetPortForeColor(CGrafPtr port, RGBColor *foreColor)
{
	struct QDPort *p = live(port);
	if (p && foreColor) *foreColor = p->fgColor;
	return foreColor;
}

RGBColor *GetPortOpColor(CGrafPtr port, RGBColor *opColor)
{
	struct QDPort *p = live(port);
	if (p && opColor) *opColor = p->opColor;
	return opColor;
}

RGBColor *GetPortHiliteColor(CGrafPtr port, RGBColor *hiliteColor)
{
	struct QDPort *p = live(port);
	if (p && hiliteColor) *hiliteColor = p->hiliteColor;
	return hiliteColor;
}

void OpColor(const RGBColor *color)
{
	struct QDPort *p = QDPortCurrent();
	if (p && color) p->opColor = *color;
}

// The highlight color of the current port only: the low-memory global is left alone.
void HiliteColor(const RGBColor *color)
{
	struct QDPort *p = QDPortCurrent();
	if (p && color) p->hiliteColor = *color;
}

UInt8 LMGetHiliteMode(void)
{
	return gHiliteMode;
}

void LMSetHiliteMode(UInt8 value)
{
	gHiliteMode = value;
}

void LMGetHiliteRGB(RGBColor *hiliteRGBValue)
{
	if (hiliteRGBValue) *hiliteRGBValue = gHiliteRGB;
}

void LMSetHiliteRGB(const RGBColor *hiliteRGBValue)
{
	if (hiliteRGBValue) gHiliteRGB = *hiliteRGBValue;
}

// ---------------------------------------------------------------- pen

Point *GetPortPenLocation(CGrafPtr port, Point *penLocation)
{
	struct QDPort *p = live(port);
	if (p && penLocation) *penLocation = p->penLoc;
	return penLocation;
}

Point *GetPortPenSize(CGrafPtr port, Point *penSize)
{
	struct QDPort *p = live(port);
	if (p && penSize) *penSize = p->penSize;
	return penSize;
}

SInt32 GetPortPenMode(CGrafPtr port)
{
	struct QDPort *p = live(port);
	return p ? p->penMode : 0;
}

void SetPortPenSize(CGrafPtr port, Point penSize)
{
	struct QDPort *p = live(port);
	if (p) p->penSize = penSize;
}

void SetPortPenMode(CGrafPtr port, SInt32 penMode)
{
	struct QDPort *p = live(port);
	if (p) p->penMode = (short) penMode;
}

// QUIRK: the fraction of the pen's horizontal location of a new port is 0x8000 (one half), not zero.
// Not documented. Evidence: black-box observation on Mac OS X 10.14.4 (tier 2).
// Test: tests/src/qd_port_state.c (initial_frac_hpen_is_one_half)
short GetPortFracHPenLocation(CGrafPtr port)
{
	struct QDPort *p = live(port);
	return p ? (p->grafPortLayout ? p->fracHPenState : p->fracHPen) : 0;
}

void SetPortFracHPenLocation(CGrafPtr port, short pnLocHFrac)
{
	struct QDPort *p = live(port);
	if (p) {
		p->fracHPenState = pnLocHFrac;
		if (!p->grafPortLayout)
			p->fracHPen = pnLocHFrac;
	}
}

short GetPortChExtra(CGrafPtr port)
{
	struct QDPort *p = live(port);
	return p ? (p->grafPortLayout ? p->chExtraState : p->chExtra) : 0;
}

Fixed GetPortSpExtra(CGrafPtr port)
{
	struct QDPort *p = live(port);
	return p ? p->spExtra : 0;
}

void SetPortTextFont(CGrafPtr port, short txFont)
{
	struct QDPort *p = live(port);
	if (p) p->txFont = txFont;
}

void SetPortTextSize(CGrafPtr port, short txSize)
{
	struct QDPort *p = live(port);
	if (p) p->txSize = txSize;
}

void SetPortTextFace(CGrafPtr port, StyleParameter face)
{
	struct QDPort *p = live(port);
	if (p) p->txFace = (Style) face;
}

// ---------------------------------------------------------------- regions

// The clip region of a port that never had one is the widest region there is, as GetClip reports it.
RgnHandle GetPortClipRegion(CGrafPtr port, RgnHandle clipRgn)
{
	struct QDPort *p = live(port);
	if (!p || !clipRgn)
		return clipRgn;
	if (p->clipRgn)
		CopyRgn(p->clipRgn, clipRgn);
	else
		SetRectRgn(clipRgn, -32767, -32767, 32767, 32767);
	return clipRgn;
}

RgnHandle GetPortVisibleRegion(CGrafPtr port, RgnHandle visRgn)
{
	struct QDPort *p = live(port);
	if (p && visRgn && p->visRgn)
		CopyRgn(p->visRgn, visRgn);
	return visRgn;
}

void SetPortClipRegion(CGrafPtr port, RgnHandle clipRgn)
{
	struct QDPort *p = live(port);
	if (p && clipRgn)
		QDPortSetClip(p, clipRgn);
}

void SetPortVisibleRegion(CGrafPtr port, RgnHandle visRgn)
{
	struct QDPort *p = live(port);
	if (!p || !visRgn)
		return;
	if (!p->visRgn)
		p->visRgn = NewRgn();
	if (p->visRgn)
		CopyRgn(visRgn, p->visRgn);
}

void QDPortResetVisible(struct QDPort *port)
{
	if (port->visRgn)
		RectRgn(port->visRgn, &port->portRect);
}

// ---------------------------------------------------------------- port rectangle

// Moves the origin of the local coordinate system: what was drawn stays where it is, so the port rectangle and the
// bounds of the pixels move together, and so does the visible region. QUIRK: the clip region does not move
// with the origin, although it is in local coordinates. Not documented. Evidence: black-box observation on
// Mac OS X 10.14.4 (tier 2): ClipRect(1,1,9,9) then SetOrigin(10,20) leaves the clip region at 1,1,9,9.
// Test: tests/src/qd_port_state.c (set_origin_leaves_the_clip_region)
void QDPortMoveOrigin(struct QDPort *port, short dh, short dv)
{
	OffsetRect(&port->portRect, dh, dv);
	OffsetRect(&port->pixMap.bounds, dh, dv);
	if (port->visRgn)
		OffsetRgn(port->visRgn, dh, dv);
	if (port->dirtyRgn)
		OffsetRgn(port->dirtyRgn, dh, dv);
	QDPortSyncBitMapView(port); // (the BitMap of a GrafPort window follows the bounds)
}

void SetOrigin(short h, short v)
{
	struct QDPort *p = QDPortCurrent();
	if (!p)
		return;
	QDPortMoveOrigin(p, (short) (h - p->portRect.left), (short) (v - p->portRect.top));
}

// Places the port rectangle at a position on the screen (global coordinates). The pixels are what the position is
// kept in: their bounds are at the port rectangle's top left minus that position, so that local to global is the
// difference. For a graphics world that has no place on the screen this moves its pixels out from under the local
// coordinates that were drawable: nothing is drawn until MovePortTo(0, 0) (observed black-box on Mac OS X 10.14.4).
void MovePortTo(short leftGlobal, short topGlobal)
{
	struct QDPort *p = QDPortCurrent();
	if (!p)
		return;
	short width = (short) (p->pixMap.bounds.right - p->pixMap.bounds.left);
	short height = (short) (p->pixMap.bounds.bottom - p->pixMap.bounds.top);
	p->globalOrigin.h = leftGlobal;
	p->globalOrigin.v = topGlobal;
	p->pixMap.bounds.left = (short) (p->portRect.left - leftGlobal);
	p->pixMap.bounds.top = (short) (p->portRect.top - topGlobal);
	p->pixMap.bounds.right = (short) (p->pixMap.bounds.left + width);
	p->pixMap.bounds.bottom = (short) (p->pixMap.bounds.top + height);
	QDPortSyncBitMapView(p);
}

// Only the port rectangle changes: neither the visible region nor the drawable area do (observed black-box, tests/src/qd_port_state.c).
void PortSize(short width, short height)
{
	struct QDPort *p = QDPortCurrent();
	if (!p)
		return;
	p->portRect.right = (short) (p->portRect.left + width);
	p->portRect.bottom = (short) (p->portRect.top + height);
}

void SetPortBounds(CGrafPtr port, const Rect *rect)
{
	struct QDPort *p = live(port);
	if (p && rect)
		p->portRect = *rect;
}

// ---------------------------------------------------------------- the state of the port

Boolean IsPortColor(CGrafPtr port)
{
	return live(port) != NULL; // every port here is a color port
}

Boolean IsPortOffscreen(CGrafPtr port)
{
	struct QDPort *p = live(port);
	return p != NULL && !p->isWindowPort;
}

Boolean IsPortRegionBeingDefined(CGrafPtr port)
{
	struct QDPort *p = live(port);
	return p != NULL && p->rgnSave != NULL;
}

Boolean IsPortPolyBeingDefined(CGrafPtr port)
{
	struct QDPort *p = live(port);
	return p != NULL && p->polySave != NULL;
}

// The pen visibility is the level HidePen and ShowPen keep: the pen draws when it is zero or more
short GetPortPenVisibility(CGrafPtr port)
{
	struct QDPort *p = live(port);
	return p ? p->penVis : 0;
}

void SetPortOpColor(CGrafPtr port, const RGBColor *opColor)
{
	struct QDPort *p = live(port);
	if (p && opColor) p->opColor = *opColor;
}

void SetPortTextMode(CGrafPtr port, short mode)
{
	struct QDPort *p = live(port);
	if (p) p->txMode = mode;
}

// Whether the pointer is a port that is alive (not disposed of)
Boolean IsValidPort(CGrafPtr port)
{
	return live(port) != NULL;
}

// A port without a clip region has a clip of the widest region: it is not empty and does not limit a region
Boolean IsPortClipRegionEmpty(CGrafPtr port)
{
	struct QDPort *p = live(port);
	return p != NULL && p->clipRgn != NULL && EmptyRgn(p->clipRgn);
}

Boolean IsPortVisibleRegionEmpty(CGrafPtr port)
{
	struct QDPort *p = live(port);
	return p != NULL && p->visRgn != NULL && EmptyRgn(p->visRgn);
}

void SectRegionWithPortClipRegion(CGrafPtr port, RgnHandle ioRegion)
{
	struct QDPort *p = live(port);
	if (p && ioRegion && p->clipRgn)
		SectRgn(ioRegion, p->clipRgn, ioRegion);
}

void SectRegionWithPortVisibleRegion(CGrafPtr port, RgnHandle ioRegion)
{
	struct QDPort *p = live(port);
	if (p && ioRegion && p->visRgn)
		SectRgn(ioRegion, p->visRgn, ioRegion);
}

// ---------------------------------------------------------------- buffering

// The ports of windows are buffered (what is drawn reaches the screen when the port is flushed).
Boolean QDIsPortBuffered(CGrafPtr port)
{
	struct QDPort *p = live(port);
	return p != NULL && p->isWindowPort;
}

Boolean QDIsPortBufferDirty(CGrafPtr port)
{
	struct QDPort *p = live(port);
	return p != NULL && p->dirtyRgn != NULL && !EmptyRgn(p->dirtyRgn);
}

OSStatus QDGetDirtyRegion(CGrafPtr port, RgnHandle rgn)
{
	struct QDPort *p = live(port);
	if (!p || !rgn)
		return paramErr;
	if (p->dirtyRgn)
		CopyRgn(p->dirtyRgn, rgn);
	else
		SetEmptyRgn(rgn);
	return noErr;
}

OSStatus QDSetDirtyRegion(CGrafPtr port, RgnHandle rgn)
{
	struct QDPort *p = live(port);
	// QUIRK: a port that is not buffered refuses a dirty region with paramErr (observed on Mac OS X 10.14.4, tier 2).
	// Test: tests/src/qd_port_state.c (dirty_region_of_an_unbuffered_port)
	if (!p || !rgn || !p->isWindowPort)
		return paramErr;
	if (!p->dirtyRgn)
		p->dirtyRgn = NewRgn();
	if (!p->dirtyRgn)
		return memFullErr;
	CopyRgn(rgn, p->dirtyRgn);
	return noErr;
}

OSStatus QDAddRegionToDirtyRegion(CGrafPtr inPort, RgnHandle inRegion)
{
	struct QDPort *p = live(inPort);
	if (!p || !p->isWindowPort || !inRegion)
		return paramErr;
	RgnHandle dirty = p->dirtyRgn ? p->dirtyRgn : NewRgn();
	if (!dirty)
		return memFullErr;
	OSStatus status = QDUnionRegionForPort(dirty, inRegion, dirty);
	if (status == noErr)
		p->dirtyRgn = dirty;
	else if (!p->dirtyRgn)
		DisposeRgn(dirty);
	return status;
}

OSStatus QDAddRectToDirtyRegion(CGrafPtr inPort, const Rect *inBounds)
{
	if (!QDIsPortBuffered(inPort) || !inBounds)
		return paramErr;
	RgnHandle region = NewRgn();
	if (!region)
		return memFullErr;
	RectRgn(region, inBounds);
	OSStatus status = QDAddRegionToDirtyRegion(inPort, region);
	DisposeRgn(region);
	return status;
}

// Tells QuickDraw that the port's pixels were changed by other means than QuickDraw calls: all of them count as
// changed since the last flush.
void PortChanged(GrafPtr port)
{
	struct QDPort *p = live(port);
	if (!p || !p->isWindowPort) // only the buffered ports keep track of what is to be flushed
		return;
	if (!p->dirtyRgn)
		p->dirtyRgn = NewRgn();
	if (p->dirtyRgn) {
		RgnHandle all = NewRgn();
		if (all) {
			RectRgn(all, &p->portRect);
			UnionRgn(p->dirtyRgn, all, p->dirtyRgn);
			DisposeRgn(all);
		}
	}
}

#endif /* !__LP64__ */
