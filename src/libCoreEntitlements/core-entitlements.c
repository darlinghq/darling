/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-only
 */
#include "core-entitlements.h"
#include "profile.h"
#include "../tools/entitlements/entitlements-plist.h"

#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

struct CEQueryContext {
	CERuntime_t runtime;
	struct ent_value root;
};

struct CEError {
	const char* message;
};

#define CE_ERROR(name, text) \
	static const struct CEError name##_value = { text }; \
	CEError_t name = &name##_value

CE_ERROR(kCENoError, "No error");
CE_ERROR(kCEAPIMisuse, "API misuse");
CE_ERROR(kCEInvalidArgument, "Invalid argument");
CE_ERROR(kCEAllocationFailed, "Allocation failed");
CE_ERROR(kCEMalformedEntitlements, "Verification failed");
CE_ERROR(kCEQueryCannotBeSatisfied, "Query cannot be satisfied");

const char* CEGetErrorString(CEError_t error) {
	return error ? error->message : NULL;
}

static void* runtime_alloc(CERuntime_t runtime, size_t size) {
	(void)runtime;
	return malloc(size);
}

static void runtime_free(CERuntime_t runtime, void* pointer) {
	(void)runtime;
	free(pointer);
}

static __attribute__((noreturn)) void runtime_abort(CERuntime_t runtime, const char* message, ...) {
	(void)runtime;
	va_list arguments;
	va_start(arguments, message);
	vfprintf(stderr, message, arguments);
	va_end(arguments);
	abort();
}

static const struct CERuntime runtime = {
	.version = 1,
	.alloc = runtime_alloc,
	.free = runtime_free,
	.abort = runtime_abort,
};

CERuntime_t CECRuntime = &runtime;

CEError_t CEManagedContextFromCFData(CERuntime_t rt, CFDataRef data, CEQueryContext_t* out) {
	if (!out) {
		return kCEInvalidArgument;
	}
	*out = NULL;
	if (!rt || !rt->alloc || !rt->free || !data || CFGetTypeID(data) != CFDataGetTypeID()) {
		return kCEInvalidArgument;
	}

	struct ent_value root;
	enum ent_der_result status = ent_der_decode(CFDataGetBytePtr(data), (size_t)CFDataGetLength(data), &root);
	switch (status) {
		case ENT_DER_MALFORMED:
			return kCEMalformedEntitlements;
		case ENT_DER_NO_MEMORY:
			return kCEAllocationFailed;
		case ENT_DER_OK:
			break;
	}

	struct CEQueryContext* context = rt->alloc(rt, sizeof(*context));
	if (!context) {
		ent_value_free(&root);
		return kCEAllocationFailed;
	}
	*context = (struct CEQueryContext){ .runtime = rt, .root = root };
	*out = context;
	return kCENoError;
}

CEError_t CEReleaseManagedContext(CEQueryContext_t* context) {
	if (!context || !*context) {
		return kCEAPIMisuse;
	}

	CERuntime_t rt = (*context)->runtime;
	ent_value_free(&(*context)->root);
	rt->free(rt, *context);
	*context = NULL;
	return kCENoError;
}

CEError_t CEContextIsSubset(CEQueryContext_t subset, CEQueryContext_t superset) {
	if (!subset || !superset) {
		return kCEInvalidArgument;
	}
	return ce_profile_allows(&subset->root, &superset->root) ? kCENoError : kCEQueryCannotBeSatisfied;
}

CEError_t CESerializeCFDictionary(CERuntime_t rt, CFDictionaryRef dictionary, CFDataRef* out) {
	if (!out) {
		return kCEInvalidArgument;
	}
	*out = NULL;
	if (!rt || !dictionary || CFGetTypeID(dictionary) != CFDictionaryGetTypeID()) {
		return kCEInvalidArgument;
	}

	struct ent_value root;
	const char* error;
	if (ent_value_from_plist(dictionary, ENT_NUMBERS_CORE_ENTITLEMENTS, &root, &error)) {
		return kCEMalformedEntitlements;
	}

	uint8_t* bytes;
	size_t length;
	int status = ent_der_encode(&root, &bytes, &length, &error);
	ent_value_free(&root);
	if (status) {
		return kCEMalformedEntitlements;
	}
	if (length > LONG_MAX) {
		free(bytes);
		return kCEAllocationFailed;
	}

	*out = CFDataCreate(kCFAllocatorDefault, bytes, (CFIndex)length);
	free(bytes);
	return *out ? kCENoError : kCEAllocationFailed;
}
