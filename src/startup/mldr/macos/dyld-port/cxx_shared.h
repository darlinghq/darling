// SPDX-License-Identifier: GPL-3.0-only
// Shared polymorphic and exception types for cxx_main and cxx_lib: inline methods give Darwin non-unique RTTI across images.
#ifndef CXX_SHARED_H
#define CXX_SHARED_H

#define EXPORT __attribute__((__visibility__("default")))

struct EXPORT CrossBase {
	int tag;
	explicit CrossBase(int t) : tag(t) {}
	virtual ~CrossBase() {}
	virtual int kind() const { return 1; }
};

struct EXPORT CrossDerived : CrossBase {
	int val;
	CrossDerived(int t, int v) : CrossBase(t), val(v) {}
	~CrossDerived() override {}
	int kind() const override { return 2; }
};

struct EXPORT CrossSibling : CrossBase {
	explicit CrossSibling(int t) : CrossBase(t) {}
	~CrossSibling() override {}
	int kind() const override { return 3; }
};

struct EXPORT CrossErr {
	int code;
	explicit CrossErr(int c) : code(c) {}
	virtual ~CrossErr() {}
	virtual int value() const { return code; }
};

#endif
