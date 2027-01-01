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

#ifndef _CS_CODEFRAGMENTS_H
#define _CS_CODEFRAGMENTS_H
#include <CoreServices/MacTypes.h>
#include <CoreFoundation/CFBundle.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
typedef OSType CFragArchitecture;
enum {
	kPowerPCCFragArch = 'pwpc',
	kMotorola68KCFragArch = 'm68k',
	kAnyCFragArch = 0x3F3F3F3F
};

typedef struct OpaqueCFragConnectionID* CFragConnectionID;
typedef OptionBits CFragLoadOptions;
enum {
	kReferenceCFrag = 0x0001,
	kFindCFrag = 0x0002,
	kPrivateCFragCopy = 0x0005
};

enum {
	kUnresolvedCFragSymbolAddress = 0
};

typedef UInt8 CFragSymbolClass;
enum {
	kCodeCFragSymbol = 0,
	kDataCFragSymbol = 1,
	kTVectorCFragSymbol = 2,
	kTOCCFragSymbol = 3,
	kGlueCFragSymbol = 4
};

// The Code Fragment Manager loads PEF fragments. The PowerPC slice answers through the loader that the program
// registers (LaunchCFMApp's); without one the calls fail as for a library or a connection that does not exist
// (cfragNoLibraryErr, cfragConnectionIDErr). The i386 slice has no PEF loader, so both calls report that the service
// is not implemented, as the Mac OS X releases that still ship the symbols do.
OSErr GetSharedLibrary(ConstStr63Param libName, CFragArchitecture archType, CFragLoadOptions options,
	CFragConnectionID* connID, Ptr* mainAddr, Str255 errMessage);
OSErr FindSymbol(CFragConnectionID connID, ConstStr255Param symName, Ptr* symAddr, CFragSymbolClass* symClass);
// Fragments that are not libraries of the system: a PEF container in memory, or in a file (the PowerPC slice only; the i386 slice answers
// unimpErr). A length of kCFragGoesToEOF (0) means to the end of the file.
enum { kCFragGoesToEOF = 0 };
struct FSSpec;
enum {
	kMemoryCFragLocator = 0, kDataForkCFragLocator = 1, kResourceCFragLocator = 2,
	kNamedFragmentCFragLocator = 4, kCFBundleCFragLocator = 5, kCFBundlePreCFragLocator = 6
};
#pragma pack(push, 2)
typedef struct CFragSystem7DiskFlatLocator {
	struct FSSpec* fileSpec;
	UInt32 offset, length;
} CFragSystem7DiskFlatLocator;
typedef struct CFragSystem7MemoryLocator {
	LogicalAddress address;
	UInt32 length;
	Boolean inPlace;
	UInt8 reservedA;
	UInt16 reservedB;
} CFragSystem7MemoryLocator;
typedef struct CFragSystem7SegmentedLocator {
	struct FSSpec* fileSpec;
	OSType rsrcType;
	SInt16 rsrcID;
	UInt16 reservedA;
} CFragSystem7SegmentedLocator;
typedef struct CFragCFBundleLocator {
	CFBundleRef fragmentBundle;
	UInt32 offset, length;
} CFragCFBundleLocator;
typedef struct CFragSystem7Locator {
	SInt32 where;
	union {
		CFragSystem7DiskFlatLocator onDisk;
		CFragSystem7MemoryLocator inMem;
		CFragSystem7SegmentedLocator inSegs;
		CFragCFBundleLocator inBundle;
	} u;
} CFragSystem7Locator, *CFragSystem7LocatorPtr;
#pragma pack(pop)
#if !__LP64__
OSErr ConvertBundlePreLocator(CFragSystem7LocatorPtr initBlockLocator);
#endif
OSErr GetMemFragment(void* memAddr, UInt32 length, ConstStr63Param fragName, CFragLoadOptions options, CFragConnectionID* connID,
	Ptr* mainAddr, Str255 errMessage);
OSErr GetDiskFragment(const struct FSSpec* fileSpec, UInt32 offset, UInt32 length, ConstStr63Param fragName, CFragLoadOptions options,
	CFragConnectionID* connID, Ptr* mainAddr, Str255 errMessage);
OSErr CloseConnection(CFragConnectionID* connID);
OSErr CountSymbols(CFragConnectionID connID, long* symCount);
OSErr GetIndSymbol(CFragConnectionID connID, long symIndex, Str255 symName, Ptr* symAddr, CFragSymbolClass* symClass);
#endif

#ifdef __cplusplus
}
#endif

#endif
