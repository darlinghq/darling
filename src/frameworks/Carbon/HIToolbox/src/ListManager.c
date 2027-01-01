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

// The List Manager (32-bit only): lists of cells of data in a window, drawn by a list definition (the standard one
// shows text) with scroll bars that are controls of the window. The list record is the one the program sees: a
// handle to a ListRec whose fields (rView, visible, dataBounds, selFlags, ...) programs read and write
// directly, and whose cell array holds, for each cell in row order, the offset of its data in the data handle;
// the high bit of an offset says the cell is selected. The data of a list is limited to 32000 bytes, as the
// offsets are 16 bits wide.

#ifndef __LP64__

#include <HIToolbox/Lists.h>
#include <HIToolbox/Controls.h>
#include <HIToolbox/ControlDefinitions.h>
#include <HIToolbox/MacWindows.h>
#include <HIToolbox/Events.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/MacRecordHeap.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <unistd.h>
#include "HIToolboxPrivate.h"
#include "HIToolboxInternal.h"

enum
{
	kScrollBarWidth = 15,
	kSelectedBit = 0x8000,
	kMaxDataSize = 32000,
};

// The low-memory globals the list definitions use to hilite
static UInt8 g_hiliteMode = 0x80;
static RGBColor g_hiliteRGB = { 0x6666, 0x9999, 0xFFFF };

UInt8 LMGetHiliteMode(void)
{
	return g_hiliteMode;
}

void LMSetHiliteMode(UInt8 value)
{
	g_hiliteMode = value;
}

void LMGetHiliteRGB(RGBColor* hiliteRGBValue)
{
	if (hiliteRGBValue)
		*hiliteRGBValue = g_hiliteRGB;
}

void LMSetHiliteRGB(const RGBColor* hiliteRGBValue)
{
	if (hiliteRGBValue)
		g_hiliteRGB = *hiliteRGBValue;
}

#pragma mark Universal procedure pointers

ListClickLoopUPP NewListClickLoopUPP(ListClickLoopProcPtr userRoutine) { return userRoutine; }
void DisposeListClickLoopUPP(ListClickLoopUPP userUPP) { }
Boolean InvokeListClickLoopUPP(ListClickLoopUPP userUPP) { return (*_MixedModeCallableProc(userUPP))(); }
ListDefUPP NewListDefUPP(ListDefProcPtr userRoutine) { return userRoutine; }
void DisposeListDefUPP(ListDefUPP userUPP) { }
void InvokeListDefUPP(short message, Boolean selected, Rect* cellRect, Cell theCell, short dataOffset, short dataLen, ListHandle theList, ListDefUPP userUPP)
{
	(*_MixedModeCallableProc(userUPP))(message, selected, cellRect, theCell, dataOffset, dataLen, theList);
}
ListSearchUPP NewListSearchUPP(ListSearchProcPtr userRoutine) { return userRoutine; }
void DisposeListSearchUPP(ListSearchUPP userUPP) { }
short InvokeListSearchUPP(Ptr cellDataPtr, Ptr searchDataPtr, short cellDataLen, short searchDataLen, ListSearchUPP userUPP)
{
	return (*_MixedModeCallableProc(userUPP))(cellDataPtr, searchDataPtr, cellDataLen, searchDataLen);
}

#pragma mark Cells and their data

// What a list keeps besides its record: the kind of the list definition. A custom definition is the procedure
// that the handle in listDefProc points to; the standard one is a handle with no procedure.
typedef struct
{
	ListDefUPP proc;   // NULL: the standard text definition
} ListDefinition;

static ListRec* rec(ListHandle list)
{
	return *list;
}

// Resizes a handle; false when the memory could not be had
static bool setSize(Handle handle, long size)
{
	SetHandleSize(handle, size);
	return GetHandleSize(handle) == size;
}

// Resizes the list record, which a program dereferences and so lives in the heap of the records (MacRecordHeap.h)
static bool setListSize(ListHandle list, long size)
{
	return _RecordSetMMHandleSize((Handle) list, (size_t) size) == 0;
}

static short rowsOf(ListHandle list)
{
	return rec(list)->dataBounds.bottom - rec(list)->dataBounds.top;
}

static short columnsOf(ListHandle list)
{
	return rec(list)->dataBounds.right - rec(list)->dataBounds.left;
}

static long cellCount(ListHandle list)
{
	long rows = rowsOf(list), columns = columnsOf(list);

	return rows > 0 && columns > 0 ? rows * columns : 0;
}

static bool inData(ListHandle list, Cell cell)
{
	ListRec* l = rec(list);

	return cell.v >= l->dataBounds.top && cell.v < l->dataBounds.bottom && cell.h >= l->dataBounds.left && cell.h < l->dataBounds.right;
}

// The cell's place in the cell array, -1 for a cell that is not in the list
static long indexOf(ListHandle list, Cell cell)
{
	ListRec* l = rec(list);

	if (!inData(list, cell))
		return -1;
	return (long) (cell.v - l->dataBounds.top) * columnsOf(list) + (cell.h - l->dataBounds.left);
}

static Cell cellAt(ListHandle list, long index)
{
	ListRec* l = rec(list);
	long columns = columnsOf(list);

	return (Cell) { (short) (l->dataBounds.top + index / columns), (short) (l->dataBounds.left + index % columns) };
}

static short offsetAt(ListHandle list, long index)
{
	return (short) (rec(list)->cellArray[index] & ~kSelectedBit);
}

static bool selectedAt(ListHandle list, long index)
{
	return (rec(list)->cellArray[index] & kSelectedBit) != 0;
}

// Builds the cell array and the data of an empty grid of cells
static bool resizeCellArray(ListHandle list, long newCount)
{
	long size = (long) sizeof(ListRec) + newCount * (long) sizeof(short);

	if (!setListSize(list, size))
		return false;
	rec(list)->maxIndex = (short) (newCount * 2);
	return true;
}

