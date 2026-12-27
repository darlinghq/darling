/* SPDX-License-Identifier: GPL-3.0-only */
/* Two jobs libdispatch does on macOS and ours does not, because ours is built without Objective-C (USE_OBJC=0).
 * 1. Start the runtime when libobjc arrives through dlopen. libSystem's initializer calls _objc_init when libobjc is already loaded
 *    (it looks the function up with dlsym); a libobjc loaded later has missed that call, so its own initializer makes it.
 *    _objc_init ignores a second call. libobjc has no C++ static constructors, so this is the only entry in its mod_init_func section.
 * 2. Tell the Block runtime (in libdispatch) how to retain and release a captured object, as _os_object_init does. Without it a block
 *    that captures an object neither retains it on copy nor releases it on dispose. */
#include <stddef.h>

void _objc_init(void);
void *objc_retain(void *);
void objc_release(void *);
void *objc_destructInstance(void *);
void _Block_use_RR2(const void *callbacks);

struct block_callbacks_rr {
	size_t size;
	void (*retain)(const void *);
	void (*release)(const void *);
	void (*destruct_instance)(const void *);
};

static void block_retain(const void *p) { objc_retain((void *)p); }
static void block_release(const void *p) { objc_release((void *)p); }
static void block_destruct(const void *p) { objc_destructInstance((void *)p); }

__attribute__((constructor)) static void libobjc_selfstart(void)
{
	static const struct block_callbacks_rr callbacks = { sizeof callbacks, block_retain, block_release, block_destruct };
	_objc_init();
	_Block_use_RR2(&callbacks);
}
