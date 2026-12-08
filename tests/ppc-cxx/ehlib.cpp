/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The library of eh.cpp: it throws, exceptions of the program cross its frames, and it has the type information of
 * EhBase and its subclasses.
 */

#include <stdexcept>
#include <string>

#include "ehlib.h"

int ehlib_destroyed;

EhBase::~EhBase() {}
EhDerived::~EhDerived() {}
EhOther::~EhOther() {}

namespace {
struct Guard {
	~Guard() { ehlib_destroyed++; }
};
}

void ehlib_throw(int depth, int code)
{
	Guard g;
	if (depth == 0)
		throw EhError{ code };
	ehlib_throw(depth - 1, code);
}

void ehlib_call_through(int depth, void (*fn)(void))
{
	Guard g;
	if (depth == 0)
		fn();
	else
		ehlib_call_through(depth - 1, fn);
}

bool ehlib_catch_out_of_range(void)
{
	try {
		std::string("abc").at(10);
	} catch (const std::out_of_range&) {
		return true;
	}
	return false;
}

EhBase* ehlib_make_derived(int value)
{
	return new EhDerived(value);
}

const std::type_info& ehlib_derived_type(void)
{
	return typeid(EhDerived);
}

void ehlib_throw_derived(int value)
{
	throw EhDerived(value);
}
