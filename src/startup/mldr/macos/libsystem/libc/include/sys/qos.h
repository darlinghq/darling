/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin sys/qos.h for the private libSystem, written clean-room from public Darwin QoS class values. */
#ifndef LS_SYS_QOS_H
#define LS_SYS_QOS_H

#ifndef __ASSEMBLER__
#include <sys/cdefs.h>
#include <stdint.h>

enum {
	QOS_CLASS_USER_INTERACTIVE = 0x21,
	QOS_CLASS_USER_INITIATED = 0x19,
	QOS_CLASS_DEFAULT = 0x15,
	QOS_CLASS_UTILITY = 0x11,
	QOS_CLASS_BACKGROUND = 0x09,
	QOS_CLASS_UNSPECIFIED = 0x00
};

typedef uint32_t qos_class_t;
#else
#define QOS_CLASS_USER_INTERACTIVE 0x21
#define QOS_CLASS_USER_INITIATED   0x19
#define QOS_CLASS_DEFAULT          0x15
#define QOS_CLASS_UTILITY          0x11
#define QOS_CLASS_BACKGROUND       0x09
#define QOS_CLASS_UNSPECIFIED      0x00
#endif

#define QOS_MIN_RELATIVE_PRIORITY (-15)

#endif
