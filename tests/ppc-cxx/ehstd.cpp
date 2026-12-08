/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A library built against libstdc++ 4.2.1 (/usr/lib/libstdc++.6.dylib) for ppc_eh, a program built against libc++:
 * it throws and catches exceptions of its own while it is in the same process.
 */

#include <stdexcept>
#include <string>

static int destroyed;
namespace {
struct Guard {
	~Guard() { destroyed++; }
};
}

static void fail(int depth)
{
	Guard g;
	if (depth == 0)
		throw std::runtime_error("from the libstdc++ image");
	fail(depth - 1);
}

// the number of checks that pass (3)
extern "C" int ehstd_selftest(void)
{
	int passed = 0;
	try {
		fail(2);
	} catch (const std::runtime_error& e) {
		if (std::string(e.what()) == "from the libstdc++ image" && destroyed == 3)
			passed++;
	}
	try {
		std::string("abc").at(10);
	} catch (const std::out_of_range&) {
		passed++;
	}
	try {
		try {
			throw 5;
		} catch (...) {
			throw;
		}
	} catch (int v) {
		if (v == 5)
			passed++;
	}
	return passed;
}
