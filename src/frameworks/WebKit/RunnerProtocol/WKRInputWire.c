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

#include "WKRInputWire.h"
#include <stdlib.h>

void WKRWriteMouseInput(WKRWriter* w, const WKRMouseInput* input)
{
	WKRWriteU32(w, input->type);
	WKRWriteF64(w, input->x);
	WKRWriteF64(w, input->y);
	WKRWriteU32(w, input->modifiers);
	WKRWriteF64(w, input->timestamp);
	WKRWriteU32(w, input->clickCount);
	WKRWriteU32(w, input->button);
	WKRWriteF64(w, input->pressure);
	WKRWriteF64(w, input->deltaX);
	WKRWriteF64(w, input->deltaY);
}

int WKRReadMouseInput(WKRReader* r, WKRMouseInput* input)
{
	input->type = WKRReadU32(r);
	input->x = WKRReadF64(r);
	input->y = WKRReadF64(r);
	input->modifiers = WKRReadU32(r);
	input->timestamp = WKRReadF64(r);
	input->clickCount = WKRReadU32(r);
	input->button = WKRReadU32(r);
	input->pressure = WKRReadF64(r);
	input->deltaX = WKRReadF64(r);
	input->deltaY = WKRReadF64(r);
	return !r->failed;
}

void WKRWriteScrollInput(WKRWriter* w, const WKRScrollInput* input)
{
	WKRWriteF64(w, input->x);
	WKRWriteF64(w, input->y);
	WKRWriteU32(w, input->modifiers);
	WKRWriteF64(w, input->timestamp);
	WKRWriteF64(w, input->deltaX);
	WKRWriteF64(w, input->deltaY);
	WKRWriteF64(w, input->scrollingDeltaX);
	WKRWriteF64(w, input->scrollingDeltaY);
	WKRWriteU32(w, input->precise);
	WKRWriteU32(w, input->phase);
	WKRWriteU32(w, input->momentumPhase);
}

int WKRReadScrollInput(WKRReader* r, WKRScrollInput* input)
{
	input->x = WKRReadF64(r);
	input->y = WKRReadF64(r);
	input->modifiers = WKRReadU32(r);
	input->timestamp = WKRReadF64(r);
	input->deltaX = WKRReadF64(r);
	input->deltaY = WKRReadF64(r);
	input->scrollingDeltaX = WKRReadF64(r);
	input->scrollingDeltaY = WKRReadF64(r);
	input->precise = WKRReadU32(r);
	input->phase = WKRReadU32(r);
	input->momentumPhase = WKRReadU32(r);
	return !r->failed;
}

void WKRWriteKeyInput(WKRWriter* w, const WKRKeyInput* input)
{
	WKRWriteU32(w, input->type);
	WKRWriteU32(w, input->modifiers);
	WKRWriteF64(w, input->timestamp);
	WKRWriteU32(w, input->keyCode);
	WKRWriteU32(w, input->isARepeat);
	WKRWriteCString(w, input->characters);
	WKRWriteCString(w, input->charactersIgnoringModifiers);
}

int WKRReadKeyInput(WKRReader* r, WKRKeyInput* input)
{
	input->type = WKRReadU32(r);
	input->modifiers = WKRReadU32(r);
	input->timestamp = WKRReadF64(r);
	input->keyCode = WKRReadU32(r);
	input->isARepeat = WKRReadU32(r);
	input->characters = WKRReadCStringCopy(r);
	input->charactersIgnoringModifiers = WKRReadCStringCopy(r);
	if (r->failed) {
		WKRKeyInputFree(input);
		return 0;
	}
	return 1;
}

void WKRKeyInputFree(WKRKeyInput* input)
{
	free(input->characters);
	free(input->charactersIgnoringModifiers);
	input->characters = NULL;
	input->charactersIgnoringModifiers = NULL;
}
