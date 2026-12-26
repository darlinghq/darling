/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic Gestalt front and SysEnvirons. The values are those of Inside Macintosh: Operating System Utilities,
   Gestalt Manager (the selector list and its response values, then SysEnvRec and SysEnvirons); every choice the book
   leaves open is a row of GUESS.tsv. */
#include <string.h>

#include "classic_be.h"
#include "classic_callback.h"
#include "classic_gestalt.h"
#include "classic_internal.h"

enum {
	noErr = 0, paramErr = -50,
	memFullErr = -108,
	gestaltUnknownErr = -5550, gestaltUndefSelectorErr = -5551, gestaltDupSelectorErr = -5552,
	envNotPresent = -5500, envBadVers = -5501, envVersTooBig = -5502,
};

/* The response values: Inside Macintosh gives each as the number of an attribute bit or as a value. */
enum { NO_FPU = 0, FPU_68881 = 1, FPU_68882 = 2, FPU_68040 = 3 };
enum { NO_MMU = 0, MMU_68030 = 3, MMU_68040 = 4 };
enum { ADDR_32_BIT_ADDRESSING = 1u << 0, ADDR_32_BIT_SYS_ZONE = 1u << 1, ADDR_32_BIT_CAPABLE = 1u << 2 };
/* gestaltMachineType values (Inside Macintosh Operating System Utilities, Gestalt Manager, "Machine Type") */
enum { MACH_PLUS = 4, MACH_II = 6, MACH_II_CI = 11, MACH_QUADRA_700 = 22 };
/* SysEnvRec machineType values (Inside Macintosh Operating System Utilities, Gestalt Manager, "The System Environment Record"): a model
   after the Macintosh IIfx, the Quadra 700 among them, is envMachUnknown */
enum { ENV_MACH_UNKNOWN = 0, ENV_MAC_PLUS = 2, ENV_MAC_II = 4, ENV_MAC_II_CI = 9 };
enum { SYSA_68K = 1 };  /* Multiversal Gestalt.yaml: gestalt68k */
/* gestaltVersion ('vers'): the version of the Gestalt Manager, in the low-order word; "the current version is 1" (Inside Macintosh: Operating
   System Utilities, Gestalt Manager, Environmental Selectors) */
enum { GESTALT_MGR_VERSION = 1 };
enum { COMPONENT_MGR_VERSION = 3 };
enum { QD_32_BIT_13 = 0x0230 };  /* IM: version 1.3 of 32-Bit QuickDraw is revision 2.3, response $0230 */
enum { QDRW_COLOR_DEEP_DIRECT = 1u << 0 | 1u << 1 | 1u << 2 };  /* gestaltHasColor, HasDeepGWorlds, HasDirectPixMaps */
enum { SYSV_761 = 0x0761, SYSV_81 = 0x0810, APPEARANCE_EXISTS = 1u << 0, APPEARANCE_101 = 0x0101, CFM_PRESENT = 1u << 0 };
enum { STD_FILE_58 = 1u << 0 };  /* gestaltStandardFileAttr: bit 0 is gestaltStandardFile58, the enhanced Standard File calls (StandardGetFile, CustomGetFile) */
/* 'qtim', a NumVersion: QuickTime 7.7.3, what CarbonCore's Gestalt.cpp answers a Mach-O program */
enum { QUICKTIME_VERSION = 0x07738000 };
/* gestaltSoundAttr: stereo (bit 0), stereo mixing (1), the Sound Input Manager (3), 16-bit sound I/O (7), SndPlayDoubleBuffer (10), more than one
   channel (11) and 16-bit audio (12); no bit for an input device */
