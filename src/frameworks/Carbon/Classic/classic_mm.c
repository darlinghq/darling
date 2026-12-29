/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_mm.h"

#include <stdlib.h>
#include <string.h>

struct world {
	uint32_t start, length, a5;
};

static struct world worlds[CLASSIC_MM_MAX_WORLDS];
static unsigned world_count;

int classic_mm_register_world(uint32_t data_start, uint32_t length, uint32_t a5)
{
	unsigned i;
	uint64_t end = (uint64_t)data_start + length;

	if (length == 0 || end > 0x100000000ull || world_count == CLASSIC_MM_MAX_WORLDS)
		return 0;
	for (i = 0; i < world_count; i++)
		if (data_start < worlds[i].start + (uint64_t)worlds[i].length && worlds[i].start < end)
			return 0;
	worlds[world_count].start = data_start;
	worlds[world_count].length = length;
	worlds[world_count].a5 = a5;
	world_count++;
	return 1;
}

int classic_mm_unregister_world(uint32_t data_start)
{
	unsigned i;

	for (i = 0; i < world_count; i++) {
		if (worlds[i].start != data_start)
			continue;
		memmove(&worlds[i], &worlds[i + 1], (world_count - i - 1) * sizeof worlds[0]);
		world_count--;
		return 1;
	}
	return 0;
}

static const struct world *world_of(uint32_t address)
{
	unsigned i;

	for (i = 0; i < world_count; i++)
		if (address >= worlds[i].start && address - worlds[i].start < worlds[i].length)
			return &worlds[i];
	return NULL;
}

/* What a 68k record's procDescriptor is: a vector (*vector = 1, target filled), code (0) or half prepared (an error) */
static enum classic_mm_status classify(cfm_rd_read read, void *ctx, uint32_t addr_mask, uint32_t proc, struct classic_mm_target *t, int *vector)
{
	/* the address the program means: a 24-bit pointer's high byte holds Memory Manager flags */
	const uint32_t at = addr_mask ? proc & addr_mask : proc;
	const struct world *w = (at & 1) == 0 ? world_of(at) : NULL;
	uint32_t code, a5;

	*vector = 0;
	if (w == NULL) {
		t->pc = proc; t->a1 = 0; t->cframe = 0;
		return CLASSIC_MM_OK;
	}
	/* the vector (two longs) has to lie wholly in its world, whose A5 its second long holds */
	if ((uint64_t)at + 8 > (uint64_t)w->start + w->length || !read(ctx, at, 4, &code) || !read(ctx, at + 4, 4, &a5) || a5 != w->a5)
		return CLASSIC_MM_ERR_HALF_PREPARED;
	t->pc = code; t->a1 = at + 4; t->cframe = 1;
	*vector = 1;
	return CLASSIC_MM_OK;
}

enum classic_mm_status classic_mm_resolve(cfm_rd_read read, void *ctx, uint32_t addr_mask, uint32_t upp, struct classic_mm_target *out)
{
	struct cfm_rd_record r;
	struct classic_mm_target t = { 0 }, first = { 0 }, vec = { 0 }, ppc = { 0 };
	unsigned n, known = 0, n68 = 0, nvec = 0, nppc = 0;
	uint32_t word, proc;
	int rc, is_vector;

