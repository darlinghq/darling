/*
 * A conservative garbage collector (Boehm, as used by Mono) registers the __data, __bss and __common sections of
 * every loaded image as roots, rounding the start up and the end down to a word. A section that lies inside one word
 * then has a negative length, and the collector scans past it until it faults. No image the system loads into a
 * plain process may have such a section. Built for i386, where such a collector was seen to fail; x86_64 images
 * still have two.
 */
#include <mach-o/dyld.h>
#include <mach-o/getsect.h>
#include <mach-o/loader.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __LP64__
typedef struct mach_header_64 header_t;
#else
typedef struct mach_header header_t;
#endif

int main(void)
{
	static const char *const sections[] = { "__data", "__bss", "__common" };
	const uintptr_t word = sizeof(void *);
	int failures = 0, seen = 0;

	for (uint32_t i = 0; i < _dyld_image_count(); i++) {
		const header_t *header = (const header_t *) _dyld_get_image_header(i);
		for (int s = 0; s < 3; s++) {
			unsigned long size = 0;
			uintptr_t start = (uintptr_t) getsectiondata(header, "__DATA", sections[s], &size);
			if (start == 0 || size == 0)
				continue;
			seen++;
			if (((start + word - 1) & ~(word - 1)) > ((start + size) & ~(word - 1))) {
				printf("FAIL: %s: %s is %lu bytes at %p\n", _dyld_get_image_name(i), sections[s], size, (void *) start);
				failures++;
			}
		}
	}
	printf("%d data sections, %d inside one word\n", seen, failures);
	return seen == 0 || failures != 0;
}
