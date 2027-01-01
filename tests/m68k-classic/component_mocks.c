/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Weak host-test stand-ins of what classic_components.c calls, for the tests that link the generated glue without a
   Component Manager or a classic heap. check_components.c replaces the ones it looks at. */
#include <stddef.h>
#include <stdint.h>

#define WEAK __attribute__((weak))

WEAK void *FindNextComponent(void *previous, void *looking) { (void)previous, (void)looking; return NULL; }
WEAK int32_t CountComponents(void *looking) { (void)looking; return 0; }
WEAK int16_t GetComponentInfo(void *c, void *cd, void *name, void *info, void *icon)
{ (void)c, (void)cd, (void)name, (void)info, (void)icon; return -3000; }
WEAK int16_t UnregisterComponent(void *c) { (void)c; return -3000; }
WEAK int16_t OpenAComponent(void *c, void **instance) { (void)c, (void)instance; return -3000; }
WEAK int16_t OpenADefaultComponent(uint32_t type, uint32_t subtype, void **instance)
{ (void)type, (void)subtype, (void)instance; return -3000; }
WEAK int16_t CloseComponent(void *instance) { (void)instance; return -3000; }
WEAK void *GetComponentInstanceStorage(void *instance) { (void)instance; return NULL; }
WEAK void SetComponentInstanceStorage(void *instance, void *storage) { (void)instance, (void)storage; }
WEAK int32_t GetComponentRefcon(void *c) { (void)c; return 0; }
WEAK void SetComponentRefcon(void *c, int32_t refcon) { (void)c, (void)refcon; }
WEAK int32_t CountComponentInstances(void *c) { (void)c; return 0; }
WEAK int32_t CallComponentDispatch(void *params) { (void)params; return 0; }
WEAK void *GetComponentIDFromComponentInstance(void *instance) { (void)instance; return NULL; }
WEAK void *NewHandle(int32_t size) { (void)size; return NULL; }
WEAK int32_t GetHandleSize(void *h) { (void)h; return 0; }
WEAK void DisposeHandle(void *h) { (void)h; }
WEAK void *classic_mem_peek(void) { return NULL; }
WEAK uint32_t classic_zone_deref(const void *zone, uint32_t h) { (void)zone, (void)h; return 0; }
