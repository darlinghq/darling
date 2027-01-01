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
#include <CarbonCore/Files.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdlib.h>
#include <string.h>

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

// The exports of a fragment prepared from a container, by an index from 0
OSErr CountSymbols(CFragConnectionID connID, long* symCount)
{
	int32_t count;
	OSErr err = __cfm_count_symbols(connID, symCount ? &count : nullptr);

	if (err == noErr)
		*symCount = count;
	return err;
}

OSErr GetIndSymbol(CFragConnectionID connID, long symIndex, Str255 symName, Ptr* symAddr, CFragSymbolClass* symClass)
{
	return __cfm_get_ind_symbol(connID, symIndex, symName, reinterpret_cast<void**>(symAddr), symClass);
}

OSErr GetMemFragment(void* memAddr, UInt32 length, ConstStr63Param fragName, CFragLoadOptions options, CFragConnectionID* connID,
	Ptr* mainAddr, Str255 errMessage)
{
	void* connection;
	void* main;
	OSErr err = __cfm_get_mem_fragment(memAddr, length, fragName, options, &connection, &main, errMessage);

	if (connID)
		*connID = static_cast<CFragConnectionID>(connection);
	if (mainAddr)
		*mainAddr = err == noErr && main ? static_cast<Ptr>(main) : reinterpret_cast<Ptr>(kUnresolvedCFragSymbolAddress);
	return err;
}

// The container is read from the data fork (length bytes from offset, or to the end of the file for kCFragGoesToEOF) and prepared like a
// container in memory, except that its initialization routine gets the disk locator; the loader keeps its own copy, so the buffer is
// released again.
OSErr GetDiskFragment(const FSSpec* fileSpec, UInt32 offset, UInt32 length, ConstStr63Param fragName, CFragLoadOptions options,
	CFragConnectionID* connID, Ptr* mainAddr, Str255 errMessage)
{
	FSRef ref;
	FSIORefNum fork;
	SInt64 size = 0;
	OSErr err;

	if (connID)
		*connID = nullptr;
	if (mainAddr)
		*mainAddr = reinterpret_cast<Ptr>(kUnresolvedCFragSymbolAddress);
	if (errMessage)
		errMessage[0] = 0;
	if (!fileSpec)
		return paramErr;
	if ((err = FSpMakeFSRef(fileSpec, &ref)) != noErr)
		return err;
	if ((err = FSOpenFork(&ref, 0, nullptr, fsRdPerm, &fork)) != noErr)
		return err;
	if ((err = FSGetForkSize(fork, &size)) != noErr || offset > size) {
		FSCloseFork(fork);
		return err != noErr ? err : eofErr;
	}
	if (length == kCFragGoesToEOF)
		length = static_cast<UInt32>(size - offset);
	else if (static_cast<SInt64>(offset) + length > size) {
		FSCloseFork(fork);
		return eofErr;
	}
	void* buffer = length ? malloc(length) : nullptr;
	ByteCount got = 0;

	if (!buffer) {
		FSCloseFork(fork);
		return length ? memFullErr : paramErr;
	}
	err = FSReadFork(fork, fsFromStart, offset, length, buffer, &got);
	FSCloseFork(fork);
	if (err == noErr || err == eofErr) {
		if (got != length)
			err = eofErr;
		else
		{
			void* connection;
			void* main;

			err = __cfm_get_disk_fragment(buffer, length, fileSpec, offset, fragName, options, &connection, &main, errMessage);
			if (connID)
				*connID = static_cast<CFragConnectionID>(connection);
			if (mainAddr)
				*mainAddr = err == noErr && main ? static_cast<Ptr>(main) : reinterpret_cast<Ptr>(kUnresolvedCFragSymbolAddress);
		}
	}
	free(buffer);
	return err;
}

OSErr CloseConnection(CFragConnectionID* connID)
{
	OSErr err;

	if (!connID)
		return paramErr;
	err = __cfm_close_connection(*connID);
	if (err == noErr)
		*connID = nullptr;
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

// The i386 slice has no PEF loader: like GetSharedLibrary and FindSymbol, the three calls answer unimpErr (inference from those two; the
// new calls were not observed on macOS).
OSErr GetMemFragment(void* memAddr, UInt32 length, ConstStr63Param fragName, CFragLoadOptions options, CFragConnectionID* connID,
	Ptr* mainAddr, Str255 errMessage)
{
	if (errMessage)
		errMessage[0] = 0;
	if (connID)
		*connID = nullptr;
	if (mainAddr)
		*mainAddr = nullptr;
	return unimpErr;
}

OSErr GetDiskFragment(const struct FSSpec* fileSpec, UInt32 offset, UInt32 length, ConstStr63Param fragName, CFragLoadOptions options,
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

OSErr CloseConnection(CFragConnectionID* connID)
{
	return unimpErr;
}

OSErr CountSymbols(CFragConnectionID connID, long* symCount)
{
	return unimpErr;
}

OSErr GetIndSymbol(CFragConnectionID connID, long symIndex, Str255 symName, Ptr* symAddr, CFragSymbolClass* symClass)
{
	return unimpErr;
}
#endif

#if !__LP64__
OSErr ConvertBundlePreLocator(CFragSystem7LocatorPtr initBlockLocator)
{
	if (!initBlockLocator || initBlockLocator->where != kCFBundlePreCFragLocator || !initBlockLocator->u.onDisk.fileSpec)
		return paramErr;
	// The pre-locator describes a bundle with the disk locator's file specification.
	CFragSystem7DiskFlatLocator prior = initBlockLocator->u.onDisk;
	FSRef ref;
	OSErr error = FSpMakeFSRef(prior.fileSpec, &ref);
	if (error)
		return error;
	UInt8 path[4096];
	OSStatus pathError = FSRefMakePath(&ref, path, sizeof(path));
	if (pathError != noErr)
		return pathError;
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr, path, strlen((const char*) path), true);
	if (!url)
		return fnfErr;
	CFBundleRef bundle = CFBundleCreate(nullptr, url);
	CFRelease(url);
	if (!bundle)
		return cfragNoLibraryErr;
	initBlockLocator->where = kCFBundleCFragLocator;
	initBlockLocator->u.inBundle = {bundle, prior.offset, prior.length};
	return noErr;
}
#endif
