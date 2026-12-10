// Copyright (C) 2026 Lubos Dolezel
//
// DisposePtr with a pointer that is not the start of a block of the Memory Manager: the block and the heap stay as
// they are, and MemError is memWZErr (the documented code for operating on a block that is not in use).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static unsigned failures;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

int main(void)
{
	Ptr p = NewPtrClear(1172);
	CHECK(p != NULL && MemError() == noErr);
	if (!p)
		return 2;
	memset(p, 0x5a, 1172);

	// an address inside the block is not a block
	DisposePtr(p + 372);
	CHECK(MemError() == memWZErr);
	CHECK(GetPtrSize(p) == 1172 && MemError() == noErr);
	CHECK(p[0] == 0x5a && p[1171] == 0x5a);

	// a wild address
	DisposePtr((Ptr) 0x1234560);
	CHECK(MemError() == memWZErr);

	// the block itself is released, once
	DisposePtr(p);
	CHECK(MemError() == noErr);
	DisposePtr(p);
	CHECK(MemError() == memWZErr);

	// a nil pointer is accepted
	DisposePtr(NULL);
	CHECK(MemError() == noErr);

	// the heap still serves blocks
	Ptr q = NewPtr(64);
	CHECK(q != NULL && MemError() == noErr);
	DisposePtr(q);
	CHECK(MemError() == noErr);

	printf("%s macmemory_dispose_ptr\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