	/* not a RoutineDescriptor (or not readable: the engine faults on the call itself): a classic 68k pointer, RT 6-5, 6-6 */
	if (!read(ctx, upp, 2, &word) || word != CFM_RD_TRAP_WORD) {
		memset(out, 0, sizeof *out);
		out->pc = upp;
		return CLASSIC_MM_OK;
	}
	for (n = 0; (rc = cfm_rd_nth(read, ctx, upp, n, &r)) == 1; n++) {
		enum classic_mm_status st;

		if (r.isa != CFM_ISA_M68K && r.isa != CFM_ISA_POWERPC)
			continue;
		known++;
		proc = cfm_rd_proc_address(upp, &r);
		if (r.isa != CFM_ISA_M68K) {
			/* a PowerPC record: its procDescriptor is the routine's transition vector, a 32-bit address of the PowerPC side (no 24-bit mask) */
			if (nppc++ == 0) {
				ppc.pc = proc;
				ppc.proc_info = r.proc_info;
				ppc.is_descriptor = 1;
				ppc.powerpc = 1;
			}
			continue;
		}
		if ((st = classify(read, ctx, addr_mask, proc, &t, &is_vector)) != CLASSIC_MM_OK)
			return st;
		t.proc_info = r.proc_info;
		t.is_descriptor = 1;
		t.powerpc = 0;
		if (n68++ == 0)
			first = t;
		if (is_vector && nvec++ == 0)
			vec = t;
	}
	if (rc < 0 || known == 0)
		return CLASSIC_MM_ERR_RECORD;
	/* no 68k record: the PowerPC routine, when there is one record of it; several are the selector-dispatched form (RoutineRecord.selector).
	   A descriptor with both keeps the 68k record for a 68k caller (no mode switch). */
	if (n68 == 0) {
		if (nppc != 1)
			return CLASSIC_MM_ERR_POWERPC;
		*out = ppc;
		return CLASSIC_MM_OK;
	}
	/* several 68k records: a CFM-68K plus a classic 68k resource, RT 7-6 (the vector); more than one vector, or none, is the
	   selector-dispatched form (RoutineRecord.selector) */
	if (n68 > 1 && nvec != 1)
		return CLASSIC_MM_ERR_AMBIGUOUS;
	*out = n68 == 1 ? first : vec;
	return CLASSIC_MM_OK;
}

enum classic_mm_status classic_mm_collect_args(cfm_rd_read read, void *ctx, uint32_t sp, uint32_t proc_info, struct classic_mm_args *out)
{
	struct cfm_procinfo info;
	struct classic_mm_args a;

	if (cfm_procinfo_decode(proc_info, &info) != CFM_MM_OK)
		return CLASSIC_MM_ERR_PROCINFO;
	if (info.convention != CFM_CONV_PASCAL && info.convention != CFM_CONV_C && info.convention != CFM_CONV_THINK_C)
		return CLASSIC_MM_ERR_PROCINFO;
	memset(&a, 0, sizeof a);
	a.count = info.count;
	a.result_size = info.result_size;
	a.pascal = info.convention == CFM_CONV_PASCAL;
	if (!cfm_mm_read_stack_args(read, ctx, sp + 4, &info, a.args, &a.pop))
		return CLASSIC_MM_ERR_STACK;
	if (a.pascal && info.result_size != 0)
		a.result_at = sp + 4 + a.pop;
	*out = a;
	return CLASSIC_MM_OK;
}

/* The procedure information of the two Pascal ones (Figure 2-6): a result of 4 bytes (code 3 at bit 4), then 2 bits for each parameter from bit
   6, a 4-byte one 3, a 2-byte one 2. New: UniversalProcPtr (ProcPtr, ProcInfoType, ISAType); Dispose: void (UniversalProcPtr). ISAType is
   an unsigned char (PowerPC System Software, Summary of the Mixed Mode Manager), which is neither a Boolean, an enumeration nor a signed
   byte, so it is passed as a word with the value in the low-order byte (IM: Operating System Utilities, Trap Manager, the text after Table 8-1; GUESS M6),
   as the generated tables have it: the frame is read as a word and classic_mm_import_args keeps the low byte. */
enum { PROC_INFO_NEW = 0x30 | 3 << 6 | 3 << 8 | 2 << 10, PROC_INFO_DISPOSE = 3 << 6 };
/* Boolean (DialogPtr, EventRecord *, INTEGER *), Pascal: a 1-byte result (code 1 at bit 4) and three 4-byte parameters */
enum { PROC_INFO_STD_FILTER = 0x10 | 3 << 6 | 3 << 8 | 3 << 10 };

