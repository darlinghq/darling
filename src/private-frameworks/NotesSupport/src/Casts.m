/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesSupport/NotesSupport.h>
#import <objc/runtime.h>

/* The argument order is not known, so the class or protocol is told apart from the object by its type. */

static BOOL isProtocol(id value)
{
	return [value isKindOfClass:objc_getClass("Protocol")];
}

static id dynamicCast(id first, id second, BOOL checked)
{
	BOOL classIsSecond = object_isClass(second);
	Class cls = classIsSecond ? second : first;
	id object = classIsSecond ? first : second;
	if (object == nil || [object isKindOfClass:cls])
		return object;
	if (checked)
		NSLog(@"NotesSupport: %@ is not a %@", [object class], cls);
	return nil;
}

static id protocolCast(id first, id second, BOOL checked)
{
	BOOL protocolIsSecond = isProtocol(second);
	Protocol *protocol = protocolIsSecond ? second : first;
	id object = protocolIsSecond ? first : second;
	if (object == nil || [object conformsToProtocol:protocol])
		return object;
	if (checked)
		NSLog(@"NotesSupport: %@ does not conform to %s", [object class], protocol_getName(protocol));
	return nil;
}

id ICDynamicCast(id first, id second)
{
	return dynamicCast(first, second, NO);
}

id ICCheckedDynamicCast(id first, id second)
{
	return dynamicCast(first, second, YES);
}

id ICProtocolCast(id first, id second)
{
	return protocolCast(first, second, NO);
}

id ICCheckedProtocolCast(id first, id second)
{
	return protocolCast(first, second, YES);
}

id ICClassAndProtocolCast(id first, id second, ...)
{
	/* The protocols may be variadic arguments or not, which arm64 passes differently, so they are not read. */
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		NSLog(@"NotesSupport: ICClassAndProtocolCast checks only the class");
	});
	return dynamicCast(first, second, NO);
}
