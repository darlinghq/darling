/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *load_symbol(void *handle, const char *name)
{
	(void)dlerror();
	void *sym = dlsym(handle, name);
	const char *err = dlerror();
	if (err != NULL || sym == NULL) {
		fprintf(stderr, "FAIL: dlsym(%s) failed: %s\n", name, err ? err : "NULL");
		exit(1);
	}
	return sym;
}

static void *check_string_key(void *handle, const char *name, NSString *expected)
{
	void *sym = load_symbol(handle, name);
	NSString *value = nil;
	memcpy(&value, sym, sizeof(value));
	if (value == nil || ![value isEqualToString:expected]) {
		fprintf(stderr, "FAIL: %s expected '%s', got '%s'\n",
			name,
			[expected UTF8String],
			value ? [value UTF8String] : "(nil)");
		exit(1);
	}
	return sym;
}

int main(int argc, const char *argv[])
{
	@autoreleasepool {
		const char *path = "/System/Library/PrivateFrameworks/TailspinSymbolication.framework/TailspinSymbolication";
		if (argc > 1 && argv[1][0] != '\0') {
			path = argv[1];
		}

		void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
		if (handle == NULL) {
			const char *err = dlerror();
			fprintf(stderr, "FAIL: dlopen(%s) failed: %s\n", path, err ? err : "unknown");
			return 1;
		}

		check_string_key(handle, "SymbolicationServerOptionKey_HasTextExec", @"hasTextExec");
		check_string_key(handle, "SymbolicationServerOptionKey_ShouldCacheSymbols", @"shouldCacheSymbols");
		check_string_key(handle, "SymbolicationServerOptionKey_UseDsymForUUID", @"useDsymForUUID");
		check_string_key(handle, "TSPSymbols_BinaryContainsTextExecKey", @"TEXT_EXEC");
		void *binary_name_sym = check_string_key(handle, "TSPSymbols_BinaryNameKey", @"Name");
		check_string_key(handle, "TSPSymbols_BinaryPathKey", @"Path");
		check_string_key(handle, "TSPSymbols_BinaryTextSizeKey", @"Size");
		check_string_key(handle, "TSPSymbols_BinaryVersionKey", @"BinaryVersion");
		check_string_key(handle, "TSPSymbols_BundleIdentifierKey", @"BundleID");
		check_string_key(handle, "TSPSymbols_BundleShortVersionKey", @"BundleShortVersion");
		check_string_key(handle, "TSPSymbols_BundleVersionKey", @"BundleVersion");
		check_string_key(handle, "TSPSymbols_InlineSymbolsKey", @"InlineSymbols");
		check_string_key(handle, "TSPSymbols_SymbolLengthKey", @"Length");
		void *symbol_name_sym = check_string_key(handle, "TSPSymbols_SymbolNameKey", @"Name");
		check_string_key(handle, "TSPSymbols_SymbolOffsetKey", @"Offset");
		check_string_key(handle, "TSPSymbols_SymbolSourceColNumberKey", @"ColNumber");
		check_string_key(handle, "TSPSymbols_SymbolSourceFileNameKey", @"FileName");
		check_string_key(handle, "TSPSymbols_SymbolSourceLengthKey", @"SourceLength");
		check_string_key(handle, "TSPSymbols_SymbolSourceLineNumberKey", @"LineNumber");
		check_string_key(handle, "TSPSymbols_SymbolSourceOffsetKey", @"SourceOffset");
		check_string_key(handle, "TSPSymbols_SymbolsDictionaryKey", @"Symbols");
		check_string_key(handle, "TSPSymbols_UUIDKey", @"UUID_String");

		if (binary_name_sym == symbol_name_sym) {
			fprintf(stderr, "FAIL: TSPSymbols_BinaryNameKey and TSPSymbols_SymbolNameKey alias the same symbol\n");
			return 1;
		}

		(void)load_symbol(handle, "TailspinSymbolicationVersionNumber");
		(void)load_symbol(handle, "TailspinSymbolicationVersionString");

		Class cls = objc_getClass("TailspinSymbolicationClient");
		if (cls == Nil) {
			fprintf(stderr, "FAIL: TailspinSymbolicationClient class not registered\n");
			return 1;
		}
		if (class_getSuperclass(cls) != [NSObject class]) {
			fprintf(stderr, "FAIL: TailspinSymbolicationClient superclass is not NSObject\n");
			return 1;
		}

		size_t inst_size = class_getInstanceSize(cls);
#if defined(__LP64__)
		size_t expected_size = 16;
#else
		size_t expected_size = 8;
#endif
		if (inst_size != expected_size) {
			fprintf(stderr, "FAIL: TailspinSymbolicationClient instanceSize %zu, expected %zu\n",
				inst_size, expected_size);
			return 1;
		}

		unsigned int count = 0;
		Method *methods = class_copyMethodList(cls, &count);
		if (methods != NULL) {
			free(methods);
		}
		if (count != 0) {
			fprintf(stderr, "FAIL: expected 0 instance methods, got %u\n", count);
			return 1;
		}

		unsigned int mcount = 0;
		Method *class_methods = class_copyMethodList(object_getClass((id)cls), &mcount);
		if (class_methods != NULL) {
			free(class_methods);
		}
		if (mcount != 0) {
			fprintf(stderr, "FAIL: expected 0 class methods, got %u\n", mcount);
			return 1;
		}

		if (dlclose(handle) != 0) {
			const char *err = dlerror();
			fprintf(stderr, "FAIL: dlclose failed: %s\n", err ? err : "unknown");
			return 1;
		}

		printf("PASS: tailspinsymbolication_test\n");
	}
	return 0;
}
