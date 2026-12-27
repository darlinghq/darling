// A conservative garbage collector reads the data segments of every loaded image, whole. Every page of a writable segment
// must be readable.
#import <Foundation/Foundation.h>

#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <mach/mach.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
typedef struct mach_header_64 header_t;
typedef struct segment_command_64 segment_t;
#define SEGMENT LC_SEGMENT_64
#else
typedef struct mach_header header_t;
typedef struct segment_command segment_t;
#define SEGMENT LC_SEGMENT
#endif

int main(void)
{
	unsigned long segments = 0;
	int failures = 0;

	for (uint32_t i = 0; i < _dyld_image_count(); i++)
	{
		const header_t* header = (const header_t*) _dyld_get_image_header(i);
		const intptr_t slide = _dyld_get_image_vmaddr_slide(i);
		const struct load_command* command = (const struct load_command*) (header + 1);

		for (uint32_t c = 0; c < header->ncmds; c++, command = (const struct load_command*) ((const char*) command + command->cmdsize))
		{
			const segment_t* segment = (const segment_t*) command;

			if (command->cmd != SEGMENT || !(segment->initprot & VM_PROT_WRITE) || strncmp(segment->segname, "__DATA", 6) != 0)
				continue;
			segments++;
			const uintptr_t end = segment->vmaddr + slide + segment->vmsize;
			for (uintptr_t page = segment->vmaddr + slide; page < end; page = (page & ~(uintptr_t) (vm_page_size - 1)) + vm_page_size)
			{
				vm_offset_t data;
				mach_msg_type_number_t count;

				// vm_read() reports a page that cannot be read where reading it would end the program
				if (vm_read(mach_task_self(), page, 1, &data, &count) != KERN_SUCCESS)
				{
					printf("FAIL: %s %.16s: %p cannot be read\n", _dyld_get_image_name(i), segment->segname, (void*) page);
					failures++;
					break;
				}
				vm_deallocate(mach_task_self(), data, count);
			}
		}
	}

	printf("%lu writable segments, %d with a page that cannot be read\n", segments, failures);
	return failures != 0 || segments == 0;
}
