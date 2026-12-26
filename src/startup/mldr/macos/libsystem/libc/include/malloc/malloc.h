/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin malloc/malloc.h for the private libSystem, written clean-room from public zone malloc API. */
#ifndef LS_MALLOC_MALLOC_H
#define LS_MALLOC_MALLOC_H

#include <stddef.h>
#include <sys/cdefs.h>
#include <mach/mach_types.h>

typedef unsigned long long malloc_type_id_t;
typedef kern_return_t memory_reader_t(task_t remote_task, vm_address_t remote_address, vm_size_t size, void **local_memory);

/* Layout as the platform's: callers (CFAllocator) fill or read it directly. The slots after pressure_relief stay NULL here. */
typedef struct _malloc_zone_t {
	void *reserved1, *reserved2;
	size_t (*size)(struct _malloc_zone_t *zone, const void *ptr);
	void *(*malloc)(struct _malloc_zone_t *zone, size_t size);
	void *(*calloc)(struct _malloc_zone_t *zone, size_t num_items, size_t size);
	void *(*valloc)(struct _malloc_zone_t *zone, size_t size);
	void (*free)(struct _malloc_zone_t *zone, void *ptr);
	void *(*realloc)(struct _malloc_zone_t *zone, void *ptr, size_t size);
	void (*destroy)(struct _malloc_zone_t *zone);
	const char *zone_name;
	unsigned (*batch_malloc)(struct _malloc_zone_t *zone, size_t size, void **results, unsigned num_requested);
	void (*batch_free)(struct _malloc_zone_t *zone, void **to_be_freed, unsigned num_to_be_freed);
	void *introspect;
	unsigned version;
	void *(*memalign)(struct _malloc_zone_t *zone, size_t alignment, size_t size);
	void (*free_definite_size)(struct _malloc_zone_t *zone, void *ptr, size_t size);
	size_t (*pressure_relief)(struct _malloc_zone_t *zone, size_t goal);
	int (*claimed_address)(struct _malloc_zone_t *zone, void *ptr);
	void (*try_free_default)(struct _malloc_zone_t *zone, void *ptr);
	void *(*malloc_with_options)(struct _malloc_zone_t *zone, size_t align, size_t size, unsigned long long options);
	void *(*malloc_type_malloc)(struct _malloc_zone_t *zone, size_t size, malloc_type_id_t type_id);
	void *(*malloc_type_calloc)(struct _malloc_zone_t *zone, size_t count, size_t size, malloc_type_id_t type_id);
	void *(*malloc_type_realloc)(struct _malloc_zone_t *zone, void *ptr, size_t size, malloc_type_id_t type_id);
	void *(*malloc_type_memalign)(struct _malloc_zone_t *zone, size_t alignment, size_t size, malloc_type_id_t type_id);
	void *(*malloc_type_malloc_with_options)(struct _malloc_zone_t *zone, size_t align, size_t size, unsigned long long options,
	                                         malloc_type_id_t type_id);
} malloc_zone_t;

__BEGIN_DECLS
malloc_zone_t *malloc_default_zone(void);
void *malloc_zone_malloc(malloc_zone_t *zone, size_t size);
void *malloc_zone_calloc(malloc_zone_t *zone, size_t num_items, size_t size);
void *malloc_zone_realloc(malloc_zone_t *zone, void *ptr, size_t size);
void malloc_zone_free(malloc_zone_t *zone, void *ptr);
void *malloc_zone_memalign(malloc_zone_t *zone, size_t alignment, size_t size);
malloc_zone_t *malloc_zone_from_ptr(const void *ptr);
unsigned malloc_zone_batch_malloc(malloc_zone_t *zone, size_t size, void **results, unsigned num_requested);
size_t malloc_good_size(size_t size);
size_t malloc_size(const void *ptr);
__END_DECLS

#endif
