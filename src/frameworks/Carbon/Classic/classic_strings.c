/* SPDX-License-Identifier: GPL-3.0-only */
/* _CmpString, _RelString and _UprString on the registers of a trap: see classic_strings.h. */
#include <string.h>

#include "classic_strings.h"

#define TRAP_CMPSTRING 0x3Cu
#define TRAP_RELSTRING 0x50u
#define TRAP_UPRSTRING 0x54u
#define FLAG_MARKS 0x200u  /* trap-word bit 9 */
#define FLAG_CASE 0x400u   /* trap-word bit 10 */
#define PIECE 255u         /* the longest Pascal string */

/* Compares two texts of the lengths la and lb in pieces of a Pascal string: the first piece that differs, then the lengths. */
static int compare(const struct classic_strings_ops *ops, const uint8_t *a, uint32_t la, const uint8_t *b, uint32_t lb, int case_sens,
	int diac_sens, int relation)
{
	uint32_t common = la < lb ? la : lb, off;
	uint8_t sa[PIECE + 1], sb[PIECE + 1];

	if (!relation && la != lb)
		return 1;
	for (off = 0; off < common; off += PIECE) {
		uint32_t n = common - off < PIECE ? common - off : PIECE;

		sa[0] = sb[0] = (uint8_t)n;
		memcpy(sa + 1, a + off, n);
		memcpy(sb + 1, b + off, n);
		if (relation) {
			int r = ops->rel(sa, sb, case_sens, diac_sens);

			if (r != 0)
				return r < 0 ? -1 : 1;
		} else if (!ops->equal(sa, sb, case_sens, diac_sens)) {
			return 1;
		}
	}
	return relation ? (la < lb ? -1 : la > lb ? 1 : 0) : 0;
}

int classic_strings(const struct classic_glue_env *env, struct classic_regs *regs, uint16_t word, const struct classic_strings_ops *ops)
{
	unsigned trap = word & 0xFFu;
	uint32_t d0 = cg_d(regs, 0);

	if ((word & 0xF800u) != 0xA000u || (trap != TRAP_CMPSTRING && trap != TRAP_RELSTRING && trap != TRAP_UPRSTRING))
		return 0;
	if (trap == TRAP_UPRSTRING) {
		uint8_t *text = cg_ptr(env, cg_a(regs, 0));
		uint32_t len = d0 & 0xFFFFu, off;
		uint8_t piece[PIECE + 1];

		for (off = 0; text && off < len; off += PIECE) {
			uint32_t n = len - off < PIECE ? len - off : PIECE;

			piece[0] = (uint8_t)n;
			memcpy(piece + 1, text + off, n);
			ops->upper(piece, (word & FLAG_MARKS) == 0);   /* ,MARKS removes the marks: diacSens FALSE */
			memcpy(text + off, piece + 1, n);
		}
		return 1;
	}
	{
		uint32_t la = d0 >> 16, lb = d0 & 0xFFFFu;
		const uint8_t *a = cg_ptr(env, cg_a(regs, 0)), *b = cg_ptr(env, cg_a(regs, 1));
		int relation = trap == TRAP_RELSTRING;
		int r = compare(ops, a, a ? la : 0, b, b ? lb : 0, (word & FLAG_CASE) != 0, (word & FLAG_MARKS) != 0, relation);

		cg_set_d(regs, 0, (uint32_t)(int32_t)r);
		return 1;
	}
}
