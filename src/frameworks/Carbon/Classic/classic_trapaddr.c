/* SPDX-License-Identifier: GPL-3.0-only */
/* _GetTrapAddress and _SetTrapAddress on the trap tables in guest memory: see classic_trapaddr.h for the six trap words.
   Source: Inside Macintosh: Operating System Utilities, Trap Manager, pp. 8-25 to 8-33 (the masks, the registers, newOS and
   newTool, the old-style rule); Multiversal OSUtil.yaml (MIT) for the trap words and for D0 = 0 on exit. */
#include "classic_be.h"
#include "classic_trapaddr.h"

#define TRAP_GET 0x46u
#define TRAP_SET 0x47u
#define FLAG_NEW 0x200u   /* trap-word bit 9: the application knows the two tables */
#define FLAG_TOOL 0x400u  /* trap-word bit 10: the Toolbox table (only with bit 9) */

#define OS_NUMBER_MASK 0xFFu       /* "bits 0-7" (p. 8-26) */
#define TOOLBOX_NUMBER_MASK 0x3FFu /* "bits 0-9" (p. 8-26) */
#define OLD_NUMBER_MASK 0x1FFu     /* GUESS C20: the old combined table's 512 entries */

/* "any system software routine with the trap number $00 to $4F, $54, or $57 is drawn from the Operating System dispatch
   table; any other software routine is taken from the Toolbox dispatch table" (p. 8-33). */
static int old_style_is_os(uint32_t number)
{
	return number <= 0x4F || number == 0x54 || number == 0x57;
}

enum classic_trapaddr_result classic_trapaddr(const struct classic_image *img, struct classic_trapaddr_regs *r)
{
	uint32_t number, entry, word = r->d1 & 0xFFFFu;  /* IM-TM p. 8-12 promises the trap word in D1's low word only */
	int toolbox;
	uint8_t *slot;

	if ((word & 0xF800u) != 0xA000u || ((word & 0xFFu) != TRAP_GET && (word & 0xFFu) != TRAP_SET))
		return CLASSIC_TRAPADDR_NOT_MINE;
	if ((word & (FLAG_NEW | FLAG_TOOL)) == FLAG_TOOL)
		return CLASSIC_TRAPADDR_BAD_VARIANT;
	if (word & FLAG_NEW) {
		toolbox = (word & FLAG_TOOL) != 0;
		number = r->d0 & (toolbox ? TOOLBOX_NUMBER_MASK : OS_NUMBER_MASK);
	} else {
		number = r->d0 & OLD_NUMBER_MASK;
		toolbox = !old_style_is_os(number);
	}
	entry = toolbox ? CLASSIC_TOOLBOX_TABLE + 4 * number : CLASSIC_OS_TABLE + 4 * number;
	slot = classic_image_at(img, entry, 4);
	if (!slot)
		return CLASSIC_TRAPADDR_NO_TABLE;
	if ((word & 0xFFu) == TRAP_GET)
		r->a0 = classic_get32(slot);
	else
		classic_put32(slot, r->a0);
	r->d0 = 0;
	return CLASSIC_TRAPADDR_OK;
}