/* proc_info is the Pascal procedure information of a call that the import table collects the arguments of; 0 for the ones that read their own */
static const struct { const char *library, *symbol; uint32_t proc_info; } imports[CLASSIC_MM_APPEARANCE_FIRST] = {
	[CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR] = { "InterfaceLib", "NewRoutineDescriptor", PROC_INFO_NEW },
	[CLASSIC_MM_DISPOSE_ROUTINE_DESCRIPTOR] = { "InterfaceLib", "DisposeRoutineDescriptor", PROC_INFO_DISPOSE },
	[CLASSIC_MM_CALL_UNIVERSAL_PROC] = { "InterfaceLib", "CallUniversalProc", 0 },
	[CLASSIC_MM_NEW_GESTALT] = { "InterfaceLib", "NewGestalt", 0 },
};

/* The 30 of AppearanceLib are the generated rows (GUESS C109, C124, C125: names, procedure information and frames from
   tools/classic-gen/appearance-101.yaml). The header defines statics, so this is the one file that includes it. */
#include "classic_appearance_imports.h"
_Static_assert(CLASSIC_APPEARANCE_IMPORT_COUNT == CLASSIC_MM_APPEARANCE_COUNT, "an import of the table for each generated row");
_Static_assert(sizeof classic_appearance_imports / sizeof classic_appearance_imports[0] == CLASSIC_MM_APPEARANCE_COUNT,
	"the rows import_row reads are the count it bounds by");

/* The NavigationLib rows: the same, from navigation-10.yaml (GUESS C143, C convention); the callee pops the figure of the row. */
#include "classic_navigation_imports.h"
_Static_assert(CLASSIC_NAVIGATION_IMPORT_COUNT == CLASSIC_MM_NAVIGATION_COUNT, "an import of the table for each generated row");
_Static_assert(sizeof classic_navigation_imports / sizeof classic_navigation_imports[0] == CLASSIC_MM_NAVIGATION_COUNT,
	"the rows import_row reads are the count it bounds by");

/* The library, symbol and procedure information of an import, 0 when `which` is none */
static int import_row(int which, const char **library, const char **symbol, uint32_t *proc_info)
{
	if (which < 0 || which >= CLASSIC_MM_IMPORT_COUNT)
		return 0;
	if (which < CLASSIC_MM_APPEARANCE_FIRST) {
		*library = imports[which].library, *symbol = imports[which].symbol, *proc_info = imports[which].proc_info;
	} else if (which < CLASSIC_MM_NAVIGATION_FIRST) {
		const struct classic_appearance_import *a = &classic_appearance_imports[which - CLASSIC_MM_APPEARANCE_FIRST];

		*library = a->library, *symbol = a->name, *proc_info = a->proc_info;
	} else if (which == CLASSIC_MM_STD_FILTER_PROC) {
		*library = "InterfaceLib", *symbol = "StdFilterProc", *proc_info = PROC_INFO_STD_FILTER;
	} else {
		const struct classic_navigation_import *n = &classic_navigation_imports[which - CLASSIC_MM_NAVIGATION_FIRST];

		*library = n->library, *symbol = n->name, *proc_info = n->proc_info;
	}
	return 1;
}

const char *classic_mm_import_name(enum classic_mm_import which)
{
	const char *library, *symbol;
	uint32_t proc_info;

	return import_row((int)which, &library, &symbol, &proc_info) ? symbol : "";
}

int classic_mm_import_find(const char *library, const char *symbol)
{
	const char *l, *s;
	uint32_t proc_info;
	int i;

	for (i = 0; import_row(i, &l, &s, &proc_info); i++)
		if (strcmp(library, l) == 0 && strcmp(symbol, s) == 0)
			return i;
	return -1;
}

int classic_mm_import_has_library(const char *library)
{
	const char *l, *s;
	uint32_t proc_info;
	int i;

	for (i = 0; import_row(i, &l, &s, &proc_info); i++)
		if (strcmp(library, l) == 0)
			return 1;
	return 0;
}

int classic_mm_import_find_symbol(const char *symbol)
{
	const char *l, *s;
	uint32_t proc_info;
	int i;

	for (i = 0; import_row(i, &l, &s, &proc_info); i++)
		if (strcmp(symbol, s) == 0)
			return i;
	return -1;
}

uint32_t classic_mm_appearance_call(enum classic_mm_import which, const struct classic_glue_env *env, const uint32_t *args)
{
	return classic_appearance_imports[which - CLASSIC_MM_APPEARANCE_FIRST].call(env, args);
}

