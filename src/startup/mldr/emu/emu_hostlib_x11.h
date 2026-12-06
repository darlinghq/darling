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

#ifndef _MLDR_EMU_HOSTLIB_X11_H_
#define _MLDR_EMU_HOSTLIB_X11_H_

#ifdef __cplusplus
extern "C" {
#endif

// The X11 selectors (emu_hostlib_x11.c) tell extension events apart by the event bases a display's server gave the
// extensions. A thunk of XOpenDisplay reports each display it opens, with the host's XQueryExtension, which is called
// here (not while converting an event: a conversion must not wait for the display's lock); XCloseDisplay forgets it.
void emu_hl_x11_display_opened(void* display, int (*query_extension)(void* display, const char* name, int* opcode,
	int* event, int* error));
void emu_hl_x11_display_closed(void* display);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_HOSTLIB_X11_H_