// Replaces the data of the cell at the index with `length` bytes (of `data`, or none), keeping the selection
static bool replaceData(ListHandle list, long index, const void* data, long length, long keep)
{
	ListRec* l = rec(list);
	long count = cellCount(list);
	short start = offsetAt(list, index), end = offsetAt(list, index + 1);
	long oldLength = end - start, total = offsetAt(list, count);
	long newLength = keep + length;

	if (total - oldLength + newLength > kMaxDataSize)
		return false;
	if (newLength != oldLength)
	{
		if (!setSize((Handle) l->cells, total - oldLength + newLength + 1))
			return false;
		l = rec(list);
		char* base = *(char**) l->cells;

		// Moves what follows the cell, and then the offsets that follow it
		memmove(base + start + newLength, base + end, total - end);
		for (long i = index + 1; i <= count; i++)
			l->cellArray[i] = (short) ((l->cellArray[i] & kSelectedBit) | (offsetAt(list, i) - oldLength + newLength));
	}
	if (length > 0 && data)
		memcpy(*(char**) l->cells + start + keep, data, length);
	return true;
}

#pragma mark Geometry

static short visibleRows(ListHandle list)
{
	ListRec* l = rec(list);

	return l->cellSize.v > 0 ? (l->rView.bottom - l->rView.top) / l->cellSize.v : 0;
}

static short visibleColumns(ListHandle list)
{
	ListRec* l = rec(list);

	return l->cellSize.h > 0 ? (l->rView.right - l->rView.left) / l->cellSize.h : 0;
}

// The visible rectangle for the cell at the top left: the cells that are shown at least in part
static void setVisible(ListHandle list, short top, short left)
{
	ListRec* l = rec(list);
	short rows = rowsOf(list), columns = columnsOf(list);
	short lastTop = l->dataBounds.top + (rows > visibleRows(list) ? rows - visibleRows(list) : 0);
	short lastLeft = l->dataBounds.left + (columns > visibleColumns(list) ? columns - visibleColumns(list) : 0);

	if (top > lastTop)
		top = lastTop;
	if (top < l->dataBounds.top)
		top = l->dataBounds.top;
	if (left > lastLeft)
		left = lastLeft;
	if (left < l->dataBounds.left)
		left = l->dataBounds.left;
	l->visible.top = top;
	l->visible.left = left;
	l->visible.bottom = l->cellSize.v > 0 ? top + (l->rView.bottom - l->rView.top + l->cellSize.v - 1) / l->cellSize.v : top;
	l->visible.right = l->cellSize.h > 0 ? left + (l->rView.right - l->rView.left + l->cellSize.h - 1) / l->cellSize.h : left;
	// QUIRK: the visible rectangle is not cut off at the data bounds: with fewer cells than fit, or a view that
	// ends in the middle of the last cell, bottom and right are past the data. Not documented. Evidence:
	// black-box observation on Mojave 10.14.4 i386 (tier 2: 10 rows in a view of 6 cells gave bottom 6, and
	// scrolled to the end bottom was 11). Test: test_create and test_selection_and_scrolling in
	// tests/src/classic_list_manager.c
}

static void updateScrollBars(ListHandle list)
{
	ListRec* l = rec(list);

	if (l->vScroll)
	{
		short rows = rowsOf(list), maximum = rows > visibleRows(list) ? rows - visibleRows(list) : 0;

		SetControlMaximum(l->vScroll, maximum);
		SetControlValue(l->vScroll, l->visible.top - l->dataBounds.top);
		HiliteControl(l->vScroll, (l->lActive && maximum > 0) ? 0 : 255);
	}
	if (l->hScroll)
	{
		short columns = columnsOf(list), maximum = columns > visibleColumns(list) ? columns - visibleColumns(list) : 0;

		SetControlMaximum(l->hScroll, maximum);
		SetControlValue(l->hScroll, l->visible.left - l->dataBounds.left);
		HiliteControl(l->hScroll, (l->lActive && maximum > 0) ? 0 : 255);
	}
}

void LRect(Rect* cellRect, Cell theCell, ListHandle lHandle)
{
	ListRec* l = rec(lHandle);

	if (!cellRect)
		return;
	// QUIRK: the rectangle is worked out for any cell, also one outside the data bounds (and above or left of the
	// visible ones). Not documented. Evidence: black-box observation on Mojave 10.14.4 i386 (tier 2: cells
	// 3 and 7 of a list of 3 rows, row -1 and column 1 of a one-column list). Test: test_selection_and_scrolling
	// in tests/src/classic_list_manager.c
	cellRect->left = l->rView.left + (theCell.h - l->visible.left) * l->cellSize.h;
	cellRect->top = l->rView.top + (theCell.v - l->visible.top) * l->cellSize.v;
	cellRect->right = cellRect->left + l->cellSize.h;
	cellRect->bottom = cellRect->top + l->cellSize.v;
}

#pragma mark Drawing

static bool isVisible(ListHandle list, Cell cell)
{
	ListRec* l = rec(list);

	return inData(list, cell) && cell.v >= l->visible.top && cell.v < l->visible.bottom && cell.h >= l->visible.left && cell.h < l->visible.right;
}

// The standard definition: the text of the cell, hilited (inverted) when selected, outlined when the list is inactive
static void standardDefinition(short message, Boolean selected, Rect* cellRect, Cell cell, short offset, short length, ListHandle list)
{
	ListRec* l = rec(list);

	switch (message)
	{
		case lInitMsg:
		case lCloseMsg:
			break;
		case lDrawMsg:
			EraseRect(cellRect);
			if (length > 0)
			{
				FontInfo info;

				GetFontInfo(&info);
				MoveTo(cellRect->left + l->indent.h, cellRect->top + l->indent.v);
				DrawText(*(char**) l->cells, offset, length);
			}
			// fall through to the hilite of a selected cell
		case lHiliteMsg:
			if (message == lHiliteMsg || selected)
			{
				if (message == lDrawMsg && !selected)
					break;
				if (l->lActive)
					InvertRect(cellRect);
				else if (message == lDrawMsg)
					FrameRect(cellRect);
				else
					InvertRect(cellRect);
			}
			break;
	}
}

// The standard definition for the classic environment's 'LDEF' 0 (the System's standard list definition, which the list definition of a 68k program
// may call): internal, not in a public header (only the classic layer looks it up by name)
void _HIListStandardDefinition(short message, Boolean selected, Rect* cellRect, Cell cell, short offset, short length, ListHandle list)
{
	standardDefinition(message, selected, cellRect, cell, offset, length, list);
}

