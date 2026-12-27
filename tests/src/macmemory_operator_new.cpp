// Copyright (C) 2026 Lubos Dolezel
//
// CONFIG: CXX=clang++ CXXFLAGS="-framework CoreServices"
//
// A program may replace the global operator new and operator delete (C++ standard, [replacement.functions]) with the calls of
// the Memory Manager. The system's libraries then allocate with them too, so NewPtr() and the other calls must work while
// they are what operator new is made of.
#include <CoreServices/CoreServices.h>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <new>
#include <string>
#include <unistd.h>

static long g_news, g_deletes;

void* operator new(size_t size)
{
	__atomic_add_fetch(&g_news, 1, __ATOMIC_RELAXED);
	void* block = NewPtrClear((long) size);
	if (!block)
		abort();
	return block;
}

void operator delete(void* block) noexcept
{
	if (!block)
		return;
	__atomic_add_fetch(&g_deletes, 1, __ATOMIC_RELAXED);
	DisposePtr((Ptr) block);
}

void operator delete(void* block, size_t) noexcept
{
	operator delete(block);
}

static int g_failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); g_failures++; } } while (0)

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);
	// a call that waits for itself never returns
	alarm(30);

	// enough blocks for the tables of the Memory Manager to grow many times
	enum { kCount = 5000 };
	static Ptr blocks[kCount];
	static Handle handles[kCount];
	for (int i = 0; i < kCount; i++)
	{
		blocks[i] = NewPtr(i);
		handles[i] = NewHandle(i);
	}
	for (int i = 0; i < kCount; i++)
	{
		CHECK(blocks[i] && GetPtrSize(blocks[i]) == i);
		CHECK(handles[i] && GetHandleSize(handles[i]) == i);
		CHECK(RecoverHandle(*handles[i]) == handles[i]);
	}
	for (int i = 0; i < kCount; i += 2)
	{
		DisposePtr(blocks[i]);
		CHECK(MemError() == noErr);
		SetHandleSize(handles[i], i + 100);
		CHECK(MemError() == noErr && GetHandleSize(handles[i]) == i + 100);
	}
	for (int i = 0; i < kCount; i++)
	{
		if (i & 1)
			DisposePtr(blocks[i]);
		DisposeHandle(handles[i]);
		CHECK(MemError() == noErr);
	}

	// objects of the C++ library, whose blocks come from the Memory Manager
	long news = g_news, deletes = g_deletes;
	{
		std::map<int, std::string> names;
		for (int i = 0; i < 1000; i++)
			names[i] = std::string(100, (char) ('a' + i % 26));
		CHECK(names.size() == 1000 && names[27][99] == 'b');
	}
	CHECK(g_news > news);
	CHECK(g_news - news == g_deletes - deletes);

	if (g_failures)
		return 1;
	puts("PASS");
	return 0;
}
