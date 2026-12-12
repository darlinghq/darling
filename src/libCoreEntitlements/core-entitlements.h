/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-only
 */
#ifndef DARLING_CORE_ENTITLEMENTS_H
#define DARLING_CORE_ENTITLEMENTS_H

#include <CoreFoundation/CoreFoundation.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef const struct CERuntime* CERuntime_t;
typedef const struct CEError* CEError_t;
typedef struct CEQueryContext* CEQueryContext_t;

/* Public XNU CoreEntitlements runtime layout. Only versions 1 and 2 have a defined layout here. */
struct CERuntime {
	const uint64_t version;
	void* (*const alloc)(CERuntime_t, size_t);
	void (*const free)(CERuntime_t, void*);
	void (*const log)(CERuntime_t, const char*, ...);
	void (*const abort)(CERuntime_t, const char*, ...) __attribute__((noreturn));
	bool (*const internalStatus)(CERuntime_t);
	void* (*const allocIndex)(CERuntime_t, size_t);
	void (*const freeIndex)(CERuntime_t, void*, size_t);
};

#define CE_EXPORT __attribute__((visibility("default")))
CE_EXPORT extern CERuntime_t CECRuntime;
CE_EXPORT extern CEError_t kCENoError;
CE_EXPORT extern CEError_t kCEAPIMisuse;
CE_EXPORT extern CEError_t kCEInvalidArgument;
CE_EXPORT extern CEError_t kCEAllocationFailed;
CE_EXPORT extern CEError_t kCEMalformedEntitlements;
CE_EXPORT extern CEError_t kCEQueryCannotBeSatisfied;

CE_EXPORT const char* CEGetErrorString(CEError_t error);
CE_EXPORT CEError_t CESerializeCFDictionary(CERuntime_t runtime, CFDictionaryRef dictionary, CFDataRef* data);
CE_EXPORT CEError_t CEManagedContextFromCFData(CERuntime_t runtime, CFDataRef data, CEQueryContext_t* context);
CE_EXPORT CEError_t CEReleaseManagedContext(CEQueryContext_t* context);
CE_EXPORT CEError_t CEContextIsSubset(CEQueryContext_t subset, CEQueryContext_t superset);

#undef CE_EXPORT

#ifdef __cplusplus
}
#endif

#endif