static void callDefinition(ListHandle list, short message, Cell cell)
{
	ListRec* l = rec(list);
	long index = indexOf(list, cell);
	Rect rect;
	short offset = 0, length = 0;
	Boolean selected = false;
	ListDefinition* definition = l->listDefProc ? (ListDefinition*) *l->listDefProc : NULL;

	LRect(&rect, cell, list);
	if (index >= 0)
	{
		offset = offsetAt(list, index);
		length = offsetAt(list, index + 1) - offset;
		selected = selectedAt(list, index);
	}
	if (definition && definition->proc)
		(*_MixedModeCallableProc(definition->proc))(message, selected, &rect, cell, offset, length, list);
	else
		standardDefinition(message, selected, &rect, cell, offset, length, list);
}

// Draws with the port and the clip of the list: the view rectangle
static void beginDrawing(ListHandle list, GrafPtr* savedPort, RgnHandle* savedClip)
{
	ListRec* l = rec(list);

	GetPort(savedPort);
	SetPort(_HIAddressFromProgram(l->port));
	*savedClip = NewRgn();
	GetClip(*savedClip);
	ClipRect(&l->rView);
}

static void endDrawing(GrafPtr savedPort, RgnHandle savedClip)
{
	SetClip(savedClip);
	DisposeRgn(savedClip);
	SetPort(savedPort);
}

void LDraw(Cell theCell, ListHandle lHandle)
{
	GrafPtr port;
	RgnHandle clip;

	if (!isVisible(lHandle, theCell))
		return;
	beginDrawing(lHandle, &port, &clip);
	callDefinition(lHandle, lDrawMsg, theCell);
	endDrawing(port, clip);
}

static void drawAutomatically(ListHandle list, Cell cell)
{
	if (!(rec(list)->listFlags & lDrawingModeOff))
		LDraw(cell, list);
}

static void redrawView(ListHandle list)
{
	ListRec* l = rec(list);
	GrafPtr port;
	RgnHandle clip;

	if (l->listFlags & lDrawingModeOff)
		return;
	beginDrawing(list, &port, &clip);
	EraseRect(&l->rView);
	for (short v = l->visible.top; v < l->visible.bottom && v < l->dataBounds.bottom; v++)
	{
		for (short h = l->visible.left; h < l->visible.right && h < l->dataBounds.right; h++)
			callDefinition(list, lDrawMsg, (Cell) { v, h });
	}
	endDrawing(port, clip);
}

void LUpdate(RgnHandle theRgn, ListHandle lHandle)
{
	ListRec* l = rec(lHandle);
	GrafPtr port;
	RgnHandle clip;
	Rect box;

	if (!theRgn)
		return;
	beginDrawing(lHandle, &port, &clip);
	for (short v = l->visible.top; v < l->visible.bottom && v < l->dataBounds.bottom; v++)
	{
		for (short h = l->visible.left; h < l->visible.right && h < l->dataBounds.right; h++)
		{
			Rect cellRect;

			LRect(&cellRect, (Cell) { v, h }, lHandle);
			if (RectInRgn(&cellRect, theRgn))
				callDefinition(lHandle, lDrawMsg, (Cell) { v, h });
		}
	}
	endDrawing(port, clip);
	// The scroll bars are drawn when the region touches them
	if (l->vScroll)
	{
		GetControlBounds(l->vScroll, &box);
		if (RectInRgn(&box, theRgn))
			Draw1Control(l->vScroll);
	}
	if (l->hScroll)
	{
		GetControlBounds(l->hScroll, &box);
		if (RectInRgn(&box, theRgn))
			Draw1Control(l->hScroll);
	}
}

void LSetDrawingMode(Boolean drawIt, ListHandle lHandle)
{
	ListRec* l = rec(lHandle);

	if (drawIt)
	{
		// QUIRK: turning the drawing back on does not redraw the cells. Not documented. Evidence: black-box
		// observation on Mojave 10.14.4 i386 (tier 2: the cell definition got no draw message). The program
		// updates the list itself. Test: test_custom_definition in tests/src/classic_list_manager.c
		l->listFlags &= ~lDrawingModeOff;
		updateScrollBars(lHandle);
	}
	else
		l->listFlags |= lDrawingModeOff;
}

void LActivate(Boolean act, ListHandle lHandle)
{
	ListRec* l = rec(lHandle);

	if (l->lActive == act)
		return;
	l->lActive = act;
	updateScrollBars(lHandle);
	// What is selected is shown the way of the new state
	for (long i = 0, count = cellCount(lHandle); i < count; i++)
	{
		Cell cell = cellAt(lHandle, i);

		if (selectedAt(lHandle, i) && isVisible(lHandle, cell))
			drawAutomatically(lHandle, cell);
	}
}

#pragma mark Scrolling

void LScroll(short dCols, short dRows, ListHandle lHandle)
{
	ListRec* l = rec(lHandle);
	Rect before = l->visible;

	setVisible(lHandle, l->visible.top + dRows, l->visible.left + dCols);
	l = rec(lHandle);
	if (memcmp(&before, &l->visible, sizeof(before)) == 0)
		return;
	updateScrollBars(lHandle);
	redrawView(lHandle);
}

void LAutoScroll(ListHandle lHandle)
{
	ListRec* l = rec(lHandle);
	Cell first = { l->dataBounds.top, l->dataBounds.left };
	long count = cellCount(lHandle);

	for (long i = 0; i < count; i++)
	{
		if (selectedAt(lHandle, i))
		{
			first = cellAt(lHandle, i);
			LScroll(first.h - l->visible.left, first.v - l->visible.top, lHandle);
			return;
		}
	}
}

#pragma mark Selection

void LSetSelect(Boolean setIt, Cell theCell, ListHandle lHandle)
{
	long index = indexOf(lHandle, theCell);

	if (index < 0)
		return;
	ListRec* l = rec(lHandle);

	if ((selectedAt(lHandle, index) != 0) == (setIt != 0))
		return;
	if (setIt)
		l->cellArray[index] |= kSelectedBit;
	else
		l->cellArray[index] &= ~kSelectedBit;
	if (isVisible(lHandle, theCell) && !(l->listFlags & lDrawingModeOff))
	{
		GrafPtr port;
		RgnHandle clip;

		beginDrawing(lHandle, &port, &clip);
		callDefinition(lHandle, lHiliteMsg, theCell);
		endDrawing(port, clip);
	}
}