enum { SOUND_ATTRIBUTES = 1u << 0 | 1u << 1 | 1u << 3 | 1u << 7 | 1u << 10 | 1u << 11 | 1u << 12 };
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
	uint8_t machine;  /* 'mach': the machine type that the model stands for, GUESS C79 */
	uint8_t env_machine;  /* SysEnvRec machineType of the same machine, in SysEnvirons' own numbering (GUESS C29) */
} MODELS[] = {
	{ CLASSIC_MODEL_68000, 0, 1, NO_FPU, NO_MMU, 0, MACH_PLUS, ENV_MAC_PLUS },
	{ CLASSIC_MODEL_68010, 1, 2, NO_FPU, NO_MMU, 0, MACH_PLUS, ENV_MAC_PLUS },
	{ CLASSIC_MODEL_68020, 2, 3, FPU_68881, NO_MMU, ADDR_32_BIT_ADDRESSING | ADDR_32_BIT_SYS_ZONE | ADDR_32_BIT_CAPABLE, MACH_II, ENV_MAC_II },
	{ CLASSIC_MODEL_68030, 3, 4, FPU_68882, MMU_68030, ADDR_32_BIT_ADDRESSING | ADDR_32_BIT_SYS_ZONE | ADDR_32_BIT_CAPABLE, MACH_II_CI, ENV_MAC_II_CI },
	{ CLASSIC_MODEL_68040, 4, 5, FPU_68040, MMU_68040, ADDR_32_BIT_ADDRESSING | ADDR_32_BIT_SYS_ZONE | ADDR_32_BIT_CAPABLE, MACH_QUADRA_700,
		ENV_MACH_UNKNOWN },
};

static struct {
	int ready;
	int cfm68k;
	size_t model;
} env;

/* The selector functions that NewGestalt registered. A real System's registry is unbounded; 16 is more than a program of the period registers (GUESS C105). */
enum { MAX_REGISTERED = 16 };
static struct registered {
	uint32_t selector, proc_info;
	uint8_t reg;  /* a register-based 68k selector function (NewGestalt trap): D0 in, A0 and D0 out; else proc_info says (CFM-68K) */
	struct classic_cb_slot slot;
} registry[MAX_REGISTERED];
static unsigned registered_count;

void classic_gestalt_reset(void)
{
	memset(registry, 0, sizeof registry);
	registered_count = 0;
}

static const struct registered *registered_for(uint32_t selector)
{
	unsigned i;

	for (i = 0; i < registered_count; i++)
		if (registry[i].selector == selector)
			return &registry[i];
	return NULL;
}

enum classic_status classic_gestalt_init(enum classic_kind kind, enum classic_model model)
{
	size_t i;

	if (kind == CLASSIC_KIND_PPC)
		return CLASSIC_ERR_ARG;
	classic_gestalt_reset();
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
	int appearance = env.cfm68k;  /* CFM-68K programs see Mac OS 8.1 with the 30 Appearance 1.0.1 routines served; classic 68k stays 7.6.1 (Q11) */

	switch (sel) {
	case SEL('s', 'y', 's', 'v'): *v = appearance ? SYSV_81 : SYSV_761; return 1;
	case SEL('m', 'a', 'c', 'h'): *v = MODELS[env.model].machine; return 1;
	case SEL('c', 'p', 'u', 't'): *v = MODELS[env.model].cput; return 1;
	case SEL('p', 'r', 'o', 'c'): *v = MODELS[env.model].proc; return 1;
	case SEL('f', 'p', 'u', ' '): *v = MODELS[env.model].fpu; return 1;
	case SEL('m', 'm', 'u', ' '): *v = MODELS[env.model].mmu; return 1;
	case SEL('a', 'd', 'd', 'r'): *v = MODELS[env.model].addr; return 1;
	case SEL('c', 'p', 'n', 't'): *v = COMPONENT_MGR_VERSION; return 1;  /* classic_components.c (GUESS CD13) */
	case SEL('q', 'd', ' ', ' '): *v = QD_32_BIT_13; return 1;
	case SEL('q', 'd', 'r', 'w'): *v = QDRW_COLOR_DEEP_DIRECT; return 1;
	case SEL('q', 't', 'i', 'm'): *v = QUICKTIME_VERSION; return 1;  /* the Movie Toolbox traps are served */
	case SEL('r', 'o', 'm', 'v'): *v = classic_rom_version(MODELS[env.model].model); return 1;
	case SEL('s', 'y', 's', 'a'): *v = SYSA_68K; return 1;
	case SEL('r', 's', 'r', 'c'): *v = RSRC_NO_PARTIAL_RESOURCES; return 1;
	case SEL('k', 'b', 'd', ' '): *v = KBD_EXT_ADB; return 1;
	case SEL('a', 'p', 'p', 'r'): *v = APPEARANCE_EXISTS; return appearance;
	case SEL('a', 'p', 'v', 'r'): *v = APPEARANCE_101; return appearance;
	case SEL('s', 'n', 'd', ' '): *v = SOUND_ATTRIBUTES; return 1;  /* GUESS SD6 */
	case SEL('s', 't', 'd', 'f'): *v = STD_FILE_58; return 1;  /* classic_stdfile.c serves the enhanced calls too (Operating System Utilities, Gestalt Manager: 'stdf') */
	case SEL('v', 'e', 'r', 's'): *v = GESTALT_MGR_VERSION; return 1;  /* programs call it to find out that Gestalt itself works */
	case SEL('c', 'f', 'r', 'g'): *v = CFM_PRESENT; return 1;  /* every classic kind: _CodeFragmentDispatch is served (C7, GUESS C35) */
	default: return 0;
	}
}

