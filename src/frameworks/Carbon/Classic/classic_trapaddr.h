/* SPDX-License-Identifier: GPL-3.0-only */
/* The Trap Manager's address calls, served on the guest trap tables (plan task L4b).

   Inside Macintosh: Operating System Utilities, Trap Manager (chapter 8). Only two of the calls are traps: _GetTrapAddress
   (0xA146) and _SetTrapAddress (0xA047), both Operating System traps with the trap number or word in D0 and the address in A0.
   Bit 9 of the trap word says the application is built for a "new" System, with the two tables, and bit 10 then picks the
   table (the assembler's modifiers newOS = $200 and newTool = $600, p. 8-28 and 8-31). That makes six trap words:

       _GetTrapAddress 0xA146   newOS 0xA346   newTool 0xA746      Pascal: GetTrapAddress, GetOSTrapAddress, GetToolTrapAddress
       _SetTrapAddress 0xA047   newOS 0xA247   newTool 0xA647      Pascal: SetTrapAddress, SetOSTrapAddress, SetToolTrapAddress

   NGetTrapAddress, NSetTrapAddress and GetToolboxTrapAddress are Pascal and C routines in the application's glue that
   execute the newOS or newTool word, so no trap word of their own reaches this layer. The dispatcher puts the executed
   trap word in D1 (classic_dispatch.s), which is how the variant arrives. */
#ifndef CLASSIC_TRAPADDR_H
#define CLASSIC_TRAPADDR_H

#include <stdint.h>

#include "classic_image.h"

/* The registers of the trap, as the dispatcher passes them (and takes them back). */
struct classic_trapaddr_regs {
	uint32_t d0;  /* in: the trap number, or an A-line word of which only the bits the table needs are used. out: 0 (noErr) */
	uint32_t d1;  /* in: the executed trap word in the low word; the high word is not looked at. Never changed */
	uint32_t a0;  /* in for a set: the address to install. out for a get: the table entry */
};

enum classic_trapaddr_result {
	CLASSIC_TRAPADDR_OK,
	CLASSIC_TRAPADDR_NOT_MINE,      /* d1 is not one of the six trap words above */
	CLASSIC_TRAPADDR_BAD_VARIANT,   /* bit 10 set with bit 9 clear (0xA546, 0xA447): no table is documented for it; nothing was done */
	CLASSIC_TRAPADDR_NO_TABLE,      /* img holds no low memory: not a built image */
};

/* Reads or writes the table entry the trap word and D0 name, in img's low memory.
   The caller must report every result other than OK together with the trap word, so that the message says which call and
   why, for example "trap word 0xA546: bit 10 without bit 9", and end the run: nothing is read or written for them. */
enum classic_trapaddr_result classic_trapaddr(const struct classic_image *img, struct classic_trapaddr_regs *r);

#endif
