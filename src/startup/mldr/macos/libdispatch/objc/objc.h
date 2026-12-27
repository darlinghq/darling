/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal clean-room objc/objc.h types for libdispatch compile probing (USE_OBJC=0). */
#ifndef LS_LD_OBJC_H
#define LS_LD_OBJC_H

#include <stdbool.h>
#include <stddef.h>

typedef struct objc_class *Class;
typedef struct objc_object *id;
typedef struct objc_selector *SEL;
typedef id (*IMP)(id, SEL, ...);
typedef bool BOOL;
#define YES ((BOOL)1)
#define NO  ((BOOL)0)

#endif