int16_t classic_gestalt_new(const struct classic_glue_env *genv, uint32_t selector, uint32_t proc, uint32_t proc_info)
{
	int32_t v;

	if (!env.ready)
		return gestaltUnknownErr;
	if (proc == 0 || genv->call68k == NULL)  /* no routine to call, or no engine to call it on (as classic_cb_bind) */
		return paramErr;
	if (serves(selector, &v) || registered_for(selector))
		return gestaltDupSelectorErr;
	if (registered_count == MAX_REGISTERED)
		return memFullErr;
	registry[registered_count].selector = selector;
	registry[registered_count].proc_info = proc_info;
	registry[registered_count].slot.proc = proc;
	registry[registered_count].slot.env = *genv;
	registered_count++;
	return noErr;
}

/* NewGestalt as the trap $A3AD makes it (Inside Macintosh: Operating System Utilities, Gestalt Manager, "NewGestalt" and "MySelectorFunction"):
   proc is the address of a selector function that takes the selector in D0 and gives the response in A0 and the OSErr in D0. The registry is
   the one of classic_gestalt_new; the function runs on the engine through env->call68k_regs. Not enforced: the book wants the function in the
   system heap (gestaltLocationErr otherwise), and a program that keeps it in its own heap is served too (GUESS C147). */
int16_t classic_gestalt_new_reg(const struct classic_glue_env *genv, uint32_t selector, uint32_t proc)
{
	int32_t v;

	if (!env.ready)
		return gestaltUnknownErr;
	if (proc == 0 || genv->call68k_regs == NULL)
		return paramErr;
	if (serves(selector, &v) || registered_for(selector))
		return gestaltDupSelectorErr;
	if (registered_count == MAX_REGISTERED)
		return memFullErr;
	registry[registered_count].selector = selector;
	registry[registered_count].reg = 1;
	registry[registered_count].slot.proc = proc;
	registry[registered_count].slot.env = *genv;
	registered_count++;
	return noErr;
}

/* ReplaceGestalt ($A5AD): a registered selector function is replaced and the old one's address comes back. A selector that the table answers
   gets a registered function too, which then answers first; its "old function" has no address, so *old is 0 (GUESS C148). A selector nobody
   answers is gestaltUndefSelectorErr. */
int16_t classic_gestalt_replace(const struct classic_glue_env *genv, uint32_t selector, uint32_t proc, uint32_t *old)
{
	int32_t v;
	struct registered *f = NULL;
	unsigned i;

	*old = 0;
	if (!env.ready)
		return gestaltUnknownErr;
	if (proc == 0 || genv->call68k_regs == NULL)
		return paramErr;
	for (i = 0; i < registered_count; i++)
		if (registry[i].selector == selector)
			f = &registry[i];
	if (f == NULL) {
		if (!serves(selector, &v))
			return gestaltUndefSelectorErr;
		if (registered_count == MAX_REGISTERED)
			return memFullErr;
		f = &registry[registered_count++];
		f->selector = selector;
	} else if (f->reg) {
		*old = f->slot.proc;
	} else {
		return paramErr;  /* a CFM-68K descriptor: not replaced by an address */
	}
	f->reg = 1;
	f->proc_info = 0;
	f->slot.proc = proc;
	f->slot.env = *genv;
	return noErr;
}