Boolean LGetSelect(Boolean next, Cell* theCell, ListHandle lHandle)
{
	if (!theCell)
		return false;
	long index = indexOf(lHandle, *theCell);
	long count = cellCount(lHandle);

	if (!next)
		return index >= 0 && selectedAt(lHandle, index);
	if (index < 0)
		index = 0;
	for (; index < count; index++)
	{
		if (selectedAt(lHandle, index))
		{
			*theCell = cellAt(lHandle, index);
			return true;
		}
	}
	return false;
}

Boolean LNextCell(Boolean hNext, Boolean vNext, Cell* theCell, ListHandle lHandle)
{
	ListRec* l = rec(lHandle);

	if (!theCell)
		return false;
	if (hNext)
	{
		theCell->h++;
		if (theCell->h >= l->dataBounds.right)
		{
			if (!vNext)
				return false;
			theCell->h = l->dataBounds.left;
			theCell->v++;
		}
	}
	else if (vNext)
		theCell->v++;
	else
		return false;
	return inData(lHandle, *theCell);
}

Cell LLastClick(ListHandle lHandle)
{
	return rec(lHandle)->lastClick;
}

#pragma mark Cell data

void LGetCellDataLocation(short* offset, short* len, Cell theCell, ListHandle lHandle)
{
	long index = indexOf(lHandle, theCell);

	if (index < 0)
	{
		// QUIRK: a cell that is not in the list has offset -1 and length -1. Not documented. Evidence: black-box
		// observation on Mojave 10.14.4 i386 (tier 2: cells below, right of and above the data bounds).
		// Test: test_cell_data in tests/src/classic_list_manager.c
		if (offset)
			*offset = -1;
		if (len)
			*len = -1;
		return;
	}
	if (offset)
		*offset = offsetAt(lHandle, index);
	if (len)
		*len = offsetAt(lHandle, index + 1) - offsetAt(lHandle, index);
}

void LGetCell(void* dataPtr, short* dataLen, Cell theCell, ListHandle lHandle)
{
	long index = indexOf(lHandle, theCell);

	if (!dataLen)
		return;
	if (index < 0)
	{
		*dataLen = 0;
		return;
	}

	short offset = offsetAt(lHandle, index), length = offsetAt(lHandle, index + 1) - offset;

	if (length > *dataLen)
		length = *dataLen;
	if (dataPtr && length > 0)
		memcpy(dataPtr, *(char**) rec(lHandle)->cells + offset, length);
	*dataLen = length;
}

void LSetCell(const void* dataPtr, short dataLen, Cell theCell, ListHandle lHandle)
{
	long index = indexOf(lHandle, theCell);

	if (index < 0 || dataLen < 0)
		return;
	if (replaceData(lHandle, index, dataPtr, dataLen, 0))
		drawAutomatically(lHandle, theCell);
}

void LAddToCell(const void* dataPtr, short dataLen, Cell theCell, ListHandle lHandle)
{
	long index = indexOf(lHandle, theCell);

	if (index < 0 || dataLen < 0)
		return;

	short length = offsetAt(lHandle, index + 1) - offsetAt(lHandle, index);

	if (replaceData(lHandle, index, dataPtr, dataLen, length))
	{
		// The new data goes behind the old: replaceData() placed it at start + keep
		drawAutomatically(lHandle, theCell);
	}
}

void LClrCell(Cell theCell, ListHandle lHandle)
{
	long index = indexOf(lHandle, theCell);

	if (index < 0)
		return;
	if (replaceData(lHandle, index, NULL, 0, 0))
		drawAutomatically(lHandle, theCell);
}

#pragma mark Rows and columns

// Inserts `count` empty cells in a row-major grid at the place of a new row or column
static short addLine(ListHandle list, short count, short after, bool row)
{
	ListRec* l = rec(list);
	short rows = rowsOf(list), columns = columnsOf(list);
	short first = row ? l->dataBounds.top : l->dataBounds.left, last = row ? l->dataBounds.bottom : l->dataBounds.right;

	if (count <= 0)
		return after;
	// The new lines come after `after`, within the list (or at either end)
	if (after < first)
		after = first - 1;
	if (after >= last)
		after = last - 1;

	short newRows = row ? rows + count : rows, newColumns = row ? columns : columns + count;
	long oldCount = cellCount(list), newCount = (long) newRows * newColumns;

	if (newCount * 2 + sizeof(ListRec) > 60000)
		return after;

	// Rebuild the cell array in the new shape, keeping the data and the selection of the old cells
	short* oldArray = malloc((oldCount + 1) * sizeof(short));

	if (!oldArray)
		return after;
	memcpy(oldArray, l->cellArray, (oldCount + 1) * sizeof(short));
	if (!resizeCellArray(list, newCount))
	{
		free(oldArray);
		return after;
	}
	l = rec(list);
	if (row)
		l->dataBounds.bottom += count;
	else
		l->dataBounds.right += count;

	// First the selection of the cells that were there; the offsets are made below
	for (long i = 0; i < newCount; i++)
	{
		short r = i / newColumns, c = i % newColumns;
		long oldIndex = -1;

		if (row)
		{
			short line = l->dataBounds.top + r;

			if (line <= after)
				oldIndex = (long) r * columns + c;
			else if (line >= after + 1 + count)
				oldIndex = (long) (r - count) * columns + c;
		}
		else
		{
			short line = l->dataBounds.left + c;

			if (line <= after)
				oldIndex = (long) r * columns + c;
			else if (line >= after + 1 + count)
				oldIndex = (long) r * columns + (c - count);
		}
		l->cellArray[i] = (short) (oldIndex >= 0 ? (oldArray[oldIndex] & kSelectedBit) : 0);
	}
	// Offsets of the cells are recomputed from the lengths of the old cells in the new order
	{
		long total = oldCount ? (oldArray[oldCount] & ~kSelectedBit) : 0;
		char* old = malloc(total + 1);
		char* base = *(char**) l->cells;
		long position = 0;

		if (old)
		{
			memcpy(old, base, total);
			for (long i = 0; i < newCount; i++)
			{
				short r = i / newColumns, c = i % newColumns;
				long oldIndex = -1;
				short line = row ? l->dataBounds.top + r : l->dataBounds.left + c;

				if (line <= after)
					oldIndex = (long) r * columns + c;
				else if (line >= after + 1 + count)
					oldIndex = row ? (long) (r - count) * columns + c : (long) r * columns + (c - count);

				short selected = (short) (l->cellArray[i] & kSelectedBit);
				long length = 0;

				if (oldIndex >= 0)
				{
					short start = oldArray[oldIndex] & ~kSelectedBit, end = oldArray[oldIndex + 1] & ~kSelectedBit;

					length = end - start;
					memcpy(base + position, old + start, length);
				}
				l->cellArray[i] = (short) (selected | position);
				position += length;
			}
			l->cellArray[newCount] = (short) position;
			SetHandleSize((Handle) l->cells, position + 1);
			free(old);
		}
	}
	free(oldArray);
	return after + 1;
}

