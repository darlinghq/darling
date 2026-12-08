/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The library of eh.cpp.
 */

#ifndef EHLIB_H
#define EHLIB_H

#include <typeinfo>

struct EhError {
	int code;
};

// polymorphic classes whose type information is the library's (their key functions are there)
struct EhBase {
	virtual ~EhBase();
};
struct EhDerived : EhBase {
	int value;
	explicit EhDerived(int v) : value(v) {}
	~EhDerived();
};
struct EhOther : EhBase {
	~EhOther();
};

extern int ehlib_destroyed;

// throws EhError { code } from `depth` frames down, each with a destructor
void ehlib_throw(int depth, int code);
// calls `fn` from `depth` frames down, each with a destructor
void ehlib_call_through(int depth, void (*fn)(void));
// whether std::string::at's std::out_of_range is caught here
bool ehlib_catch_out_of_range(void);
// a new EhDerived, as an EhBase
EhBase* ehlib_make_derived(int value);
// typeid(EhDerived), as the library sees it
const std::type_info& ehlib_derived_type(void);
// throws an EhDerived
void ehlib_throw_derived(int value);

#endif
