/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Darling Developers */

#import <objc/runtime.h>
#include <darling-stubs.h>

void darling_stub_objc_forward(id receiver, SEL selector)
{
	Class cls = object_getClass(receiver);
	int is_meta = class_isMetaClass(cls);

	// A message to a class arrives with the class itself as the receiver; name that class, not its metaclass.
	darling_stub_objc_hit(class_getName(is_meta ? (Class)receiver : cls), sel_getName(selector), (const void *)receiver, is_meta);
}
