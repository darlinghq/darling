/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Mach ndr.h for the private libSystem, written clean-room from public Mach NDR wire layout. */
#ifndef LS_MACH_NDR_H
#define LS_MACH_NDR_H

#include <sys/cdefs.h>

typedef struct {
	unsigned char mig_vers;
	unsigned char if_vers;
	unsigned char reserved1;
	unsigned char mig_encoding;
	unsigned char int_rep;
	unsigned char char_rep;
	unsigned char float_rep;
	unsigned char reserved2;
} NDR_record_t;

#define NDR_PROTOCOL_2_0      0
#define NDR_INT_BIG_ENDIAN    0
#define NDR_INT_LITTLE_ENDIAN 1
#define NDR_FLOAT_IEEE        0
#define NDR_FLOAT_VAX         1
#define NDR_FLOAT_CRAY        2
#define NDR_FLOAT_IBM         3
#define NDR_CHAR_ASCII        0
#define NDR_CHAR_EBCDIC       1

__BEGIN_DECLS
extern NDR_record_t NDR_record;
__END_DECLS

#endif