uint32_t classic_mm_navigation_call(enum classic_mm_import which, const struct classic_glue_env *env, const uint32_t *args)
{
	return classic_navigation_imports[which - CLASSIC_MM_NAVIGATION_FIRST].call(env, args);
}

enum classic_mm_status classic_mm_import_args(cfm_rd_read read, void *ctx, enum classic_mm_import which, uint32_t sp,
	struct classic_mm_import_call *out)
{
	struct classic_mm_import_call c;
	struct cfm_procinfo info;
	uint32_t pop;

	memset(&c, 0, sizeof c);
	switch (which) {
	case CLASSIC_MM_CALL_UNIVERSAL_PROC:
		if (!read(ctx, sp + 4, 4, &c.upp) || !read(ctx, sp + 8, 4, &c.proc_info))
			return CLASSIC_MM_ERR_STACK;
		if (cfm_procinfo_decode(c.proc_info, &info) != CFM_MM_OK)
			return CLASSIC_MM_ERR_PROCINFO;
		info.convention = CFM_CONV_C;  /* the caller is C code whatever the routine's own convention is */
		c.a.count = info.count;
		c.a.result_size = info.result_size;
		if (!cfm_mm_read_stack_args(read, ctx, sp + 12, &info, c.a.args, &pop))
			return CLASSIC_MM_ERR_STACK;
		break;
	case CLASSIC_MM_NEW_GESTALT:  /* the C frame (RT 5-5, GUESS C105): selector then the routine's pointer, as longs; the callee pops them, OSErr in D0 */
		if (!read(ctx, sp + 4, 4, &c.a.args[0]) || !read(ctx, sp + 8, 4, &c.a.args[1]))
			return CLASSIC_MM_ERR_STACK;
		c.a.count = 2;
		c.a.pop = 8;
		break;
	default: {  /* the others: the table's procedure information gives the frame (Pascal for Appearance, C for Navigation) */
		const char *library, *symbol;
		uint32_t proc_info;

		if (!import_row((int)which, &library, &symbol, &proc_info) || proc_info == 0)
			return CLASSIC_MM_ERR_RECORD;
		if (classic_mm_collect_args(read, ctx, sp, proc_info, &c.a) != CLASSIC_MM_OK)
			return CLASSIC_MM_ERR_STACK;
		c.proc_info = proc_info;
		if (which == CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR)
			c.a.args[2] &= 0xFFu;  /* the isa: the low-order byte of its word (PROC_INFO_NEW) */
		if (which >= CLASSIC_MM_NAVIGATION_FIRST && which != CLASSIC_MM_STD_FILTER_PROC)  /* a C frame: collect_args read longs and pops none; the callee pops the generated figure */
			c.a.pop = classic_navigation_imports[which - CLASSIC_MM_NAVIGATION_FIRST].callee_pops;
	}
	}
	*out = c;
	return CLASSIC_MM_OK;
}

/* The trap form's procedure information: New is UniversalProcPtr (ProcPtr, ProcInfoType, ISAType) with the ISA a 1-byte parameter (in the high
   byte of its slot, as Pascal passes a byte), Dispose is void (UniversalProcPtr) */
enum { PROC_INFO_NEW_TRAP = 0x30 | 3 << 6 | 3 << 8 | 1 << 10 };

enum classic_mm_status classic_mm_trap_args(cfm_rd_read read, void *ctx, unsigned selector, uint32_t sp, struct classic_mm_args *out)
{
	if (selector == CLASSIC_MM_TRAP_NEW)
		return classic_mm_collect_args(read, ctx, sp, PROC_INFO_NEW_TRAP, out);
	if (selector == CLASSIC_MM_TRAP_DISPOSE)
		return classic_mm_collect_args(read, ctx, sp, PROC_INFO_DISPOSE, out);
	return CLASSIC_MM_ERR_SELECTOR;
}

void classic_mm_pool_free(struct classic_mm_pool *pool)
{
	free(pool->made);
	memset(pool, 0, sizeof *pool);
}

