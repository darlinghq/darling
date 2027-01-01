// Copyright (C) 2026 Lubos Dolezel
//
// objc: weak references work wherever their variables are in the address space. Several references to one object, at addresses in
// each part of the 32-bit space that a program can have, are set to nil when the object goes away, and removing one leaves the others.
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <sys/mman.h>

// (plain C, which every compiler of the slices takes)
#define send(object, name) ((id (*)(id, SEL)) objc_msgSend)((id) (object), sel_registerName(name))

extern id objc_initWeak(id* location, id value);
extern id objc_storeWeak(id* location, id value);
extern id objc_loadWeakRetained(id* location);
extern void objc_destroyWeak(id* location);

enum { kMostReferences = 9 };

static int failures, tested;

static void check(unsigned long address, int count)
{
	// (only a hint: where something is there already, the place is left out)
	void* page = mmap((void*) address, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);

	if (page == MAP_FAILED)
		return;
	if (((unsigned long) page >> 28) != (address >> 28))
	{
		munmap(page, 4096);
		return;
	}
	tested++;

	id* variables = page;
	id object = send(send(objc_getClass("NSObject"), "alloc"), "init");

	for (int i = 0; i < count; i++)
		objc_initWeak(&variables[i], object);
	if (count > 1)
		objc_storeWeak(&variables[0], nil);
	for (int i = 0; i < count; i++)
	{
		id expected = count > 1 && i == 0 ? nil : object, value = objc_loadWeakRetained(&variables[i]);

		if (value != expected)
		{
			printf("FAIL %d references at %p: number %d is wrong\n", count, page, i);
			failures++;
		}
		if (value)
			send(value, "release");
	}
	send(object, "release");
	for (int i = 0; i < count; i++)
	{
		if (variables[i])
		{
			printf("FAIL %d references at %p: number %d is not nil after the object was freed\n", count, page, i);
			failures++;
		}
		objc_destroyWeak(&variables[i]);
	}
	munmap(page, 4096);
}

int main(void)
{
	for (unsigned long address = 0x20000000; address <= 0xC0000000; address += 0x10000000)
	{
		for (int count = 1; count <= kMostReferences; count++)
			check(address, count);
	}
	if (tested == 0)
	{
		printf("no address could be had\n");
		return 77;
	}
	printf("%d places, %d failures\n", tested / kMostReferences, failures);
	return failures != 0;
}
