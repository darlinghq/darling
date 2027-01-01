// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static int exceptions;
static OSErr exception(Collection c, OSErr status)
{
	if (c)
		++exceptions;
	return status;
}

static OSErr flatten(SInt32 size, void* data, void* refCon)
{
	return size == sizeof(int) && data == refCon ? noErr : paramErr;
}

int main(void)
{
	Collection c = NewCollection();
	Handle input = NewHandle(3), output = NewEmptyHandle();
	CHECK(c && input && output);
	CollectionExceptionUPP exceptionUPP = NewCollectionExceptionUPP(exception);
	CollectionFlattenUPP flattenUPP = NewCollectionFlattenUPP(flatten);
	int dummy = 1;
	CHECK(InvokeCollectionFlattenUPP(sizeof(dummy), &dummy, &dummy, flattenUPP) == noErr);
	CHECK(InvokeCollectionExceptionUPP(c, paramErr, exceptionUPP) == paramErr && exceptions == 1);
	SetCollectionExceptionProc(c, exceptionUPP);
	CHECK(GetCollectionExceptionProc(c) == exceptionUPP);

	memcpy(*input, "abc", 3);
	CollectionTag tag = 0x74657374;
	CHECK(AddCollectionItemHdl(c, tag, 1, input) == noErr);
	CHECK(GetCollectionItemHdl(c, tag, 1, output) == noErr);
	CHECK(GetHandleSize(output) == 3 && memcmp(*output, "abc", 3) == 0);
	memcpy(*input, "def", 3);
	CHECK(ReplaceIndexedCollectionItemHdl(c, 1, input) == noErr);
	CHECK(GetIndexedCollectionItemHdl(c, 1, output) == noErr);
	CHECK(GetHandleSize(output) == 3 && memcmp(*output, "def", 3) == 0);
	CHECK(GetIndexedCollectionItemHdl(c, 0, output) == collectionIndexRangeErr && exceptions == 2);
	// the errors of unflattening reach the exception procedure too
	Handle truncated = NewHandle(2);
	CHECK(truncated);
	CHECK(UnflattenCollectionFromHdl(c, truncated) == eofErr && exceptions == 3);
	DisposeHandle(truncated);

	SetCollectionExceptionProc(c, NULL);
	DisposeCollectionExceptionUPP(exceptionUPP);
	DisposeCollectionFlattenUPP(flattenUPP);
	DisposeHandle(output);
	DisposeHandle(input);
	DisposeCollection(c);
	return 0;
}