enum classic_mm_status classic_mm_new_descriptor(struct classic_mm_pool *pool, const struct classic_mm_mem *mem, uint32_t proc,
	uint32_t proc_info, uint32_t isa, uint32_t *upp)
{
	struct cfm_procinfo info;
	struct classic_mm_made *grown;
	uint8_t *host;
	uint32_t guest;
	size_t i;

	*upp = 0;
	if (proc == 0)
		return CLASSIC_MM_OK;
	if (isa != CFM_ISA_M68K && isa != CFM_ISA_POWERPC)
		return CLASSIC_MM_ERR_ISA;
	if (cfm_procinfo_decode(proc_info, &info) != CFM_MM_OK)
		return CLASSIC_MM_ERR_PROCINFO;
	for (i = 0; i < pool->count; i++)
		if (pool->made[i].proc == proc && pool->made[i].proc_info == proc_info && pool->made[i].isa == isa) {
			*upp = pool->made[i].upp;
			return CLASSIC_MM_OK;
		}
	if (pool->count == pool->capacity) {
		size_t cap = pool->capacity ? 2 * pool->capacity : 16;

		if (!(grown = realloc(pool->made, cap * sizeof *grown)))
			return CLASSIC_MM_ERR_MEMORY;
		pool->made = grown;
		pool->capacity = cap;
	}
	if (!mem->alloc(mem->ctx, CFM_RD_HEADER + CFM_RD_RECORD, &host, &guest))
		return CLASSIC_MM_ERR_MEMORY;
	host[0] = CFM_RD_TRAP_WORD >> 8;
	host[1] = CFM_RD_TRAP_WORD & 0xFF;
	host[2] = 7;  /* kRoutineDescriptorVersion */
	host[CFM_RD_COUNT_AT + 1] = 0;  /* routineCount is one less than the records */
	for (i = 0; i < 4; i++) {
		host[CFM_RD_HEADER + CFM_RD_RECORD_PROCINFO + i] = (uint8_t)(proc_info >> (24 - 8 * i));
		host[CFM_RD_HEADER + CFM_RD_RECORD_PROC + i] = (uint8_t)(proc >> (24 - 8 * i));
	}
	host[CFM_RD_HEADER + CFM_RD_RECORD_ISA] = (uint8_t)isa;
	host[CFM_RD_HEADER + CFM_RD_RECORD_FLAGS + 1] = 0x04;  /* kUseNativeISA */
	pool->made[pool->count++] = (struct classic_mm_made){ proc, proc_info, isa, guest };
	*upp = guest;
	return CLASSIC_MM_OK;
}

const char *classic_mm_message(enum classic_mm_status status)
{
	switch (status) {
	case CLASSIC_MM_OK: return "ok";
	case CLASSIC_MM_ERR_RECORD: return "Mixed Mode: a routine descriptor that cannot be read";
	case CLASSIC_MM_ERR_POWERPC: return "Mixed Mode: a routine descriptor with several PowerPC records and no 68k one (the selector-dispatched form) is not supported";
	case CLASSIC_MM_ERR_AMBIGUOUS: return "Mixed Mode: a routine descriptor with several 68k records that are not one CFM-68K vector and classic code (selector-dispatched) is not supported";
	case CLASSIC_MM_ERR_PROCINFO: return "Mixed Mode: the procedure information of a call through a descriptor is not a stack-based convention";
	case CLASSIC_MM_ERR_STACK: return "Mixed Mode: the arguments of a call through a descriptor cannot be read";
	case CLASSIC_MM_ERR_ISA: return "the instruction set architecture is neither 68K (0) nor PowerPC (1)";
	case CLASSIC_MM_ERR_SELECTOR: return "Mixed Mode: a selector of _MixedModeDispatch that is not served (only NewRoutineDescriptor and DisposeRoutineDescriptor are)";
	case CLASSIC_MM_ERR_MEMORY: return "no memory for a routine descriptor";
	case CLASSIC_MM_ERR_HALF_PREPARED: return "Mixed Mode: a transition vector inside a CFM-68K data section that does not lie in it or hold that section's A5";
	}
	return "Mixed Mode: unknown failure";
}
