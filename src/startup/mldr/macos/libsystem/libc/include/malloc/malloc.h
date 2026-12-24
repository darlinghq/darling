/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin malloc/malloc.h for the private libSystem, written clean-room from public zone malloc API. */
#ifndef LS_MALLOC_MALLOC_H
#define LS_MALLOC_MALLOC_H

#include <stddef.h>
#include <sys/cdefs.h>
#include <mach/mach_types.h>

typedef struct _malloc_zone_t malloc_zone_t;
typedef kern_return_t memory_reader_t(task_t remote_task, vm_address_t remote_address, vm_size_t size, void **local_memory);

__BEGIN_DECLS
malloc_zone_t *malloc_default_zone(void);
malloc_zone_t *malloc_create_zone(vm_size_t start_size, unsigned flags);
void malloc_destroy_zone(malloc_zone_t *zone);
void malloc_set_zone_name(malloc_zone_t *zone, const char *name);
void *malloc_zone_malloc(malloc_zone_t *zone, size_t size);
void *malloc_zone_calloc(malloc_zone_t *zone, size_t num_items, size_t size);
void *malloc_zone_realloc(malloc_zone_t *zone, void *ptr, size_t size);
void malloc_zone_free(malloc_zone_t *zone, void *ptr);
size_t malloc_good_size(size_t size);
size_t malloc_size(const void *ptr);
__END_DECLS

#endif