short LAddRow(short count, short rowNum, ListHandle lHandle)
{
	short result = addLine(lHandle, count, rowNum - 1, true);

	setVisible(lHandle, rec(lHandle)->visible.top, rec(lHandle)->visible.left);
	updateScrollBars(lHandle);
	redrawView(lHandle);
	return result;
}

short LAddColumn(short count, short colNum, ListHandle lHandle)
{
	short result = addLine(lHandle, count, colNum - 1, false);

	setVisible(lHandle, rec(lHandle)->visible.top, rec(lHandle)->visible.left);
	updateScrollBars(lHandle);
	redrawView(lHandle);
	return result;
}

static void deleteLines(ListHandle list, short count, short from, bool row)
{
	ListRec* l = rec(list);
	short rows = rowsOf(list), columns = columnsOf(list);
	short first = row ? l->dataBounds.top : l->dataBounds.left, lines = row ? rows : columns;

	if (count <= 0 || lines == 0)
		return;
	if (from < first)
		from = first;
	if (from >= first + lines)
		return;
	if (count > first + lines - from)
		count = first + lines - from;

	short newRows = row ? rows - count : rows, newColumns = row ? columns : columns - count;
	long oldCount = cellCount(list), newCount = (long) newRows * newColumns;
	long total = oldCount ? offsetAt(list, oldCount) : 0;
	short* oldArray = malloc((oldCount + 1) * sizeof(short));
	char* old = malloc(total + 1);

	if (!oldArray || !old)
	{
		free(oldArray);
		free(old);
		return;
	}
	memcpy(oldArray, l->cellArray, (oldCount + 1) * sizeof(short));
	memcpy(old, *(char**) l->cells, total);

	long position = 0;
	char* base = *(char**) l->cells;

	for (long i = 0; i < newCount; i++)
	{
		short r = newColumns ? i / newColumns : 0, c = newColumns ? i % newColumns : 0;
		long oldIndex;

		if (row)
			oldIndex = (long) (r + (r + l->dataBounds.top >= from ? count : 0)) * columns + c;
		else
			oldIndex = (long) r * columns + (c + (c + l->dataBounds.left >= from ? count : 0));

		short start = oldArray[oldIndex] & ~kSelectedBit, end = oldArray[oldIndex + 1] & ~kSelectedBit;

		memcpy(base + position, old + start, end - start);
		l->cellArray[i] = (short) ((oldArray[oldIndex] & kSelectedBit) | position);
		position += end - start;
	}
	l->cellArray[newCount] = (short) position;
	if (row)
		l->dataBounds.bottom -= count;
	else
		l->dataBounds.right -= count;
	free(old);
	free(oldArray);
	// The cell array keeps the longer record: only the handle of the data shrinks, which is harmless
	SetHandleSize((Handle) l->cells, position + 1);
	l->maxIndex = (short) (newCount * 2);
	_RecordSetMMHandleSize((Handle) list, sizeof(ListRec) + (size_t) newCount * sizeof(short));
}

void LDelRow(short count, short rowNum, ListHandle lHandle)
{
	// 0 deletes all the rows
	if (count == 0)
		count = rowsOf(lHandle);
	deleteLines(lHandle, count, rowNum, true);
	setVisible(lHandle, rec(lHandle)->visible.top, rec(lHandle)->visible.left);
	updateScrollBars(lHandle);
	redrawView(lHandle);
}

void LDelColumn(short count, short colNum, ListHandle lHandle)
{
	if (count == 0)
		count = columnsOf(lHandle);
	deleteLines(lHandle, count, colNum, false);
	setVisible(lHandle, rec(lHandle)->visible.top, rec(lHandle)->visible.left);
	updateScrollBars(lHandle);
	redrawView(lHandle);
}

#pragma mark Size

void LSize(short listWidth, short listHeight, ListHandle lHandle)
{
	ListRec* l = rec(lHandle);

	l->rView.right = l->rView.left + listWidth;
	l->rView.bottom = l->rView.top + listHeight;
	if (l->vScroll)
	{
		MoveControl(l->vScroll, l->rView.right, l->rView.top - 1);
		SizeControl(l->vScroll, kScrollBarWidth + 1, listHeight + 2);
	}
	if (l->hScroll)
	{
		MoveControl(l->hScroll, l->rView.left - 1, l->rView.bottom);
		SizeControl(l->hScroll, listWidth + 2, kScrollBarWidth + 1);
	}
	setVisible(lHandle, l->visible.top, l->visible.left);
	updateScrollBars(lHandle);
	redrawView(lHandle);
}

void LCellSize(Point cSize, ListHandle lHandle)
{
	ListRec* l = rec(lHandle);

	if (cSize.h <= 0 || cSize.v <= 0)
		return;
	l->cellSize = cSize;
	setVisible(lHandle, l->visible.top, l->visible.left);
	updateScrollBars(lHandle);
	redrawView(lHandle);
}

#pragma mark Creating and disposing

