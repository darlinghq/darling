/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Guest test: kCSTypeSetCallBacks has version 1 and retain, release, equal and hash set, and a
 * CFSet created with it works for distinct pointers. For Darling only: what the functions do
 * is Darling's choice, and they are given stack addresses here. A second set uses counting
 * wrappers, to show that CoreFoundation calls the callbacks of a version 1 structure.
 * Marker: coresymbolication-set-callbacks-v1.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

#define CHECK(cond) do { if (!(cond)) { printf("FAIL kCSTypeSetCallBacks: %s\n", #cond); return 1; } } while (0)

static const CFSetCallBacks *original;
static int retains, releases, equals, hashes;

static const void *countRetain(CFAllocatorRef allocator, const void *value)
{
	retains++;
	return original->retain(allocator, value);
}

static void countRelease(CFAllocatorRef allocator, const void *value)
{
	releases++;
	original->release(allocator, value);
}

static Boolean countEqual(const void *a, const void *b)
{
	equals++;
	return original->equal(a, b);
}

static CFHashCode countHash(const void *value)
{
	hashes++;
	original->hash(value);
	/* Every member collides, so that telling two apart needs equal. */
	return 0;
}

int main(void)
{
	void *lib = dlopen("/System/Library/PrivateFrameworks/CoreSymbolication.framework/CoreSymbolication", RTLD_NOW);
	const CFSetCallBacks *callbacks = lib ? dlsym(lib, "kCSTypeSetCallBacks") : NULL;
	CHECK(callbacks != NULL);
	CHECK(callbacks->version == 1);
	CHECK(callbacks->retain != NULL);
	CHECK(callbacks->release != NULL);
	CHECK(callbacks->equal != NULL);
	CHECK(callbacks->hash != NULL);
	CHECK(callbacks->copyDescription == NULL);

	int first = 1, second = 2;
	CHECK(callbacks->retain(NULL, &first) == &first);
	callbacks->release(NULL, &first);
	CHECK(!callbacks->equal(&first, &second));
	CHECK(callbacks->equal(&first, &first));
	CHECK(callbacks->hash(&first) == callbacks->hash(&first));

	CFMutableSetRef set = CFSetCreateMutable(NULL, 0, callbacks);
	CHECK(set != NULL);
	CFSetAddValue(set, &first);
	CFSetAddValue(set, &first);
	CFSetAddValue(set, &second);
	CHECK(CFSetGetCount(set) == 2);
	CHECK(CFSetContainsValue(set, &first));
	CHECK(CFSetContainsValue(set, &second));
	CFSetRemoveValue(set, &first);
	CFSetRemoveValue(set, &second);
	CHECK(CFSetGetCount(set) == 0);
	CFRelease(set);

	original = callbacks;
	CFSetCallBacks counting = *callbacks;
	counting.retain = countRetain;
	counting.release = countRelease;
	counting.equal = countEqual;
	counting.hash = countHash;
	set = CFSetCreateMutable(NULL, 0, &counting);
	CHECK(set != NULL);
	CFSetAddValue(set, &first);
	CFSetAddValue(set, &second);
	CFSetAddValue(set, &first);
	CHECK(CFSetGetCount(set) == 2);
	CHECK(CFSetContainsValue(set, &first));
	CHECK(CFSetContainsValue(set, &second));
	CFSetRemoveValue(set, &first);
	CFSetRemoveValue(set, &second);
	CFRelease(set);
	if (retains == 0 || retains != releases || hashes == 0 || equals == 0) {
		printf("FAIL kCSTypeSetCallBacks: retains=%d releases=%d hashes=%d equals=%d\n",
			retains, releases, hashes, equals);
		return 1;
	}

	printf("PASS: coresymbolication-set-callbacks-v1\n");
	return 0;
}
