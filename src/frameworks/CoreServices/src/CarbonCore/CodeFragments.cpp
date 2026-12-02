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

#include <CarbonCore/CodeFragments.h>
#include <CarbonCore/MacErrors.h>

#if !__LP64__
// QUIRK: GetSharedLibrary and FindSymbol answer unimpErr for any library and connection, with the
// error message string left empty and the connection ID, main address and symbol outputs not touched
// beyond that. Not documented in this form. Evidence: black-box observation on macOS 10.14.4 i386
// (tier 2), vd-upstream/mac-probes/rl1202-script-probe.c.
// Test: tests/src/code_fragments.c
OSErr GetSharedLibrary(ConstStr63Param libName, CFragArchitecture archType, CFragLoadOptions options,
	CFragConnectionID* connID, Ptr* mainAddr, Str255 errMessage)
{
	if (errMessage)
		errMessage[0] = 0;
	if (connID)
		*connID = nullptr;
	if (mainAddr)
		*mainAddr = nullptr;
	return unimpErr;
}

OSErr FindSymbol(CFragConnectionID connID, ConstStr255Param symName, Ptr* symAddr, CFragSymbolClass* symClass)
{
	return unimpErr;
}
#endif