static ListHandle newList(const Rect* rView, const ListBounds* dataBounds, Point cSize, ListDefUPP custom, WindowRef window,
	Boolean drawIt, Boolean hasGrow, Boolean scrollHoriz, Boolean scrollVert)
{
	if (!rView || !dataBounds || !window)
		return NULL;

	long count = (long) (dataBounds->bottom - dataBounds->top) * (dataBounds->right - dataBounds->left);

	if (count < 0 || dataBounds->bottom < dataBounds->top || dataBounds->right < dataBounds->left)
		return NULL;

	// the record is what a program dereferences (the bounds, the cell size, the selection): it is made in the heap of the records
	ListHandle list = (ListHandle) _RecordNewMMHandle(sizeof(ListRec) + (size_t) count * sizeof(short));

	if (!list)
		return NULL;

	ListRec* l = rec(list);
	GrafPtr savedPort;
	FontInfo info;

	GetPort(&savedPort);
	SetPort(GetWindowPort(window));
	GetFontInfo(&info);

	l->rView = *rView;
	l->port = _HIAddressForProgram(GetWindowPort(window));  // the program's address of it: the record is the program's to read
	l->dataBounds = *dataBounds;
	l->maxIndex = (short) (count * 2);
	l->cells = (DataHandle) NewHandleClear(1);
	l->listDefProc = NewHandleClear(sizeof(ListDefinition));
	l->selFlags = 0;
	l->lActive = true;
	l->listFlags = drawIt ? 0 : lDrawingModeOff;
	l->lastClick = (Cell) { -1, -1 };
	if (!l->cells || !l->listDefProc)
	{
		if (l->cells)
			DisposeHandle((Handle) l->cells);
		if (l->listDefProc)
			DisposeHandle(l->listDefProc);
		_RecordDisposeMMHandle((Handle) list);
		SetPort(savedPort);
		return NULL;
	}
	((ListDefinition*) *l->listDefProc)->proc = custom;

	// The default size of a cell: the height of a line of text, and the width that makes the data columns fill the view
	if (cSize.h == 0 && cSize.v == 0)
	{
		short columns = dataBounds->right - dataBounds->left;

		cSize.v = info.ascent + info.descent + info.leading;
		cSize.h = columns > 0 ? (rView->right - rView->left) / columns : rView->right - rView->left;
	}
	if (cSize.h <= 0)
		cSize.h = rView->right - rView->left;
	if (cSize.v <= 0)
		cSize.v = 16;
	l->cellSize = cSize;
	l->indent = (Point) { info.ascent, 4 };
	l->indent = (Point) { info.ascent + (cSize.v - info.ascent - info.descent) / 2, 4 };

	// The scroll bars are just outside the view; room is left for the size box if asked
	if (scrollVert)
	{
		Rect bar = { rView->top - 1, rView->right, rView->bottom + 1 - (hasGrow && !scrollHoriz ? kScrollBarWidth : 0), rView->right + kScrollBarWidth + 1 };

		l->vScroll = NewControl(window, &bar, (ConstStr255Param) "", true, 0, 0, 0, kControlScrollBarProc, (SInt32) list);
	}
	if (scrollHoriz)
	{
		Rect bar = { rView->bottom, rView->left - 1, rView->bottom + kScrollBarWidth + 1, rView->right + 1 - (hasGrow && !scrollVert ? kScrollBarWidth : 0) };

		l->hScroll = NewControl(window, &bar, (ConstStr255Param) "", true, 0, 0, 0, kControlScrollBarProc, (SInt32) list);
	}
	setVisible(list, l->dataBounds.top, l->dataBounds.left);
	updateScrollBars(list);
	SetPort(savedPort);

	// The definition is told about its new list
	callDefinition(list, lInitMsg, (Cell) { 0, 0 });
	return list;
}

static HIClassicListDefLoader g_classicListLoader;

void _HISetClassicListDefinitions(HIClassicListDefLoader loader)
{
	g_classicListLoader = loader;
}

struct RegisteredListDef
{
	struct RegisteredListDef* next;
	SInt16 resourceID;
	ListDefUPP proc;
};

static struct RegisteredListDef* g_listDefinitions;

static struct RegisteredListDef* registeredListDef(SInt16 resourceID)
{
	for (struct RegisteredListDef* def = g_listDefinitions; def; def = def->next)
	{
		if (def->resourceID == resourceID)
			return def;
	}
	return NULL;
}

OSStatus RegisterListDefinition(SInt16 inResID, ListDefSpecPtr inDefSpec)
{
	if (!inDefSpec)
		return paramErr;
	if (inDefSpec->defType == kListDefUserProcType && !inDefSpec->u.userProc)
		return paramErr;
	if (inDefSpec->defType != kListDefUserProcType && inDefSpec->defType != kListDefStandardTextType)
		return unimpErr;

	struct RegisteredListDef* def = registeredListDef(inResID);

	if (!def)
	{
		def = malloc(sizeof(*def));
		if (!def)
			return memFullErr;
		def->next = g_listDefinitions;
		def->resourceID = inResID;
		g_listDefinitions = def;
	}
	def->proc = inDefSpec->defType == kListDefUserProcType ? inDefSpec->u.userProc : NULL;
	return noErr;
}

ListHandle LNew(const Rect* rView, const ListBounds* dataBounds, Point cSize, short theProc, WindowRef theWindow,
	Boolean drawIt, Boolean hasGrow, Boolean scrollHoriz, Boolean scrollVert)
{
	ListDefUPP custom = NULL;

	// A registered definition takes the place of the resource with that ID.
	struct RegisteredListDef* def = registeredListDef(theProc);

	if (def)
		custom = def->proc;
	else if (theProc != 0 && (!g_classicListLoader || !(custom = g_classicListLoader(theProc))))
		return NULL;
	return newList(rView, dataBounds, cSize, custom, theWindow, drawIt, hasGrow, scrollHoriz, scrollVert);
}

OSStatus CreateCustomList(const Rect* rView, const ListBounds* dataBounds, Point cellSize, const ListDefSpec* theSpec,
	WindowRef theWindow, Boolean drawIt, Boolean hasGrow, Boolean scrollHoriz, Boolean scrollVert, ListHandle* outList)
{
	if (!outList || !theSpec || !rView || !dataBounds || !theWindow)
		return paramErr;
	*outList = NULL;

	ListDefUPP custom = NULL;

	switch (theSpec->defType)
	{
		case kListDefUserProcType:
			if (!theSpec->u.userProc)
				return paramErr;
			custom = theSpec->u.userProc;
			break;
		case kListDefStandardTextType:
			break;
		default:
			// The standard icon list stores StandardIconListCellDataRec cells, which this list manager does not draw
			return unimpErr;
	}
	*outList = newList(rView, dataBounds, cellSize, custom, theWindow, drawIt, hasGrow, scrollHoriz, scrollVert);
	return *outList ? noErr : memFullErr;
}

