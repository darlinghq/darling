#ifndef _MLDR_LOADER_H_
#define _MLDR_LOADER_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

struct load_results {
	unsigned long mh;
	unsigned long entry_point;
	unsigned long stack_size;
	unsigned long dyld_all_image_location;
	unsigned long dyld_all_image_size;
	uint8_t uuid[16];

	unsigned long vm_addr_max;
	bool _32on64;
	unsigned long base;
	uint32_t bprefs[4];
	char* root_path;
	size_t root_path_length;
	unsigned long stack_top;
	// size of the initial mapping below stack_top
	unsigned long stack_map_size;
	char* socket_path;
	int kernfd;
	int lifetime_pipe;

	// seal the read-only segments of the images mldr maps (code_signing_gate())
	bool seal_images;

	// the main executable is arm64e (signs and authenticates pointers with the arm64e ABI)
	bool arm64e;

	// mldr turned the PAC keys off for this process; dyld is told through the apple vector
	bool ptrauth_disabled;

	size_t argc;
	size_t envc;
	char** argv;
	char** envp;
};

#endif // _MLDR_LOADER_H_