/* Runs the selector function: the response goes to it by address, in a 4-byte block in guest byte order that the engine copies back */
static int16_t run_selector_function(const struct registered *f, int32_t *response)
{
	uint8_t block[4] = { 0 };
	uint32_t d0 = 0, a0 = 0;
	const uint32_t args[2] = { f->selector, 0 };  /* argument 1 is the block's guest address, which the engine fills in */
	const struct classic_cb_buf buf = { 1, block, sizeof block, 0 };
	uint32_t result = 0;
	int16_t err;

	if (f->reg) {  /* the registers of the 68k interface: the selector in D0, the response in A0 and the result in D0 on return */
		if (f->slot.env.call68k_regs(f->slot.env.call_ctx, f->slot.proc, f->selector, &d0, &a0) != NULL) {
			*response = 0;
			return gestaltUnknownErr;
		}
		err = (int16_t)d0;
		*response = err == noErr ? (int32_t)a0 : 0;
		return err;
	}
	/* not classic_cb_invoke, which answers 0 when the engine could not run the routine: that would read as noErr (IM: Could not obtain the response) */
	if (f->slot.env.call68k(f->slot.env.call_ctx, f->slot.proc, f->proc_info, args, &buf, 1, &result) != NULL) {
		*response = 0;
		return gestaltUnknownErr;
	}
	err = (int16_t)result;
	*response = err == noErr ? (int32_t)classic_get32(block) : 0;
	return err;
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
	{
		const struct registered *f = registered_for((uint32_t)selector);

		if (f)  /* a registered function answers first, so that ReplaceGestalt can take over a selector of the table */
			return run_selector_function(f, response);
	}
	if (!serves((uint32_t)selector, &v))
		return gestaltUndefSelectorErr;
	*response = v;
	return noErr;
}

/* SysEnvRec (Gestalt Manager, The System Environment Record): INTEGER fields and BOOLEAN bytes, 16 bytes, the booleans
   padded to a word each. */
enum { ENV_VERSION_AT = 0, ENV_MACHINE_AT = 2, ENV_SYSTEM_VERSION_AT = 4, ENV_PROCESSOR_AT = 6, ENV_HAS_FPU_AT = 8,
	ENV_HAS_COLOR_QD_AT = 9, ENV_KEYBOARD_AT = 10, ENV_APPLETALK_AT = 12, ENV_SYS_VREFNUM_AT = 14 };
enum { CUR_SYS_ENV_VERS = 2, DEFAULT_VOLUME_VREFNUM = 0 };

/* Gestalt as a classic System answers it, 0 where the selector has no answer. */
static int32_t gestalt_or_0(uint32_t selector)
{
	int32_t v;

	return ClassicGestalt((int32_t)selector, &v) == noErr ? v : 0;
}

int16_t ClassicSysEnvirons(int16_t versionRequested, void *theWorld)
{
	uint8_t *w = theWorld;

	if (!w)
		return paramErr;
	if (!env.ready)
		return envNotPresent;
	if (versionRequested <= 0)
		return envBadVers;
	/* A version above 2 is answered with the version 2 record and its own version, as the book says a later revision
	   would (GUESS C37). */
	classic_put16(w + ENV_VERSION_AT, (uint16_t)(versionRequested > CUR_SYS_ENV_VERS ? CUR_SYS_ENV_VERS : versionRequested));
	/* the machine the CPU model stands for, as 'mach' names it; a CFM-68K process is on a PowerPC machine (GUESS TB4) */
	classic_put16(w + ENV_MACHINE_AT, env.cfm68k ? ENV_MACH_UNKNOWN : MODELS[env.model].env_machine);
	classic_put16(w + ENV_SYSTEM_VERSION_AT, (uint16_t)gestalt_or_0(SEL('s', 'y', 's', 'v')));
	classic_put16(w + ENV_PROCESSOR_AT, (uint16_t)gestalt_or_0(SEL('p', 'r', 'o', 'c')));
	w[ENV_HAS_FPU_AT] = gestalt_or_0(SEL('f', 'p', 'u', ' ')) != NO_FPU;
	w[ENV_HAS_COLOR_QD_AT] = (gestalt_or_0(SEL('q', 'd', ' ', ' ')) & 0xFF00) != 0;  /* a major revision of 1 or 2 is Color QuickDraw */
	classic_put16(w + ENV_KEYBOARD_AT, (uint16_t)gestalt_or_0(SEL('k', 'b', 'd', ' ')));
	classic_put16(w + ENV_APPLETALK_AT, 0);  /* AppleTalk is not loaded: no driver version */
	classic_put16(w + ENV_SYS_VREFNUM_AT, (uint16_t)DEFAULT_VOLUME_VREFNUM);
	return versionRequested > CUR_SYS_ENV_VERS ? envVersTooBig : noErr;
}