void LDispose(ListHandle lHandle)
{
	if (!lHandle)
		return;

	ListRec* l = rec(lHandle);

	callDefinition(lHandle, lCloseMsg, (Cell) { 0, 0 });
	if (l->vScroll)
		DisposeControl(l->vScroll);
	if (l->hScroll)
		DisposeControl(l->hScroll);
	if (l->cells)
		DisposeHandle((Handle) l->cells);
	if (l->listDefProc)
		DisposeHandle(l->listDefProc);
	_RecordDisposeMMHandle((Handle) lHandle);
}

#pragma mark Search

static short defaultSearch(Ptr a, Ptr b, short aLen, short bLen)
{
	if (aLen != bLen)
		return aLen < bLen ? -1 : 1;
	for (short i = 0; i < aLen; i++)
	{
		int x = tolower((unsigned char) a[i]), y = tolower((unsigned char) b[i]);

		if (x != y)
			return x < y ? -1 : 1;
	}
	return 0;
}

Boolean LSearch(const void* dataPtr, short dataLen, ListSearchUPP searchProc, Cell* theCell, ListHandle lHandle)
{
	if (!theCell)
		return false;

	ListSearchUPP proc = searchProc ? _MixedModeCallableProc(searchProc) : defaultSearch;
	long count = cellCount(lHandle), index = indexOf(lHandle, *theCell);

	if (index < 0)
		index = 0;
	for (; index < count; index++)
	{
		short offset = offsetAt(lHandle, index), length = offsetAt(lHandle, index + 1) - offset;

		if (proc(*(char**) rec(lHandle)->cells + offset, (Ptr) dataPtr, length, dataLen) == 0)
		{
			*theCell = cellAt(lHandle, index);
			return true;
		}
	}
	return false;
}

#pragma mark Clicks

// Which cell is at a point of the view; false when it is below or right of the last cell
static bool cellOfPoint(ListHandle list, Point where, Cell* cell)
{
	ListRec* l = rec(list);

	if (l->cellSize.h <= 0 || l->cellSize.v <= 0)
		return false;
	short h = l->visible.left + (where.h - l->rView.left) / l->cellSize.h;
	short v = l->visible.top + (where.v - l->rView.top) / l->cellSize.v;

	if (where.h < l->rView.left)
		h = l->visible.left - 1;
	if (where.v < l->rView.top)
		v = l->visible.top - 1;
	*cell = (Cell) { v, h };
	return inData(list, *cell);
}

static void deselectAll(ListHandle list, const Cell* except)
{
	for (long i = 0, count = cellCount(list); i < count; i++)
	{
		Cell cell = cellAt(list, i);

		if (selectedAt(list, i) && !(except && except->v == cell.v && except->h == cell.h))
			LSetSelect(false, cell, list);
	}
}

static void scrollBarAction(ControlRef control, ControlPartCode part)
{
	ListHandle list = (ListHandle) GetControlReference(control);
	ListRec* l = rec(list);
	short step = 0;

	switch (part)
	{
		case kControlUpButtonPart:
			step = -1;
			break;
		case kControlDownButtonPart:
			step = 1;
			break;
		case kControlPageUpPart:
			step = -(control == l->vScroll ? (visibleRows(list) > 1 ? visibleRows(list) - 1 : 1) : (visibleColumns(list) > 1 ? visibleColumns(list) - 1 : 1));
			break;
		case kControlPageDownPart:
			step = control == l->vScroll ? (visibleRows(list) > 1 ? visibleRows(list) - 1 : 1) : (visibleColumns(list) > 1 ? visibleColumns(list) - 1 : 1);
			break;
		default:
			return;
	}
	if (control == l->vScroll)
		LScroll(0, step, list);
	else
		LScroll(step, 0, list);
}

Boolean LClick(Point pt, EventModifiers modifiers, ListHandle lHandle)
{
	ListRec* l = rec(lHandle);
	GrafPtr savedPort;

	GetPort(&savedPort);
	SetPort(_HIAddressFromProgram(l->port));
	l->mouseLoc = pt;

	// A click in a scroll bar
	if (!PtInRect(pt, &l->rView))
	{
		ControlRef control = NULL;
		ControlPartCode part = FindControl(pt, GetWindowFromPort(_HIAddressFromProgram(l->port)), &control);

		if (part && (control == l->vScroll || control == l->hScroll))
		{
			ControlActionUPP action = NewControlActionUPP(scrollBarAction);

			if (part == kControlIndicatorPart)
			{
				short before = GetControlValue(control);

				TrackControl(control, pt, NULL);
				if (GetControlValue(control) != before)
				{
					short value = GetControlValue(control);

					setVisible(lHandle, control == l->vScroll ? l->dataBounds.top + value : l->visible.top,
						control == l->hScroll ? l->dataBounds.left + value : l->visible.left);
					redrawView(lHandle);
				}
			}
			else
				TrackControl(control, pt, action);
			DisposeControlActionUPP(action);
		}
		SetPort(savedPort);
		return false;
	}

	Cell cell, anchor;
	bool onCell = cellOfPoint(lHandle, pt, &cell);
	bool shift = (modifiers & shiftKey) != 0, command = (modifiers & cmdKey) != 0;
	bool onlyOne = (l->selFlags & lOnlyOne) != 0;
	bool useSense = (l->selFlags & lUseSense) != 0;
	bool doubleClick = onCell && cell.v == l->lastClick.v && cell.h == l->lastClick.h && (long) TickCount() - l->clikTime <= (long) GetDblTime();

	l->clikTime = TickCount();
	l->clikLoc = pt;
	if (!onCell)
	{
		// A click below the last cell clears the selection, unless the click keeps it
		if (!shift && !command && !useSense)
			deselectAll(lHandle, NULL);
		SetPort(savedPort);
		return false;
	}
	anchor = l->lastClick.v >= 0 ? l->lastClick : cell;
	l->lastClick = cell;

	// What the click does with the selection: Shift extends it from the cell clicked before, Command toggles a cell
	bool setIt = true;

	if (useSense)
	{
		// The first cell clicked tells whether the drag selects or deselects
		long index = indexOf(lHandle, cell);

		setIt = index >= 0 && !selectedAt(lHandle, index);
	}
	else if (command && !onlyOne && !(l->selFlags & lNoDisjoint))
	{
		long index = indexOf(lHandle, cell);

		setIt = index >= 0 && !selectedAt(lHandle, index);
	}
	else if (shift && !onlyOne && !(l->selFlags & lNoExtend))
	{
		if (!(l->selFlags & lNoRect))
		{
			// The rectangle of cells between the cell clicked before and this one
			deselectAll(lHandle, NULL);
			for (short v = (anchor.v < cell.v ? anchor.v : cell.v); v <= (anchor.v < cell.v ? cell.v : anchor.v); v++)
			{
				for (short h = (anchor.h < cell.h ? anchor.h : cell.h); h <= (anchor.h < cell.h ? cell.h : anchor.h); h++)
					LSetSelect(true, (Cell) { v, h }, lHandle);
			}
		}
		else
			LSetSelect(true, cell, lHandle);
		SetPort(savedPort);
		return false;
	}
	else
		deselectAll(lHandle, &cell);
	LSetSelect(setIt, cell, lHandle);

	// Follow the mouse while the button is down: a list that allows several cells to be dragged over extends or moves the selection
	Cell last = cell;

	while (StillDown())
	{
		Point where;

		GetMouse(&where);
		l = rec(lHandle);
		if (l->lClickLoop && !(*_MixedModeCallableProc(l->lClickLoop))())
			break;
		// Dragging beyond the view scrolls it
		if (where.v < l->rView.top)
			LScroll(0, -1, lHandle);
		else if (where.v >= l->rView.bottom)
			LScroll(0, 1, lHandle);
		if (where.h < l->rView.left)
			LScroll(-1, 0, lHandle);
		else if (where.h >= l->rView.right)
			LScroll(1, 0, lHandle);

		Cell now;
		Point clamped = { where.v < l->rView.top ? l->rView.top : (where.v >= l->rView.bottom ? l->rView.bottom - 1 : where.v),
			where.h < l->rView.left ? l->rView.left : (where.h >= l->rView.right ? l->rView.right - 1 : where.h) };

		if (cellOfPoint(lHandle, clamped, &now) && (now.v != last.v || now.h != last.h))
		{
			if (onlyOne || !(l->selFlags & lExtendDrag))
			{
				// One cell: the selection follows the mouse
				if (!useSense && !command)
					LSetSelect(false, last, lHandle);
				LSetSelect(setIt, now, lHandle);
			}
			else
				LSetSelect(setIt, now, lHandle);
			last = now;
			l->lastClick = now;
		}
		usleep(10000);
	}
	rec(lHandle)->lastClick = cell;
	SetPort(savedPort);
	return doubleClick;
}

