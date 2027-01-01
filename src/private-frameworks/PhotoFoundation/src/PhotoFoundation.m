// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <os/log.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of this class are not known, so it never calls back.
DARLING_STUB_CLASS(PFCoalescer)

EXPORT const CGRect PFRectUnit = { { 0, 0 }, { 1, 1 } };

// These functions take every collection that supports fast enumeration. For a dictionary they get its keys.
EXPORT NSArray *PFMap(id<NSFastEnumeration> collection, id (^block)(id object))
{
	if (!collection) return nil;
	NSMutableArray *result = [NSMutableArray array];
	for (id each in collection) {
		id value = block(each);
		if (value) [result addObject:value];
	}
	return result;
}

EXPORT NSArray *PFFilter(id<NSFastEnumeration> collection, BOOL (^block)(id object))
{
	return PFMap(collection, ^id(id object) { return block(object) ? object : nil; });
}

EXPORT id PFFind(id<NSFastEnumeration> collection, BOOL (^block)(id object))
{
	for (id each in collection) if (block(each)) return each;
	return nil;
}

EXPORT BOOL PFExists(id<NSFastEnumeration> collection, BOOL (^block)(id object))
{
	return PFFind(collection, block) != nil;
}

EXPORT NSInteger PFCount(id<NSFastEnumeration> collection, BOOL (^block)(id object))
{
	NSInteger count = 0;
	for (id each in collection) if (block(each)) count++;
	return count;
}

// The block gets the object first and the value so far second.
EXPORT id PFReduce(id<NSFastEnumeration> collection, id initial, id (^block)(id object, id value))
{
	id value = initial;
	for (id each in collection) value = block(each, value);
	return value;
}

// macOS does not return for nil.
EXPORT NSArray *PFMapIndexes(NSIndexSet *indexes, id (^block)(NSUInteger index))
{
	NSMutableArray *result = [NSMutableArray array];
	[indexes enumerateIndexesUsingBlock:^(NSUInteger index, BOOL *stop) {
		id value = block(index);
		if (value) [result addObject:value];
	}];
	return result;
}

EXPORT BOOL PFOSVariantHasInternalUI(void)
{
	return NO;
}

// GUESS: the names of the log are our own.
EXPORT os_log_t PFUIGetLog(void)
{
	return os_log_create("org.darlinghq.PhotoFoundation", "UI");
}

static BOOL isFlag(unichar character)
{
	return character > 0 && character < 128 && strchr("0123456789$.-+ #'*hlqLztj", character);
}

// The conversions of a format, as in "@ d". Only an exact %% is left out: formatters do not agree on forms like %'%.
static NSArray *conversions(NSString *format)
{
	NSMutableArray *result = [NSMutableArray array];
	NSUInteger length = [format length];
	for (NSUInteger i = 0; i < length; i++) {
		if ([format characterAtIndex:i] != '%') continue;
		NSUInteger start = ++i;
		while (i < length && isFlag([format characterAtIndex:i])) i++;
		if (i == start && i < length && [format characterAtIndex:i] == '%') continue;
		[result addObject:[format substringWithRange:NSMakeRange(start, MIN(i + 1, length) - start)]];
	}
	return result;
}

// GUESS: the conversions must be exactly the same. If not, the arguments are not read, and the format is the result.
// macOS gives another text then.
EXPORT NSString *PFStringWithValidatedFormat(NSString *format, NSString *valid, ...)
{
	if (![conversions(format) isEqual:conversions(valid)]) {
		NSLog(@"PFStringWithValidatedFormat: a format does not have the expected conversions");
		return format;
	}
	va_list arguments;
	va_start(arguments, valid);
	NSString *result = [[[NSString alloc] initWithFormat:format arguments:arguments] autorelease];
	va_end(arguments);
	return result;
}

// GUESS: a failed assertion does not return. The arguments are not known.
EXPORT void _PFAssertFailHandler(void)
{
	NSLog(@"PhotoFoundation: an assertion failed");
	abort();
}

// Stubs: the arguments and results are not known. NULL also reads as nil, NO or 0.
#define STUB(name) \
	EXPORT void *name(void) \
	{ \
		NSLog(@"STUB: " #name " does nothing"); \
		return NULL; \
	}
STUB(_PFAssertContinueHandler)
STUB(PFLocalizedStringWithValidatedFormat)
STUB(PFStringVersionOfLinkTimeLibrary)
STUB(PFStringVersionOfRunTimeLibrary)
