/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_mixedmode.h"

#include <string.h>

enum {
	CONV_MASK = 0xF, CONV_PASCAL = 0, CONV_C = 1, CONV_REGISTER = 2, CONV_THINK_C = 5,
	RESULT_PHASE = 4, PARAM_PHASE = 6, SIZE_MASK = 3,
	/* a register-based procedure info: the result's size is the same two bits and the location of the result 5 bits after them;
	   the parameters follow from bit 11, 5 bits each, the size in the low two and a 3-bit register (kRegisterParameterPhase) */
	REG_RESULT_PHASE = 6, REG_MASK = 7, REG_PARAM_PHASE = 11, REG_PARAM_WIDTH = 5, REG_MAX_PARAMS = 5,
};

/* The size codes of Mixed Mode: 0 none, 1 one byte, 2 two bytes, 3 four bytes */
static unsigned size_of_code(uint32_t code)
{
	return code == 3 ? 4 : code;
}

enum cfm_mm_status cfm_procinfo_decode(uint32_t proc_info, struct cfm_procinfo *out)
{
	uint32_t conv = proc_info & CONV_MASK;
	unsigned i;

	memset(out, 0, sizeof *out);
	out->convention = conv;
	if (conv != CONV_PASCAL && conv != CONV_C && conv != CONV_THINK_C && conv != CONV_REGISTER)
		return CFM_MM_ERR_CONVENTION;
	out->result_size = size_of_code((proc_info >> RESULT_PHASE) & SIZE_MASK);
	if (conv == CONV_REGISTER) {
		/* A PowerPC routine with a register-based procedure information (a VBL task, a Time Manager task) gets its parameters in
		   r3 on, in the order of their numbers, as any PowerPC routine does; the registers the information names are the 68K
		   registers the Mixed Mode Manager fills them from (GUESS M5) */
		out->result_reg = (proc_info >> REG_RESULT_PHASE) & REG_MASK;
		for (i = 0; i < REG_MAX_PARAMS; i++) {
			uint32_t field = proc_info >> (REG_PARAM_PHASE + REG_PARAM_WIDTH * i), code = field & SIZE_MASK;

			if (code == 0)
				break;
			out->size[i] = (uint8_t)size_of_code(code);
			out->reg[i] = (uint8_t)((field >> 2) & REG_MASK);
			out->count++;
		}
		return CFM_MM_OK;
	}
	for (i = 0; i < CFM_MM_MAX_PARAMS; i++) {
		uint32_t code = (proc_info >> (PARAM_PHASE + 2 * i)) & SIZE_MASK;

		if (code == 0)
			break;
		out->size[i] = (uint8_t)size_of_code(code);
		out->count++;
	}
	return CFM_MM_OK;
}

const char *cfm_mm_message(enum cfm_mm_status status)
{
	switch (status) {
	case CFM_MM_OK:
		return "no error";
	case CFM_MM_ERR_M68K:
		return "this is a 68K routine and there is no 68K emulator";
	case CFM_MM_ERR_ISA:
		return "the instruction set architecture is neither 68K (0) nor PowerPC (1)";
	case CFM_MM_ERR_CONVENTION:
		return "the procedure information does not describe a stack-based routine";
	case CFM_MM_ERR_STACK_PARAMS:
		return "the routine takes more than eight parameters, or more than the six in registers and the caller's stack is "
			"not known";
	case CFM_MM_ERR_NOT_DESCRIPTOR:
		return "the pointer is not a routine descriptor made by NewRoutineDescriptor (68K code and static descriptors are "
			"not supported)";
	case CFM_MM_ERR_MEMORY:
		return "out of memory for a routine descriptor";
	}
	return "unknown error";
}

enum cfm_mm_status cfm_new_routine_descriptor(struct cfm_upp *u, uint32_t proc, uint32_t proc_info, uint32_t isa,
	uint32_t *descriptor)
{
	struct cfm_procinfo info;
	enum cfm_mm_status st;

	if (proc == 0) {
		*descriptor = 0;
		return CFM_MM_OK;
	}
	if (isa == CFM_ISA_M68K)
		return CFM_MM_ERR_M68K;  /* a 68K routine is made by the 68K engine's table (cfm_mm68k_ops), when the host has one */
	if (isa != CFM_ISA_POWERPC)
		return CFM_MM_ERR_ISA;
	st = cfm_procinfo_decode(proc_info, &info);
	if (st != CFM_MM_OK)
		return st;
	return cfm_upp_thunk(u, proc, descriptor) ? CFM_MM_OK : CFM_MM_ERR_MEMORY;
}

enum cfm_mm_status cfm_call_native(cfm_invoke invoke, void *ctx, uint32_t code, uint32_t proc_info, const uint32_t *args,
	unsigned available, uint32_t *result)
{
	struct cfm_procinfo info;
	uint32_t slots[CFM_INVOKE_ARGS] = { 0 }, r3;
	enum cfm_mm_status st = cfm_procinfo_decode(proc_info, &info);

	_Static_assert(CFM_MM_CALL_PARAMS <= CFM_INVOKE_ARGS, "the parameters fit in the registers of the call");
	if (st != CFM_MM_OK)
		return st;
	if (info.count > available || info.count > CFM_MM_CALL_PARAMS)
		return CFM_MM_ERR_STACK_PARAMS;
	memcpy(slots, args, info.count * sizeof slots[0]);
	r3 = invoke(ctx, code, slots);
	*result = info.result_size == 0 ? 0 : info.result_size == 4 ? r3 : r3 & ((1u << (8 * info.result_size)) - 1);
	return CFM_MM_OK;
}