#pragma mark Accessors

Boolean GetListActive(ListHandle listHandle) { return rec(listHandle)->lActive; }
// The accessors that fill in a structure return the pointer they were given (the header of the Carbon List Manager
// has them so; a program that took the old prototype with a returned structure got garbage on macOS)
Point* GetListCellIndent(ListHandle listHandle, Point* indent) { if (indent) *indent = rec(listHandle)->indent; return indent; }
Point* GetListCellSize(ListHandle listHandle, Point* size) { if (size) *size = rec(listHandle)->cellSize; return size; }
Point* GetListClickLocation(ListHandle listHandle, Point* pt) { if (pt) *pt = rec(listHandle)->clikLoc; return pt; }
ListClickLoopUPP GetListClickLoop(ListHandle listHandle) { return rec(listHandle)->lClickLoop; }
SInt32 GetListClickTime(ListHandle listHandle) { return rec(listHandle)->clikTime; }
Rect* GetListDataBounds(ListHandle listHandle, Rect* bounds) { if (bounds) *bounds = rec(listHandle)->dataBounds; return bounds; }
DataHandle GetListDataHandle(ListHandle listHandle) { return rec(listHandle)->cells; }
Handle GetListDefinition(ListHandle listHandle) { return rec(listHandle)->listDefProc; }
OptionBits GetListFlags(ListHandle listHandle) { return (OptionBits) (UInt8) rec(listHandle)->listFlags; }
ControlRef GetListHorizontalScrollBar(ListHandle listHandle) { return rec(listHandle)->hScroll; }
Point* GetListMouseLocation(ListHandle listHandle, Point* loc) { if (loc) *loc = rec(listHandle)->mouseLoc; return loc; }
CGrafPtr GetListPort(ListHandle listHandle) { return rec(listHandle)->port; }
SInt32 GetListRefCon(ListHandle listHandle) { return rec(listHandle)->refCon; }
OptionBits GetListSelectionFlags(ListHandle listHandle) { return (OptionBits) (UInt8) rec(listHandle)->selFlags; }
Handle GetListUserHandle(ListHandle listHandle) { return rec(listHandle)->userHandle; }
ControlRef GetListVerticalScrollBar(ListHandle listHandle) { return rec(listHandle)->vScroll; }
Rect* GetListViewBounds(ListHandle listHandle, Rect* view) { if (view) *view = rec(listHandle)->rView; return view; }
ListBounds* GetListVisibleCells(ListHandle listHandle, ListBounds* visible) { if (visible) *visible = rec(listHandle)->visible; return visible; }

void SetListCellIndent(ListHandle listHandle, Point* indent) { if (indent) rec(listHandle)->indent = *indent; }
void SetListClickLoop(ListHandle listHandle, ListClickLoopUPP newClickLoop) { rec(listHandle)->lClickLoop = newClickLoop; }
void SetListClickTime(ListHandle listHandle, SInt32 time) { rec(listHandle)->clikTime = time; }
void SetListFlags(ListHandle listHandle, OptionBits listFlags) { rec(listHandle)->listFlags = (SInt8) listFlags; }
void SetListLastClick(ListHandle listHandle, Cell* lastClick) { if (lastClick) rec(listHandle)->lastClick = *lastClick; }
void SetListPort(ListHandle listHandle, CGrafPtr port) { rec(listHandle)->port = port; }
void SetListRefCon(ListHandle listHandle, SInt32 refCon) { rec(listHandle)->refCon = refCon; }
void SetListSelectionFlags(ListHandle listHandle, OptionBits selectionFlags) { rec(listHandle)->selFlags = (SInt8) selectionFlags; }
void SetListUserHandle(ListHandle listHandle, Handle userHandle) { rec(listHandle)->userHandle = userHandle; }

void SetListViewBounds(ListHandle listHandle, const Rect* view)
{
	if (!view)
		return;
	rec(listHandle)->rView = *view;
	setVisible(listHandle, rec(listHandle)->visible.top, rec(listHandle)->visible.left);
	updateScrollBars(listHandle);
}

#endif
