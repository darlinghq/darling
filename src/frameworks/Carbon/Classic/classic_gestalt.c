/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Gestalt. The values are those of Inside Macintosh: Operating System Utilities, Gestalt Manager
   (the selector list and its response values); every choice the book leaves open is a row of GUESS.tsv. */
#include "classic_gestalt.h"

enum {
	noErr = 0, paramErr = -50,
	gestaltUnknownErr = -5550, gestaltUndefSelectorErr = -5551,
};

/* The response values: Inside Macintosh gives each as the number of an attribute bit or as a value. */
enum { NO_FPU = 0, FPU_68881 = 1, FPU_68882 = 2, FPU_68040 = 3 };
enum { NO_MMU = 0, MMU_68030 = 3, MMU_68040 = 4 };
enum { ADDR_32_BIT_ADDRESSING = 1u << 0, ADDR_32_BIT_SYS_ZONE = 1u << 1, ADDR_32_BIT_CAPABLE = 1u << 2 };
enum { SYSA_68K = 1 };  /* Multiversal Gestalt.yaml: gestalt68k */
enum { QD_32_BIT_13 = 0x0230 };  /* IM: version 1.3 of 32-Bit QuickDraw is revision 2.3, response $0230 */
enum { QDRW_COLOR_DEEP_DIRECT = 1u << 0 | 1u << 1 | 1u << 2 };  /* gestaltHasColor, HasDeepGWorlds, HasDirectPixMaps */
enum { SYSV_761 = 0x0761, SYSV_81 = 0x0810, APPEARANCE_EXISTS = 1u << 0, APPEARANCE_101 = 0x0101, CFM_PRESENT = 1u << 0 };
enum { ROM_VERSION = 0x007C };  /* GUESS C27 */
enum { RSRC_NO_PARTIAL_RESOURCES = 0 };  /* gestaltResourceMgrAttr: bit 0 is gestaltPartialRsrcs; GUESS C48 */
enum { KBD_EXT_ADB = 4 };  /* gestaltExtADBKbd, the same number as SysEnvirons' envAExtendKbd; GUESS C49 */

#define SEL(a, b, c, d) CLASSIC_FOURCC(a, b, c, d)

/* Per CPU model: 'cput' (gestaltCPU680x0 is the model's number from 0), 'proc' (gestalt680x0 is one more), the FPU
   and MMU and the addressing bits. The 68030 has its MMU on chip (Moira's configureUnits models it for the 68030 and
   68040 only). The FPU is a separate coprocessor that the engine attaches in m68k_create with setCPModel: a 68881 for the
   68020 and a 68882 for the 68030, none for the 68000 and 68010; this table must follow that wiring. A 68000 or 68010
   reaches 24 address bits only (classic_host.h), so it is not 32-bit capable. */
static const struct {
	enum classic_model model;
	uint8_t cput, proc, fpu, mmu;
	uint8_t addr;
} MODELS[] = {
	{ CLASSIC_MODEL_68000, 0, 1, NO_FPU, NO_MMU, 0 },
	{ CLASSIC_MODEL_68010, 1, 2, NO_FPU, NO_MMU, 0 },
	{ CLASSIC_MODEL_68020, 2, 3, FPU_68881, NO_MMU, ADDR_32_BIT_ADDRESSING | ADDR_32_BIT_SYS_ZONE | ADDR_32_BIT_CAPABLE },
	{ CLASSIC_MODEL_68030, 3, 4, FPU_68882, MMU_68030, ADDR_32_BIT_ADDRESSING | ADDR_32_BIT_SYS_ZONE | ADDR_32_BIT_CAPABLE },
	{ CLASSIC_MODEL_68040, 4, 5, FPU_68040, MMU_68040, ADDR_32_BIT_ADDRESSING | ADDR_32_BIT_SYS_ZONE | ADDR_32_BIT_CAPABLE },
};

static struct {
	int ready;
	int cfm68k;
	size_t model;
} env;

enum classic_status classic_gestalt_init(enum classic_kind kind, enum classic_model model)
{
	size_t i;

	if (kind == CLASSIC_KIND_PPC)
		return CLASSIC_ERR_ARG;
	for (i = 0; i < sizeof MODELS / sizeof MODELS[0]; i++)
		if (MODELS[i].model == model) {
			env.model = i;
			env.cfm68k = kind == CLASSIC_KIND_CFM68K;
			env.ready = 1;
			return CLASSIC_OK;
		}
	return CLASSIC_ERR_ARG;
}

/* Nonzero and *v set when the classic environment answers the selector itself. */
static int serves(uint32_t sel, int32_t *v)
{
	int appearance = CLASSIC_APPEARANCE_SERVED && env.cfm68k;

	switch (sel) {
	case SEL('s', 'y', 's', 'v'): *v = appearance ? SYSV_81 : SYSV_761; return 1;
	case SEL('c', 'p', 'u', 't'): *v = MODELS[env.model].cput; return 1;
	case SEL('p', 'r', 'o', 'c'): *v = MODELS[env.model].proc; return 1;
	case SEL('f', 'p', 'u', ' '): *v = MODELS[env.model].fpu; return 1;
	case SEL('m', 'm', 'u', ' '): *v = MODELS[env.model].mmu; return 1;
	case SEL('a', 'd', 'd', 'r'): *v = MODELS[env.model].addr; return 1;
	case SEL('q', 'd', ' ', ' '): *v = QD_32_BIT_13; return 1;
	case SEL('q', 'd', 'r', 'w'): *v = QDRW_COLOR_DEEP_DIRECT; return 1;
	case SEL('r', 'o', 'm', 'v'): *v = ROM_VERSION; return 1;
	case SEL('s', 'y', 's', 'a'): *v = SYSA_68K; return 1;
	case SEL('r', 's', 'r', 'c'): *v = RSRC_NO_PARTIAL_RESOURCES; return 1;
	case SEL('k', 'b', 'd', ' '): *v = KBD_EXT_ADB; return 1;
	case SEL('a', 'p', 'p', 'r'): *v = APPEARANCE_EXISTS; return appearance;
	case SEL('a', 'p', 'v', 'r'): *v = APPEARANCE_101; return appearance;
	case SEL('c', 'f', 'r', 'g'): *v = CFM_PRESENT; return env.cfm68k;  /* a CODE-only app gets it with C7 (GUESS C35) */
	default: return 0;
	}
}

/* Every selector the table does not answer is undefined, as on a System without that manager: an app told that a manager is
   present, even with 0, goes on to call it (GUESS C36). A selector joins the table when the classic traps of its manager
   are served. */
int16_t ClassicGestalt(int32_t selector, int32_t *response)
{
	int32_t v = 0;

	if (!response)
		return paramErr;
	*response = 0;
	if (!env.ready)
		return gestaltUnknownErr;
	if (!serves((uint32_t)selector, &v))
		return gestaltUndefSelectorErr;
	*response = v;
	return noErr;
}
