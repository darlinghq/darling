// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static Boolean filter(CInfoPBPtr info, Boolean* quit, Ptr data)
{
	*quit = true;
	return info != NULL && data != NULL;
}

int main(void)
{
	CHECK(sizeof(FSAliasInfo) == 42);
	char path[] = "/tmp/carbon-alias.XXXXXX";
	CHECK(mkdtemp(path));
	FSRef parent, target, resolved;
	CHECK(FSPathMakeRef((const UInt8*) path, &parent, NULL) == noErr);
	const UniChar leaf[] = {'f'};
	CHECK(FSCreateFileUnicode(&parent, 1, leaf, 0, NULL, &target, NULL) == noErr);
	AliasHandle alias, minimal;
	Boolean isDirectory = true, changed = false;
	CHECK(FSNewAliasUnicode(NULL, &parent, 1, leaf, &alias, &isDirectory) == noErr && !isDirectory);
	// An alias to what is not there yet is made, with fnfErr
	static const UniChar absent[] = {'n', 'o', 'n', 'e'};
	AliasHandle dangling = NULL;
	CHECK(FSNewAliasUnicode(NULL, &parent, 4, absent, &dangling, NULL) == fnfErr && dangling);
	DisposeHandle((Handle) dangling);
	CHECK(FSNewAliasMinimalUnicode(&parent, 1, leaf, &minimal, NULL) == noErr);
	CHECK(GetAliasSize(alias) == GetAliasSizeFromPtr(*alias));
	Handle shortHandle = NewHandleClear(1);
	CHECK(shortHandle && GetAliasUserType((AliasHandle) shortHandle) == 0);
	SetAliasUserType((AliasHandle) shortHandle, 0x74657374);
	CHECK(**shortHandle == 0);
	DisposeHandle(shortHandle);

	OSType type = 0x74657374;
	SetAliasUserType(alias, type);
	CHECK(GetAliasUserType(alias) == type);
	CHECK(GetAliasUserTypeFromPtr(*alias) == type);
	SetAliasUserTypeWithPtr(*alias, type + 1);
	CHECK(GetAliasUserType(alias) == type + 1);
	CHECK(FSUpdateAlias(NULL, &target, alias, &changed) == noErr && GetAliasUserType(alias) == type + 1);
	CHECK(FSResolveAliasWithMountFlags(NULL, alias, &resolved, &changed, kARMNoUI) == noErr);
	CHECK(FSCompareFSRefs(&resolved, &target) == noErr);
	CHECK(FSFollowFinderAlias(&parent, minimal, false, &resolved, &changed) == noErr);
	CHECK(FSCompareFSRefs(&resolved, &target) == noErr);

	AliasFilterUPP upp = NewAliasFilterUPP(filter);
	CInfoPBRec catalog = {0};
	Boolean quit = false;
	CHECK(InvokeAliasFilterUPP(&catalog, &quit, (Ptr) &catalog, upp) && quit);
	short count = 1;
	CHECK(FSMatchAlias(NULL, kARMSearch, alias, &count, &resolved, &changed, NULL, NULL) == noErr && count == 1);
	CHECK(FSCompareFSRefs(&resolved, &target) == noErr);
	count = 1;
	CHECK(FSMatchAliasNoUI(NULL, kARMSearch, alias, &count, &resolved, &changed, NULL, NULL) == noErr && count == 1);
	DisposeAliasFilterUPP(upp);

	FSSpec spec;
	CHECK(ResolveAliasWithMountFlags(NULL, alias, &spec, &changed, kARMNoUI) == noErr);
	Boolean wasAlias = true;
	CHECK(ResolveAliasFileWithMountFlagsNoUI(&spec, true, &isDirectory, &wasAlias, 0) == noErr && !wasAlias);
	DisposeHandle((Handle) minimal);
	DisposeHandle((Handle) alias);
	CHECK(FSDeleteObject(&target) == noErr);
	CHECK(rmdir(path) == 0);
	return 0;
}
