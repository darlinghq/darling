/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A C++ program built the way of Mac OS X 10.4 and 10.5: compiled against libstdc++ 4.2.1's headers and linked with
 * /usr/lib/libstdc++.6.dylib and /usr/lib/libgcc_s.1.dylib, to which it binds the unwinder (_Unwind_Resume). It
 * throws exceptions across frames that have destructors. Built by build.sh in this directory; run it in the guest:
 * `darling shell <output>` prints a line for each check and "PASS".
 */

#include <cstdio>
#include <stdexcept>
#include <string>

bool longDouble64Streams();   // cxx105_ldbl64.cpp

static int failures;
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		std::printf("%s: ", passed_ ? "ok" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

static int destroyed;
struct Guard {
	~Guard() { destroyed++; }
};

static void fail(int depth, const std::string& why)
{
	Guard g;
	if (depth == 0)
		throw std::runtime_error(why);
	fail(depth - 1, why);
}

static int rethrows;
static void passOn()
{
	Guard g;
	try {
		throw 7;
	} catch (...) {
		rethrows++;
		throw;
	}
}

int main()
{
	std::setvbuf(stdout, NULL, _IONBF, 0);

	std::string what;
	try {
		fail(3, "four frames down");
	} catch (const std::exception& e) {
		what = e.what();
	}
	CHECK(what == "four frames down" && destroyed == 4, "std::runtime_error through 4 frames: \"%s\", %d destructors",
	      what.c_str(), destroyed);

	int value = 0;
	destroyed = 0;
	try {
		passOn();
	} catch (int v) {
		value = v;
	}
	CHECK(value == 7 && rethrows == 1 && destroyed == 1, "an int rethrown from a catch-all (%d, %d rethrows)", value,
	      rethrows);

	bool range = false;
	try {
		std::string("abc").at(10);
	} catch (const std::out_of_range&) {
		range = true;
	}
	CHECK(range, "std::out_of_range from libstdc++ (string::at)");

	CHECK(longDouble64Streams(), "streams with a 64-bit long double, and a short");

	if (failures == 0)
		std::printf("PASS\n");
	else
		std::printf("FAIL (%d failures)\n", failures);
	return failures != 0;
}
