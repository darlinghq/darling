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

// The bodies of the input event messages (WKR_MSG_INPUT_MOUSE, _SCROLL, _KEY), one structure and
// one encoder and decoder each. The structures are not sent as is: see WKRProtocol.h.

#ifndef WKR_INPUT_WIRE_H
#define WKR_INPUT_WIRE_H

#include "WKRWire.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WKRMouseInput {
	uint32_t type;
	double x;
	double y;
	uint32_t modifiers;
	double timestamp;
	uint32_t clickCount;
	uint32_t button;
	double pressure;
	double deltaX;
	double deltaY;
} WKRMouseInput;

typedef struct WKRScrollInput {
	double x;
	double y;
	uint32_t modifiers;
	double timestamp;
	double deltaX;
	double deltaY;
	double scrollingDeltaX;
	double scrollingDeltaY;
	uint32_t precise;
	uint32_t phase;
	uint32_t momentumPhase;
} WKRScrollInput;

typedef struct WKRKeyInput {
	uint32_t type;
	uint32_t modifiers;
	double timestamp;
	uint32_t keyCode;
	uint32_t isARepeat;
	// UTF-8 or NULL (flags changed). After decoding they are malloc'ed: see WKRKeyInputFree.
	char* characters;
	char* charactersIgnoringModifiers;
} WKRKeyInput;

void WKRWriteMouseInput(WKRWriter* w, const WKRMouseInput* input);
void WKRWriteScrollInput(WKRWriter* w, const WKRScrollInput* input);
void WKRWriteKeyInput(WKRWriter* w, const WKRKeyInput* input);

// Return 0 when the body is malformed.
int WKRReadMouseInput(WKRReader* r, WKRMouseInput* input);
int WKRReadScrollInput(WKRReader* r, WKRScrollInput* input);
int WKRReadKeyInput(WKRReader* r, WKRKeyInput* input);
void WKRKeyInputFree(WKRKeyInput* input);

#ifdef __cplusplus
}
#endif

#endif
