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

// The low-level Window Manager routines (Inside Macintosh: Macintosh Toolbox Essentials, "Window Manager", "Low-Level
// Routines") as CarbonLib exported them to Carbon applications. They are the routines of MacWindows.c that the classic layer calls.
#include <Carbon/Carbon.h>

#ifndef __LP64__

void _HIWindowCalcVis(WindowRef window);
void _HIWindowCalcVisBehind(WindowRef start, RgnHandle clobbered);
void _HIWindowPaintOne(WindowRef window, RgnHandle clobbered);
void _HIWindowPaintBehind(WindowRef start, RgnHandle clobbered);
void _HIWindowClipAbove(WindowRef window);
void _HIWindowSaveOld(WindowRef window);
void _HIWindowDrawNew(WindowRef window, Boolean update);

void CalcVis(WindowRef window)
{
	_HIWindowCalcVis(window);
}

void CalcVisBehind(WindowRef startWindow, RgnHandle clobberedRgn)
{
	_HIWindowCalcVisBehind(startWindow, clobberedRgn);
}

void PaintOne(WindowRef window, RgnHandle clobberedRgn)
{
	_HIWindowPaintOne(window, clobberedRgn);
}

void PaintBehind(WindowRef startWindow, RgnHandle clobberedRgn)
{
	_HIWindowPaintBehind(startWindow, clobberedRgn);
}

void ClipAbove(WindowRef window)
{
	_HIWindowClipAbove(window);
}

void SaveOld(WindowRef window)
{
	_HIWindowSaveOld(window);
}

void DrawNew(WindowRef window, Boolean update)
{
	_HIWindowDrawNew(window, update);
}

#endif
