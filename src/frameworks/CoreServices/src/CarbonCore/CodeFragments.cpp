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

#if defined(__ppc__)
// The PowerPC slice follows the Mac OS X 10.5 contract (Mac OS Runtime Architectures, chapter 3, "Calling the Code
// Fragment Manager"; Inside Macintosh: PowerPC System Software, chapter 3): the calls go to the loader that the
// program registered (CFMLoaderHook.h), and fail as a library or connection that does not exist if there is none.
// Test: tests/ppc-cfm/check_hook.c (the dispatch), tests/ppc-coreservices/code_fragments.c (this file, on a ppc guest)
#include "CFMLoaderHook.h"

static_assert(CFM_HOOK_PARAM_ERR == paramErr && CFM_HOOK_CONNECTION_ID_ERR == cfragConnectionIDErr
	&& CFM_HOOK_NO_SYMBOL_ERR == cfragNoSymbolErr && CFM_HOOK_NO_LIBRARY_ERR == cfragNoLibraryErr, "the hook's errors are MacErrors.h's");

OSErr GetSharedLibrary(ConstStr63Param libName, CFragArchitecture archType, CFragLoadOptions options,
	CFragConnectionID* connID, Ptr* mainAddr, Str255 errMessage)
{
	void* connection;
	OSErr err = __cfm_get_shared_library(libName, archType, options, &connection, errMessage);

	if (connID)
		*connID = static_cast<CFragConnectionID>(connection);
	if (mainAddr)
		*mainAddr = reinterpret_cast<Ptr>(kUnresolvedCFragSymbolAddress);
	return err;
}

OSErr FindSymbol(CFragConnectionID connID, ConstStr255Param symName, Ptr* symAddr, CFragSymbolClass* symClass)
{
	void* address;
	OSErr err = __cfm_find_symbol(connID, symName, &address, symClass);

	if (symAddr)
		*symAddr = static_cast<Ptr>(address);
	return err;
}
#elif !__LP64__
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