enum cfm_mm_status cfm_call_universal(struct cfm_upp *u, cfm_invoke invoke, void *ctx, uint32_t proc,
	uint32_t proc_info, const uint32_t *args, unsigned available, uint32_t *result)
{
	struct cfm_procinfo info;
	enum cfm_mm_status st = cfm_procinfo_decode(proc_info, &info);

	if (st != CFM_MM_OK)
		return st;
	if (!cfm_upp_is_thunk(u, proc))
		return CFM_MM_ERR_NOT_DESCRIPTOR;
	return cfm_call_native(invoke, ctx, proc, proc_info, args, available, result);
}

int cfm_rd_nth(cfm_rd_read read, void *ctx, uint32_t upp, unsigned n, struct cfm_rd_record *out)
{
	uint32_t word, count, at, info, isa, flags, proc;

	if (!read(ctx, upp, 2, &word) || word != CFM_RD_TRAP_WORD || !read(ctx, upp + CFM_RD_COUNT_AT, 2, &count))
		return -1;
	/* routineCount is one less than the number of records (MixedMode.yaml) */
	if (n >= CFM_RD_MAX_RECORDS || n >= count + 1)
		return 0;
	at = upp + CFM_RD_HEADER + n * CFM_RD_RECORD;
	if (!read(ctx, at + CFM_RD_RECORD_PROCINFO, 4, &info) || !read(ctx, at + CFM_RD_RECORD_ISA, 1, &isa)
		|| !read(ctx, at + CFM_RD_RECORD_FLAGS, 2, &flags) || !read(ctx, at + CFM_RD_RECORD_PROC, 4, &proc))
		return -1;
	out->proc = proc; out->proc_info = info; out->flags = flags; out->isa = (uint8_t)isa;
	return 1;
}

int cfm_rd_parse(cfm_rd_read read, void *ctx, uint32_t upp, uint32_t want_isa, struct cfm_rd_record *out)
{
	struct cfm_rd_record r;
	unsigned n;
	int found = 0, rc;

	for (n = 0; (rc = cfm_rd_nth(read, ctx, upp, n, &r)) == 1; n++) {
		if (r.isa != CFM_ISA_M68K && r.isa != CFM_ISA_POWERPC)
			continue;
		if (!found || r.isa == want_isa) {
			*out = r;
			found = 1;
		}
	}
	return rc == 0 && found;
}

uint32_t cfm_rd_proc_address(uint32_t upp, const struct cfm_rd_record *r)
{
	return (r->flags & CFM_RD_FLAG_PROC_IS_RELATIVE) ? upp + r->proc : r->proc;
}

uint32_t cfm_pef_container_length(cfm_rd_read read, void *ctx, uint32_t at)
{
	/* the container header (Mac OS Runtime Architectures, "PEF Container Header"): tags at 0 and 4, sectionCount at 32 (2 bytes), then 40
	   bytes in all; each section header is 28 bytes with containerOffset at 20 and packedSize at 16 */
	enum { SECTION_COUNT = 32, HEADER = 40, SECTION = 28, PACKED = 16, OFFSET = 20, MAX_SECTIONS = 255 };
	uint32_t tag1, tag2, count, end, i;

	if (!read(ctx, at, 4, &tag1) || !read(ctx, at + 4, 4, &tag2) || tag1 != 0x4A6F7921u || tag2 != 0x70656666u
		|| !read(ctx, at + SECTION_COUNT, 2, &count) || count > MAX_SECTIONS)
		return 0;
	end = HEADER + SECTION * count;
	for (i = 0; i < count; i++) {
		uint32_t offset, packed;
		uint64_t last;

		if (!read(ctx, at + HEADER + SECTION * i + OFFSET, 4, &offset) || !read(ctx, at + HEADER + SECTION * i + PACKED, 4, &packed))
			return 0;
		last = (uint64_t)offset + packed;
		if (last > UINT32_MAX - at)
			return 0;
		if (last > end)
			end = (uint32_t)last;
	}
	return end;
}

static unsigned stack_slot(unsigned size)
{
	return size <= 2 ? 2 : 4;  /* a byte or a word takes 2 bytes on the 68K stack in the Pascal convention, a long 4 */
}

int cfm_mm_read_stack_args(cfm_rd_read read, void *ctx, uint32_t args_at, const struct cfm_procinfo *info, uint32_t *args,
	uint32_t *pop)
{
	unsigned i;
	uint32_t at, v, total = 0;

	if (info->convention == CFM_CONV_PASCAL) {
		for (i = 0; i < info->count; i++)
			total += stack_slot(info->size[i]);
		at = args_at + total;   /* the first parameter is the farthest from the return address */
		for (i = 0; i < info->count; i++) {
			at -= stack_slot(info->size[i]);
			if (!read(ctx, at, info->size[i], &v))   /* a byte is the first byte of its slot */
				return 0;
			args[i] = v;
		}
		*pop = total;
		return 1;
	}
	for (i = 0; i < info->count; i++) {
		if (!read(ctx, args_at + 4 * i, 4, &v))
			return 0;
		args[i] = info->size[i] == 1 ? v & 0xFFu : info->size[i] == 2 ? v & 0xFFFFu : v;
	}
	*pop = 0;
	return 1;
}
