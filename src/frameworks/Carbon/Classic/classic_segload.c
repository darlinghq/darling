/* SPDX-License-Identifier: GPL-3.0-only */
/* The Segment Loader's native routines. Sources:
   - Mac OS Runtime Architectures (RT), chapter 10: Figure 10-5 (p. 10-11) loaded jump table entry ("segment number,
     JMP abs.L address"); Figures 10-8 to 10-11 (pp. 10-20 to 10-24) far-model jump table entries ("segment number, _LoadSeg,
     4-byte offset" from segment start) and 40-byte 0xFFFF segment header; "Format of Relocation Information" (pp. 10-25 to
     10-26) compressed A5 and segment relocation delta streams. Inside Macintosh: Processes, Segment Manager Figure 7-4 (p. 7-8)
     labels the loaded entry's first word "offset"; the two conflict and RT wins (UnloadSeg needs the number back).
   - Inside Macintosh: Processes, Segment Manager (chapter 7, public PDF): near unloaded entry (Figure 7-3), 4-byte segment
     header (jump-table offset and entry count), _LoadSeg (stack: segment number word in near entries; return address only in
     far entries), UnloadSeg(routineAddr: Ptr) and its warning against unloading code in the call chain (7-8, 7-9), "the last
     6 bytes of an entry always execute", CurJTOffset (7-11).
   - Where a routine's offset counts from is GUESS C38 (near model: after the 4-byte header, cross-checked against Executor
     src/segment.cpp:314 and Retro68 Elf2Mac/Object.cc) and C53 (far model: from start of resource, 40-byte header included).
     Far-model LoadSeg detection, relocation policies, and RTLib deferral are GUESS C52, C54, and C55.
   - Inside Macintosh: Files, Introduction to File Management, GetAppParms (p. 1-58) and the Finder information (p. 1-58, 1-59);
     Processes, Process Manager, ExitToShell; Memory, Memory Management Utilities, "Manipulating the Processor Caches"
     (pp. 4-28 to 4-33) for _HWPriv; Multiversal's SegmentLdr.yaml (MIT) for the signatures. CountAppFiles, GetAppFiles and
     ClrAppFiles have no trap word there: they are library glue over AppParmHandle, so they run in the application and need
     only the list that GetAppParms hands out: empty, or the documents the launcher was given (classic_segload_set_files).
   Entries here are 8 bytes. Unloaded near: offset word, MOVE.W #n,-(SP) (0x3F3C n), _LoadSeg (0xA9F0). Unloaded far:
   n, _LoadSeg (0xA9F0), 4-byte offset. Loaded: n, JMP abs.L (0x4EF9 address). Calls enter 2 bytes in, running the last 6. */
#include <stdlib.h>
#include <string.h>

#include "classic_be.h"
#include "classic_internal.h"
#include "classic_segload.h"

#define JT_ENTRY 8u
#define SEG_HEADER 4u
#define SEG_FAR_HEADER 40u /* Mac OS Runtime Architectures (RT) Figure 10-11 */
#define SEG_FAR 0xFFFFu    /* the far-model header (task L3b) */
#define SEG_CFM68K 0xFFFDu /* the CFM-68K header (RT Figure 9-1): its %_segLoader patches _LoadSeg, we never load it */
#define FAR_NEAR_OFF 4u
#define FAR_NEAR_CNT 8u
#define FAR_FAR_OFF 12u
#define FAR_FAR_CNT 16u
#define FAR_A5_RELOC 20u
#define FAR_A5_VAL 24u
#define FAR_PC_RELOC 28u
#define FAR_LOAD_ADDR 32u
#define OP_PUSH_W 0x3F3Cu  /* MOVE.W #n,-(SP) */
#define OP_JMP_L 0x4EF9u
#define TRAP_LOADSEG 0xA9F0u
#define APP_NAME_BYTES 34u    /* CurApName */
#define APP_NAME_MAX 33u      /* the longest Pascal string it holds */
#define APP_FILE_NAME_MAX 63u  /* the longest name of an AppFile, that of a file specification */
/* a master pointer, then the Finder information: message word, count word and a record per file of at most 72 bytes */
#define APP_FILES_BYTES (8u + CLASSIC_MAX_APP_FILES * 72u)

static uint8_t *guest(const struct classic_segloader *sl, uint32_t address, uint32_t length, const char *what, struct classic_error *err)
{
	uint8_t *p = sl->io.at(sl->io.ctx, address, length);

	if (!p)
		classic_fail(err, CLASSIC_ERR_HOST, "%s: %u bytes at 0x%08x are not guest memory", what, length, address);
	return p;
}

/* A5 plus CurJTOffset, which the application may read and the loader trusts as the Segment Manager does (7-11). */
static uint32_t jt_start(const struct classic_segloader *sl)
{
	return sl->img->a5 + classic_get16(sl->cur_jt_offset);
}

/* The host pointer of the jump-table entry at that address, which must be one: inside the table, at a multiple of 8. */
static uint8_t *entry_at(const struct classic_segloader *sl, uint32_t address, const char *what, struct classic_error *err)
{
	uint32_t from = address - jt_start(sl);

	if (address < jt_start(sl) || from >= sl->img->jt_length || from % JT_ENTRY) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "%s: 0x%08x is not a jump table entry (the table is %u bytes at 0x%08x)", what, address,
			sl->img->jt_length, jt_start(sl));
		return NULL;
	}
	return guest(sl, address, JT_ENTRY, what, err);
}

static struct classic_seg *seg_of(struct classic_segloader *sl, int16_t id)
{
	uint32_t i;

	for (i = 0; i < sl->nsegs; i++)
		if (sl->segs[i].id == id)
			return &sl->segs[i];
	return NULL;
}

static int is_unloaded(const uint8_t *e, int16_t id)
{
	return classic_get16(e + 2) == OP_PUSH_W && (int16_t)classic_get16(e + 4) == id && classic_get16(e + 6) == TRAP_LOADSEG;
}

static int is_far_unloaded(const uint8_t *e, int16_t id)
{
	return (int16_t)classic_get16(e) == id && classic_get16(e + 2) == TRAP_LOADSEG;
}

static int is_loaded(const uint8_t *e, int16_t id)
{
	return classic_get16(e + 2) == OP_JMP_L && (int16_t)classic_get16(e) == id;
}

static uint32_t seg_offset_base(const struct classic_seg *seg)
{
	return seg->address + (seg->far_model ? 0u : SEG_HEADER);
}

int classic_segload_locate(const struct classic_segloader *sl, uint32_t pc, int16_t *id, uint32_t *offset)
{
	uint32_t i;

	for (i = 0; sl->segs != NULL && i < sl->nsegs; i++) {
		const struct classic_seg *seg = &sl->segs[i];

		if (seg->loaded && pc >= seg_offset_base(seg) && pc - seg->address < seg->length) {
			*id = seg->id;
			*offset = pc - seg_offset_base(seg);
			return 1;
		}
	}
	return 0;
}

/* Routine offsets count from after the 4-byte header in near-model segments (C38) and from the start of the
   resource (40-byte header included, so >= 0x28) in far-model segments (C53, RT 10-20). */
static int offset_in(const struct classic_seg *seg, uint32_t offset, int far_entry)
{
	if (!far_entry && offset > 0xFFFFu)
		return 0;
	if (seg->far_model)
		return offset >= SEG_FAR_HEADER && offset < seg->length;
	return offset < seg->length - SEG_HEADER;
}

static int far_jt_range(const struct classic_segloader *sl, int16_t id, uint32_t a5_off, uint32_t count,
	uint32_t *first_out, struct classic_error *err)
{
	uint32_t cur_jt = classic_get16(sl->cur_jt_offset), jt_length = sl->img->jt_length;
	uint32_t first;

	if (count == 0) {
		*first_out = 0;
		return 1;
	}
	if (a5_off < cur_jt || a5_off - cur_jt > jt_length) {
		classic_fail(err, CLASSIC_ERR_RESOURCE,
			"_LoadSeg: CODE %d puts %u entries at A5+%u, outside the %u-byte jump table at A5+%u",
			id, count, a5_off, jt_length, cur_jt);
		return 0;
	}
	first = a5_off - cur_jt;
	if (first % JT_ENTRY || count > (jt_length - first) / JT_ENTRY) {
		classic_fail(err, CLASSIC_ERR_RESOURCE,
			"_LoadSeg: CODE %d says %u jump table entries start %u bytes into a table of %u",
			id, count, first, jt_length);
		return 0;
	}
	*first_out = first;
	return 1;
}

struct far_reloc_span {
	uint32_t start, end;
};

static int target_overlaps(uint64_t pos, const struct far_reloc_span *spans, unsigned nspans)
{
	unsigned i;

	for (i = 0; i < nspans; i++)
		if (spans[i].end > spans[i].start && pos < spans[i].end && pos + 4 > spans[i].start)
			return 1;
	return 0;
}

/* Decodes (apply == 0) or applies (apply != 0) a compressed far-model relocation stream (RT ch. 10, "Format of
   Relocation Information"; C54). All targets must be 4-byte longwords inside [SEG_FAR_HEADER, length) and outside spans. */
static int reloc_stream(uint8_t *host, uint32_t length, uint32_t table_off, uint32_t addend, int apply,
	const struct far_reloc_span *spans, unsigned nspans, struct far_reloc_span *span_out,
	int16_t id, const char *kind, struct classic_error *err)
{
	uint32_t off = table_off;
	uint64_t pos = 0;

	if (span_out)
		*span_out = (struct far_reloc_span){ 0, 0 };
	if (table_off == 0)
		return 1;
	if (table_off < SEG_FAR_HEADER || table_off >= length) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d %s relocation table at 0x%x is outside the %u-byte segment",
			id, kind, table_off, length);
		return 0;
	}
	for (;;) {
		uint64_t delta;
		uint8_t b0;

		if (off >= length) {
			classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d %s relocation table is unterminated", id, kind);
			return 0;
		}
		b0 = host[off++];
		if (b0 == 0) {
			uint8_t b1;
			uint32_t v;

			if (off >= length) {
				classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d %s relocation entry is truncated", id, kind);
				return 0;
			}
			b1 = host[off++];
			if (b1 == 0) {
				if (span_out)
					*span_out = (struct far_reloc_span){ table_off, off };
				return 1;
			}
			if (!(b1 & 0x80u) || length - off < 3) {
				classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d %s relocation has invalid extended entry", id, kind);
				return 0;
			}
			v = ((uint32_t)(b1 & 0x7Fu) << 24) | ((uint32_t)host[off] << 16)
				| ((uint32_t)host[off + 1] << 8) | host[off + 2];
			off += 3;
			if (v == 0) {
				classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d %s relocation has zero delta", id, kind);
				return 0;
			}
			delta = (uint64_t)v << 1;
		} else if (b0 & 0x80u) {
			uint32_t v;

			if (off >= length) {
				classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d %s relocation entry is truncated", id, kind);
				return 0;
			}
			v = ((uint32_t)(b0 & 0x7Fu) << 8) | host[off++];
			if (v == 0) {
				classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d %s relocation has zero delta", id, kind);
				return 0;
			}
			delta = (uint64_t)v << 1;
		} else {
			delta = (uint64_t)b0 << 1;
		}
		if (delta > length - pos || pos + delta < SEG_FAR_HEADER || length - (pos + delta) < 4) {
			classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d %s relocation target at 0x%llx is outside code",
				id, kind, (unsigned long long)(pos + delta));
			return 0;
		}
		pos += delta;
		if (target_overlaps(pos, spans, nspans)) {
			classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d %s relocation target at 0x%llx overlaps relocation data",
				id, kind, (unsigned long long)pos);
			return 0;
		}
		if (apply && addend)
			classic_put32(host + pos, classic_get32(host + pos) + addend);
	}
}

/* Loads CODE id (locked), checks its header against the jump table and records it. On failure nothing stays locked. */
static struct classic_seg *load_code(struct classic_segloader *sl, int16_t id, struct classic_error *err)
{
	struct classic_seg *seg;
	uint8_t *host;
	uint32_t address, length, first, count, far_first = 0, far_count = 0, jt_length = sl->img->jt_length;
	uint16_t header;
	uint8_t far_model = 0;

	if (id <= 0) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: segment ID %d must be at least 1", id);
		return NULL;
	}
	if (!sl->io.load(sl->io.ctx, id, &host, &address, &length)) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: the application has no CODE %d resource, or it could not be loaded", id);
		return NULL;
	}
	if (address < CLASSIC_LOWMEM_SIZE || (uint64_t)address + length > sl->img->address_limit) {
		classic_fail(err, CLASSIC_ERR_HOST, "_LoadSeg: CODE %d was put at 0x%08x, %u bytes, outside the guest's reach", id, address, length);
		goto refuse;
	}
	if (length < SEG_HEADER) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d is %u bytes, shorter than its %u-byte header", id, length, SEG_HEADER);
		goto refuse;
	}
	header = classic_get16(host);
	if (header == SEG_CFM68K) {
		classic_fail(err, CLASSIC_ERR_UNSUPPORTED,
			"_LoadSeg: CODE %d is a CFM-68K segment (header 0xFFFD): its application's own %%_segLoader has to patch _LoadSeg, "
			"and no patch is installed", id);
		goto refuse;
	}
	if (header == SEG_FAR) {
		uint32_t a5_off, pc_off, a5_delta, pc_delta;
		struct far_reloc_span spans[2];

		far_model = 1;
		if (length < SEG_FAR_HEADER) {
			classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d is %u bytes, shorter than its %u-byte far header",
				id, length, SEG_FAR_HEADER);
			goto refuse;
		}
		count = classic_get32(host + FAR_NEAR_CNT);
		far_count = classic_get32(host + FAR_FAR_CNT);
		if (!far_jt_range(sl, id, classic_get32(host + FAR_NEAR_OFF), count, &first, err)
			|| !far_jt_range(sl, id, classic_get32(host + FAR_FAR_OFF), far_count, &far_first, err))
			goto refuse;
		if (count == 0 && far_count == 0) {
			classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d far header has no near or far jump table entries", id);
			goto refuse;
		}
		if (count && far_count
			&& !(first + JT_ENTRY * count <= far_first || far_first + JT_ENTRY * far_count <= first)) {
			classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d near and far jump table ranges overlap", id);
			goto refuse;
		}
		a5_off = classic_get32(host + FAR_A5_RELOC);
		pc_off = classic_get32(host + FAR_PC_RELOC);
		a5_delta = sl->img->a5 - classic_get32(host + FAR_A5_VAL);
		pc_delta = address - classic_get32(host + FAR_LOAD_ADDR);
		if (!reloc_stream(host, length, a5_off, 0, 0, NULL, 0, &spans[0], id, "A5", err)
			|| !reloc_stream(host, length, pc_off, 0, 0, NULL, 0, &spans[1], id, "segment", err)
			|| !reloc_stream(host, length, a5_off, 0, 0, spans, 2, NULL, id, "A5", err)
			|| !reloc_stream(host, length, pc_off, 0, 0, spans, 2, NULL, id, "segment", err)
			|| !reloc_stream(host, length, a5_off, a5_delta, 1, spans, 2, NULL, id, "A5", err)
			|| !reloc_stream(host, length, pc_off, pc_delta, 1, spans, 2, NULL, id, "segment", err))
			goto refuse;
		if (a5_off)
			classic_put32(host + FAR_A5_VAL, sl->img->a5);
		if (pc_off)
			classic_put32(host + FAR_LOAD_ADDR, address);
	} else {
		first = header;
		count = classic_get16(host + 2);
		if (count == 0 || first % JT_ENTRY || first > jt_length || count > (jt_length - first) / JT_ENTRY) {
			classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d says its %u jump table entries start %u bytes into a table of %u",
				id, count, first, jt_length);
			goto refuse;
		}
	}
	if (!(seg = seg_of(sl, id))) {
		/* A segment need not own a jump table entry of its own: the entries a segment header names may be the ones another
		   segment named, and each load just rewrites them (Inside Macintosh: Processes, Segment Manager), so the list of loaded
		   segments is not bounded by the size of the table. */
		if (sl->nsegs == sl->capacity) {
			uint32_t capacity = sl->capacity ? sl->capacity * 2 : 16;
			struct classic_seg *grown = realloc(sl->segs, capacity * sizeof *grown);

			if (!grown) {
				classic_fail(err, CLASSIC_ERR_HOST, "_LoadSeg: out of memory for the segment list");
				goto refuse;
			}
			sl->segs = grown;
			sl->capacity = capacity;
		}
		seg = &sl->segs[sl->nsegs++];
	}
	*seg = (struct classic_seg){ id, 1, far_model, address, length, first, count, far_first, far_count };
	return seg;
refuse:
	sl->io.release(sl->io.ctx, id);
	return NULL;
}

static int patch_jt_range(struct classic_segloader *sl, const struct classic_seg *seg, uint32_t first, uint32_t count,
	int far_entry, int write, struct classic_error *err)
{
	uint8_t *table, *e;
	uint32_t i, base;

	if (count == 0)
		return 1;
	table = guest(sl, jt_start(sl) + first, JT_ENTRY * count, "_LoadSeg", err);
	if (!table)
		return 0;
	base = seg_offset_base(seg);
	for (i = 0; i < count; i++) {
		uint32_t offset;

		e = table + JT_ENTRY * i;
		if (is_loaded(e, seg->id))
			continue;
		offset = far_entry ? classic_get32(e + 4) : classic_get16(e);
		if (!write) {
			int ok = far_entry ? is_far_unloaded(e, seg->id) : is_unloaded(e, seg->id);

			if (!ok || !offset_in(seg, offset, far_entry)) {
				classic_fail(err, CLASSIC_ERR_RESOURCE,
					"_LoadSeg: entry %u of segment %d is neither unloaded nor loaded, or its offset 0x%x "
					"is outside the %u bytes of CODE %d", i, seg->id, offset, seg->length, seg->id);
				return 0;
			}
			continue;
		}
		classic_put32(e + 4, base + offset);
		classic_put16(e, (uint16_t)seg->id);
		classic_put16(e + 2, OP_JMP_L);
	}
	return 1;
}

static int entry_in_range(uint32_t entry, uint32_t jt, uint32_t first, uint32_t count)
{
	uint32_t off;

	if (count == 0 || entry < jt)
		return 0;
	off = entry - jt;
	return off >= first && off - first < JT_ENTRY * count;
}

/* _LoadSeg (stack: return address, plus segment number word in near-model entries). Loads the segment, turns all its
   near and far entries into their loaded form and continues at the entry that called, which now jumps to the routine.
   The routine is entered through the instruction in the last 6 bytes of its entry (Inside Macintosh: Processes, p. 7-7),
   which for a call from the entry is at the return address less 6.
   QUIRK: a near-model call whose return address lies outside the jump table also continues at the return address less 6. A program
   that patches _LoadSeg gets control back so: it gives the original routine a return address inside its patch. Apple does
   not document this case. Evidence: two independent compatibility projects do the same (tier 3), read for behaviour only:
   Executor (https://github.com/autc04/executor/blob/master/src/base/emustubs.cpp) and systemless
   (https://github.com/benletchford/systemless/blob/main/src/systems/macintosh/trap/resource.rs). A patch that calls the
   original with JSR abs.L therefore has the JSR run again, as it would with them. Test: tests/m68k-classic/check_segload.c.
   The LoadTrap global (call _Debugger before the first routine runs, 7-9) is ignored (GUESS C45). */
static enum classic_native load_seg(struct classic_segloader *sl, uint8_t *regs, struct classic_error *err)
{
	uint32_t sp = classic_get32(regs + CLASSIC_REG_A7), ret, entry, jt = jt_start(sl), pop, own_first, own_count;
	const uint8_t *stack;
	struct classic_seg *seg;
	uint8_t *e;
	int16_t id;
	int fresh, far_call, patched = 0;

	if (!(stack = guest(sl, sp, 4, "_LoadSeg", err)))
		return CLASSIC_NATIVE_FAILED;
	ret = classic_get32(stack);
	far_call = ret >= jt && ret - jt >= 4 && ret - jt < sl->img->jt_length && (ret - jt) % JT_ENTRY == 4;
	if (far_call) {
		entry = ret - 4;
		if (!(e = entry_at(sl, entry, "_LoadSeg", err)))
			return CLASSIC_NATIVE_FAILED;
		id = (int16_t)classic_get16(e);
		if (!is_far_unloaded(e, id)) {
			classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg of segment %d did not come from its unloaded jump table entry at 0x%08x", id, entry);
			return CLASSIC_NATIVE_FAILED;
		}
		pop = 4;
	} else {
		if (!(stack = guest(sl, sp, 6, "_LoadSeg", err)))
			return CLASSIC_NATIVE_FAILED;
		id = (int16_t)classic_get16(stack + 4);
		entry = ret - JT_ENTRY;
		patched = ret - jt > sl->img->jt_length;  /* a return address outside the table: see QUIRK above */
		if (patched) {
			if (ret < 6 || (ret & 1) || !(sl->io.runs ? sl->io.runs(sl->io.ctx, ret - 6, 6)
					: sl->io.at(sl->io.ctx, ret - 6, 6) != NULL)) {
				classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg of segment %d: nothing to continue at before the return address 0x%08x", id, ret);
				return CLASSIC_NATIVE_FAILED;
			}
		} else {
			if (!(e = entry_at(sl, entry, "_LoadSeg", err)))
				return CLASSIC_NATIVE_FAILED;
			if (!is_unloaded(e, id)) {
				classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg of segment %d did not come from its unloaded jump table entry at 0x%08x", id, entry);
				return CLASSIC_NATIVE_FAILED;
			}
		}
		pop = 6;
	}
	seg = seg_of(sl, id);
	fresh = !seg || !seg->loaded;
	if (fresh && !(seg = load_code(sl, id, err)))
		return CLASSIC_NATIVE_FAILED;
	own_first = far_call ? seg->far_first : seg->first;
	own_count = far_call ? seg->far_count : seg->count;
	if (!patched && !entry_in_range(entry, jt, own_first, own_count)) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: the entry at 0x%08x is not one of segment %d's %u (from 0x%08x)", entry, id,
			own_count, jt + own_first);
		goto refuse;
	}
	/* all of them are checked before the first is written, so a refusal leaves the table as it was */
	if (!patch_jt_range(sl, seg, seg->first, seg->count, 0, 0, err)
		|| !patch_jt_range(sl, seg, seg->far_first, seg->far_count, 1, 0, err))
		goto refuse;
	patch_jt_range(sl, seg, seg->first, seg->count, 0, 1, err);
	patch_jt_range(sl, seg, seg->far_first, seg->far_count, 1, 1, err);
	classic_put32(regs + CLASSIC_REG_A7, sp + pop);
	classic_put32(regs + CLASSIC_REG_PC, entry + 2);
	return CLASSIC_NATIVE_DONE;
refuse:
	/* a segment that was already loaded stays loaded and locked: only the load that just happened is undone */
	if (fresh) {
		seg->loaded = 0;
		sl->io.release(sl->io.ctx, id);
	}
	return CLASSIC_NATIVE_FAILED;
}

static int unpatch_jt_range(struct classic_segloader *sl, const struct classic_seg *seg, uint32_t first, uint32_t count,
	int far_entry, int write, struct classic_error *err)
{
	uint8_t *table, *e;
	uint32_t i, base;

	if (count == 0)
		return 1;
	table = guest(sl, jt_start(sl) + first, JT_ENTRY * count, "UnloadSeg", err);
	if (!table)
		return 0;
	base = seg_offset_base(seg);
	for (i = 0; i < count; i++) {
		uint32_t target, offset;

		e = table + JT_ENTRY * i;
		if (!is_loaded(e, seg->id))
			continue;
		target = classic_get32(e + 4);
		if (!write) {
			if (target < base || !offset_in(seg, target - base, far_entry)) {
				classic_fail(err, CLASSIC_ERR_RESOURCE, "UnloadSeg: entry %u of segment %d jumps to 0x%08x, outside its CODE at 0x%08x, %u bytes",
					i, seg->id, target, seg->address, seg->length);
				return 0;
			}
			continue;
		}
		offset = target - base;
		if (far_entry) {
			classic_put16(e, (uint16_t)seg->id);
			classic_put16(e + 2, TRAP_LOADSEG);
			classic_put32(e + 4, offset);
		} else {
			classic_put16(e, (uint16_t)offset);
			classic_put16(e + 2, OP_PUSH_W);
			classic_put16(e + 4, (uint16_t)seg->id);
			classic_put16(e + 6, TRAP_LOADSEG);
		}
	}
	return 1;
}

/* Whether address is in the code of a segment that is loaded */
static int in_loaded_code(const struct classic_segloader *sl, uint32_t address)
{
	uint32_t i;

	for (i = 0; i < sl->nsegs; i++) {
		const struct classic_seg *seg = &sl->segs[i];

		if (seg->loaded && address >= seg->address && address - seg->address < seg->length)
			return 1;
	}
	return 0;
}

/* UnloadSeg(routineAddr: Ptr), a Pascal procedure (stack: the return address, then the address of any externally referenced
   routine of the segment, which is 2 bytes into its jump table entry). Puts all the segment's entries back to their unloaded form,
   so the next call loads it again, and makes the segment relocatable. A routine whose segment is not loaded is left alone, as on a
   Mac, where the unloaded form is what the call finds. Called from inside the segment itself it changes nothing; the rest of the
   call chain is not walked (GUESS C47). */
static enum classic_native unload_seg(struct classic_segloader *sl, uint8_t *regs, struct classic_error *err)
{
	uint32_t sp = classic_get32(regs + CLASSIC_REG_A7), ret, routine, entry, jt = jt_start(sl);
	const uint8_t *stack;
	struct classic_seg *seg;
	uint8_t *e;
	int16_t id;
	uint16_t op;
	int in_near, in_far;

	if (!(stack = guest(sl, sp, 8, "UnloadSeg", err)))
		return CLASSIC_NATIVE_FAILED;
	ret = classic_get32(stack);
	routine = classic_get32(stack + 4);
	entry = routine - 2;
	/* The address of a routine in a loaded segment's code rather than its jump table entry, as a routine gets for one of its own
	   segment: the Segment Manager documents only the entry's address (the externally referenced routine). The conservative
	   answer is to unload nothing: the segment stays loaded, as if UnloadSeg had not been called (unloading is only a way to free
	   memory; a loaded segment is never wrong). */
	if (in_loaded_code(sl, routine))
		goto done;
	/* QUIRK: UnloadSeg of an address that is no jump table entry's (nor in loaded code) does nothing and returns. Inside Macintosh
	   documents only the address of an externally referenced routine, and the procedure has no result. Evidence: two independent
	   compatibility projects do not end the program for it (tier 3), read for behaviour only: Executor, which acts only when the
	   address holds a loaded entry's jump (https://github.com/autc04/executor/blob/master/src/segment.cpp), and systemless, which
	   unloads nothing at all (https://github.com/benletchford/systemless/blob/main/src/systems/macintosh/trap/toolbox.rs).
	   Test: tests/m68k-classic/check_segload.c. */
	if (routine < 2 || entry < jt || entry - jt >= sl->img->jt_length || (entry - jt) % JT_ENTRY)
		goto done;
	if (!(e = entry_at(sl, entry, "UnloadSeg", err)))
		return CLASSIC_NATIVE_FAILED;
	id = (int16_t)classic_get16(e);
	op = classic_get16(e + 2);
	if (op == OP_PUSH_W || op == TRAP_LOADSEG)
		goto done;
	if (op != OP_JMP_L) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "UnloadSeg: the jump table entry at 0x%08x is neither loaded nor unloaded", entry);
		return CLASSIC_NATIVE_FAILED;
	}
	if (!(seg = seg_of(sl, id)) || !seg->loaded) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "UnloadSeg: the entry at 0x%08x says segment %d is loaded, and the loader never loaded it",
			entry, id);
		return CLASSIC_NATIVE_FAILED;
	}
	in_near = entry_in_range(entry, jt, seg->first, seg->count);
	in_far = entry_in_range(entry, jt, seg->far_first, seg->far_count);
	if (!in_near && !in_far) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "UnloadSeg: the entry at 0x%08x is not one of segment %d's entries", entry, id);
		return CLASSIC_NATIVE_FAILED;
	}
	/* Called from the segment's own code, which Inside Macintosh (Processes, Segment Manager, 7-8, 7-9) warns against: UnloadSeg only
	   makes the segment relocatable and purgeable, so a Mac goes on running the code where it is. The segment is left loaded, which
	   is always right for a program that goes on in it; refusing would end a program that runs on a Mac. */
	if (ret >= seg->address && ret - seg->address < seg->length)
		goto done;
	if (!unpatch_jt_range(sl, seg, seg->first, seg->count, 0, 0, err)
		|| !unpatch_jt_range(sl, seg, seg->far_first, seg->far_count, 1, 0, err))
		return CLASSIC_NATIVE_FAILED;
	unpatch_jt_range(sl, seg, seg->first, seg->count, 0, 1, err);
	unpatch_jt_range(sl, seg, seg->far_first, seg->far_count, 1, 1, err);
	seg->loaded = 0;
	sl->io.release(sl->io.ctx, id);
done:
	classic_put32(regs + CLASSIC_REG_A7, sp + 8);
	classic_put32(regs + CLASSIC_REG_PC, ret);
	return CLASSIC_NATIVE_DONE;
}

/* GetAppParms(VAR apName: Str255; VAR apRefNum: INTEGER; VAR apParam: Handle): stack, from the top, the return address and the
   three pointers, apParam's first. Copies CurApName, CurApRefNum and AppParmHandle out (IM: Files 1-58). */
static enum classic_native get_app_parms(struct classic_segloader *sl, uint8_t *regs, struct classic_error *err)
{
	uint32_t sp = classic_get32(regs + CLASSIC_REG_A7), n;
	const uint8_t *stack, *name, *refnum, *handle;
	uint8_t *p;

	if (!(stack = guest(sl, sp, 16, "GetAppParms", err))
		|| !(name = classic_lowmem_at(sl->img, "CurApName", APP_NAME_BYTES, err))
		|| !(refnum = classic_lowmem_at(sl->img, "CurApRefNum", 2, err))
		|| !(handle = classic_lowmem_at(sl->img, "AppParmHandle", 4, err)))
		return CLASSIC_NATIVE_FAILED;
	n = name[0] > APP_NAME_MAX ? APP_NAME_MAX : name[0];  /* the application can write the global; never copy past it */
	if (!(p = guest(sl, classic_get32(stack + 12), 1 + n, "GetAppParms apName", err)))
		return CLASSIC_NATIVE_FAILED;
	p[0] = (uint8_t)n;
	memcpy(p + 1, name + 1, n);
	if (!(p = guest(sl, classic_get32(stack + 8), 2, "GetAppParms apRefNum", err)))
		return CLASSIC_NATIVE_FAILED;
	memcpy(p, refnum, 2);
	if (!(p = guest(sl, classic_get32(stack + 4), 4, "GetAppParms apParam", err)))
		return CLASSIC_NATIVE_FAILED;
	memcpy(p, handle, 4);
	classic_put32(regs + CLASSIC_REG_PC, classic_get32(stack));
	classic_put32(regs + CLASSIC_REG_A7, sp + 16);
	return CLASSIC_NATIVE_DONE;
}

/* _SwapMMUMode (an OS trap, register-based): D0.B is the mode asked for, 0 for 24-bit and 1 for 32-bit addressing, and D0.B comes back
   as the mode that was in force (Inside Macintosh: Memory, "Address Mode"). The addressing of a program is fixed when it starts (GUESS A1:
   classic_addressing.h), so the mode that comes back is the program's own and the request changes nothing (GUESS C67).

   QUIRK: the whole of D0 is the mode: its upper bytes are cleared, not left as the caller had them.
   Not documented: only the byte is, and D0 is not a register an OS trap preserves (Inside Macintosh: Operating System Utilities,
   "Trap Manager"). Evidence: inference (tier 5) from a shipping 68k application that puts a pointer in D0 before the call and
   counts with D0 as a long after loading its low word, which works only if the call cleared the upper word.
   Affected versions: the 68k Mac OS; no 68k Mac to observe.
   Test: tests/ppc-cfm/run_mm68k.c, "quirk: SwapMMUMode leaves no upper bytes of D0". */
static enum classic_native swap_mmu_mode(struct classic_segloader *sl, uint8_t *regs, struct classic_error *err)
{
	uint32_t sp = classic_get32(regs + CLASSIC_REG_A7);
	const uint8_t *stack = guest(sl, sp, 4, "_SwapMMUMode", err);

	if (!stack)
		return CLASSIC_NATIVE_FAILED;
	classic_put32(regs + CLASSIC_REG_D0, sl->img->addr24 ? 0u : 1u);
	classic_put32(regs + CLASSIC_REG_PC, classic_get32(stack));
	classic_put32(regs + CLASSIC_REG_A7, sp + 4);
	return CLASSIC_NATIVE_DONE;
}

/* _FlushCodeCache (an OS trap, no parameters): writes the data cache back and clears the instruction caches of a CPU that has them
   (Inside Macintosh: Memory, "Manipulating the Processor Caches", pp. 4-28 to 4-33, which the flush selectors of _HWPriv share). The interpreter's caches are off, so there is nothing to flush; the
   registers are left as they are. */
static enum classic_native flush_code_cache(struct classic_segloader *sl, uint8_t *regs, struct classic_error *err)
{
	uint32_t sp = classic_get32(regs + CLASSIC_REG_A7);
	const uint8_t *stack = guest(sl, sp, 4, "_FlushCodeCache", err);

	if (!stack)
		return CLASSIC_NATIVE_FAILED;
	classic_put32(regs + CLASSIC_REG_PC, classic_get32(stack));
	classic_put32(regs + CLASSIC_REG_A7, sp + 4);
	return CLASSIC_NATIVE_DONE;
}

/* _InitUtil (an OS trap, no parameters): initializes the Operating System utilities, which reads the parameter RAM into the system parameters and
   leaves a result code in D0 (Inside Macintosh volume II, Operating System Utilities, "InitUtil"). The parameter RAM of a Darling process is valid
   and the system parameters are set when the program starts (GUESS PM2), so there is nothing to read and the result is noErr. */
static enum classic_native init_util(struct classic_segloader *sl, uint8_t *regs, struct classic_error *err)
{
	uint32_t sp = classic_get32(regs + CLASSIC_REG_A7);
	const uint8_t *stack = guest(sl, sp, 4, "_InitUtil", err);

	if (!stack)
		return CLASSIC_NATIVE_FAILED;
	classic_put32(regs + CLASSIC_REG_D0, 0);
	classic_put32(regs + CLASSIC_REG_PC, classic_get32(stack));
	classic_put32(regs + CLASSIC_REG_A7, sp + 4);
	return CLASSIC_NATIVE_DONE;
}

/* _Enqueue (0xA96F) and _Dequeue (0xA96E), the Operating System Utilities' queue calls (Inside Macintosh: Operating System Utilities, "Manipulating
   Queues"), register-based: A0 the address of the queue element (qLink: long, qType: word, then the element's data), A1 the address of the queue header
   (qFlags: word, qHead: long, qTail: long). Enqueue puts the element at the end of the queue, with qLink 0 (it follows the old last element); D0 is noErr. Dequeue
   takes the element out wherever it is, and D0 is noErr, or qErr (-1) when the element is not in the queue. The queue is walked through the guest memory the
   addresses name. The calls need no interrupt masking here (the engine runs one thread of the program, and a queue the program shares with interrupt
   routines is served by the same thread); the other registers are kept. */
enum { Q_HEAD = 2, Q_TAIL = 6, Q_LINK = 0, Q_ERR = -1, Q_WALK_MAX = 1u << 20 };

static enum classic_native queue_call(struct classic_segloader *sl, uint8_t *regs, struct classic_error *err, int dequeue)
{
	uint32_t sp = classic_get32(regs + CLASSIC_REG_A7), elem = classic_get32(regs + CLASSIC_REG_A0), q = classic_get32(regs + CLASSIC_REG_A1);
	const uint8_t *stack = guest(sl, sp, 4, dequeue ? "_Dequeue" : "_Enqueue", err);
	uint8_t *header, *e;
	int32_t result = 0;

	if (!stack || !(header = guest(sl, q, 10, "the queue header", err)) || !(e = guest(sl, elem, 6, "the queue element", err)))
		return CLASSIC_NATIVE_FAILED;
	if (!dequeue) {
		uint32_t tail = classic_get32(header + Q_TAIL);

		classic_put32(e + Q_LINK, 0);
		if (tail == 0) {
			classic_put32(header + Q_HEAD, elem);
		} else {
			uint8_t *last = guest(sl, tail, 4, "the last queue element", err);

			if (!last)
				return CLASSIC_NATIVE_FAILED;
			classic_put32(last + Q_LINK, elem);
		}
		classic_put32(header + Q_TAIL, elem);
	} else {
		uint32_t prev = 0, at = classic_get32(header + Q_HEAD), steps = 0;

		while (at != 0 && at != elem && steps++ < Q_WALK_MAX) {
			uint8_t *p = guest(sl, at, 4, "a queue element", err);

			if (!p)
				return CLASSIC_NATIVE_FAILED;
			prev = at;
			at = classic_get32(p + Q_LINK);
		}
		if (at != elem) {
			result = Q_ERR;
		} else {
			uint32_t next = classic_get32(e + Q_LINK);

			if (prev == 0) {
				classic_put32(header + Q_HEAD, next);
			} else {
				uint8_t *p = guest(sl, prev, 4, "a queue element", err);

				if (!p)
					return CLASSIC_NATIVE_FAILED;
				classic_put32(p + Q_LINK, next);
			}
			if (classic_get32(header + Q_TAIL) == elem)
				classic_put32(header + Q_TAIL, prev);
		}
	}
	classic_put32(regs + CLASSIC_REG_D0, (uint32_t)result);
	classic_put32(regs + CLASSIC_REG_PC, classic_get32(stack));
	classic_put32(regs + CLASSIC_REG_A7, sp + 4);
	return CLASSIC_NATIVE_DONE;
}

/* _SetDateTime (0xA03A) and _WriteParam (0xA038): the clock and the parameter RAM belong to the host, and a program cannot set them. D0 = seconds / the
   parameter RAM image is read by neither; both succeed (noErr) and change nothing (GUESS PM3). */
static enum classic_native host_owned_write(struct classic_segloader *sl, uint8_t *regs, struct classic_error *err)
{
	uint32_t sp = classic_get32(regs + CLASSIC_REG_A7);
	const uint8_t *stack = guest(sl, sp, 4, "_SetDateTime", err);

	if (!stack)
		return CLASSIC_NATIVE_FAILED;
	classic_put32(regs + CLASSIC_REG_D0, 0);
	classic_put32(regs + CLASSIC_REG_PC, classic_get32(stack));
	classic_put32(regs + CLASSIC_REG_A7, sp + 4);
	return CLASSIC_NATIVE_DONE;
}

/* _HWPriv (an OS trap, register-based; the selector is in D0.W, GUESS C46). The selectors IM: Memory documents are the
   processor-cache calls: 0 SwapInstructionCache and 2 SwapDataCache return the previous state of the cache, FALSE, because
   the interpreter's caches are off (the engine's contract); 1 FlushInstructionCache, 3 FlushDataCache and 9
   FlushCodeCacheRange(A0 address, A1 count) have nothing to flush and succeed. Every result is D0 = 0, which is FALSE and noErr.
   Any other selector is not ours to guess at. */
static enum classic_native hw_priv(struct classic_segloader *sl, uint8_t *regs, struct classic_error *err)
{
	uint32_t sp = classic_get32(regs + CLASSIC_REG_A7), selector = classic_get32(regs + CLASSIC_REG_D0) & 0xFFFFu;
	const uint8_t *stack = guest(sl, sp, 4, "_HWPriv", err);

	if (!stack)
		return CLASSIC_NATIVE_FAILED;
	if (selector > 3 && selector != 9) {
		classic_fail(err, CLASSIC_ERR_UNSUPPORTED, "_HWPriv selector %u is not one of the cache selectors 0 to 3 and 9 of IM: Memory 4-28 to 4-33",
			selector);
		return CLASSIC_NATIVE_FAILED;
	}
	classic_put32(regs + CLASSIC_REG_D0, 0);
	classic_put32(regs + CLASSIC_REG_PC, classic_get32(stack));
	classic_put32(regs + CLASSIC_REG_A7, sp + 4);
	return CLASSIC_NATIVE_DONE;
}

enum classic_status classic_segload_init(struct classic_segloader *sl, const struct classic_host *host, struct classic_image *img,
	const struct classic_segio *io, struct classic_error *err)
{
	uint8_t *handle;

	memset(sl, 0, sizeof *sl);
	memset(err, 0, sizeof *err);
	if (!io || !io->at || !io->load || !io->release || !img->jt_length)
		return classic_fail(err, CLASSIC_ERR_ARG, "the segment loader needs the machine's three calls and an image with a jump table");
	if (classic_map(host, img->address_limit, APP_FILES_BYTES, &img->app_files, err)
		|| !(handle = classic_lowmem_at(img, "AppParmHandle", 4, err))
		|| !(sl->cur_jt_offset = classic_lowmem_at(img, "CurJTOffset", 2, err)))
		return err->status;
	/* a handle to Finder information with the message appOpen (0) and no files, in the page the image records as app_files; a
	   master pointer here, a Memory Manager block once task M2 serves one (GUESS C39) */
	classic_put32(img->app_files.host, img->app_files.address + 4);
	classic_put16(img->app_files.host + 4, 0);
	classic_put16(img->app_files.host + 6, 0);
	classic_put32(handle, img->app_files.address);
	sl->img = img;
	sl->io = *io;
	sl->segs = calloc(img->jt_length / JT_ENTRY, sizeof *sl->segs);
	if (!sl->segs)
		return classic_fail(err, CLASSIC_ERR_HOST, "out of memory for the segment list");
	sl->nsegs = 0;
	sl->capacity = img->jt_length / JT_ENTRY;
	return CLASSIC_OK;
}

enum classic_status classic_segload_set_files(struct classic_segloader *sl, const struct classic_app_file *files, unsigned count,
	struct classic_error *err)
{
	uint8_t *info = sl->img->app_files.host + 4;  /* the Finder information follows the master pointer */
	uint32_t at = 4;
	unsigned i;

	if (count > CLASSIC_MAX_APP_FILES)
		return classic_fail(err, CLASSIC_ERR_ARG, "%u documents are more than the %u the Finder information holds", count,
			CLASSIC_MAX_APP_FILES);
	for (i = 0; i < count; i++)
		if (files[i].name[0] > APP_FILE_NAME_MAX)
			return classic_fail(err, CLASSIC_ERR_ARG, "document %u has a name of %u characters, over the 63 of a file name", i,
				files[i].name[0]);
	classic_put16(info, 0);  /* the message appOpen */
	classic_put16(info + 2, (uint16_t)count);
	for (i = 0; i < count; i++) {
		uint32_t n = files[i].name[0];

		classic_put16(info + at, (uint16_t)files[i].vref);
		classic_put32(info + at + 2, files[i].type);
		classic_put16(info + at + 6, (uint16_t)files[i].version);
		memcpy(info + at + 8, files[i].name, 1 + n);
		at += 8 + ((1 + n + 1) & ~1u);  /* the record is padded to an even length */
	}
	return CLASSIC_OK;
}

void classic_segload_free(struct classic_segloader *sl)
{
	free(sl->segs);
	sl->segs = NULL;
	sl->nsegs = sl->capacity = 0;
}

/* _SysError (a Toolbox trap): the error code is the word in D0 and nothing is passed on the stack (Inside Macintosh: Operating System
   Utilities, "System Error Handler"). It does not return, so the program ends with the report. strUserBreak (CarbonCore/MacErrors.h) has
   the address of a Pascal string on the stack, which the report repeats. */
static enum classic_native sys_error(struct classic_segloader *sl, uint8_t *regs, struct classic_error *err)
{
	int16_t code = (int16_t)classic_get32(regs + CLASSIC_REG_D0);
	const uint8_t *stack, *text = NULL;

	if (code == -491 && (stack = guest(sl, classic_get32(regs + CLASSIC_REG_A7) + 4, 4, "_SysError", err))
		&& (text = guest(sl, classic_get32(stack), 1, "_SysError", err)))
		text = guest(sl, classic_get32(stack), 1u + text[0], "_SysError", err);
	classic_fail(err, CLASSIC_ERR_RESOURCE, "the application stopped with system error %d (SysError)%s%.*s", code, text ? ": " : "",
		text ? text[0] : 0, text ? (const char *)text + 1 : "");
	return CLASSIC_NATIVE_FAILED;
}

enum classic_native classic_segload_serve(struct classic_segloader *sl, const struct classic_stub *stub, uint8_t *regs,
	struct classic_error *err)
{
	if (stub->kind == CLASSIC_STUB_TOOLBOX && !strcmp(stub->name, "SysError"))
		return sys_error(sl, regs, err);
	if (stub->kind == CLASSIC_STUB_TOOLBOX && !strcmp(stub->name, "LoadSeg"))
		return load_seg(sl, regs, err);
	if (stub->kind == CLASSIC_STUB_TOOLBOX && !strcmp(stub->name, "UnloadSeg"))
		return unload_seg(sl, regs, err);
	if (stub->kind == CLASSIC_STUB_TOOLBOX && !strcmp(stub->name, "GetAppParms"))
		return get_app_parms(sl, regs, err);
	if (stub->kind == CLASSIC_STUB_TOOLBOX && !strcmp(stub->name, "ExitToShell"))
		return CLASSIC_NATIVE_EXIT;
	if (stub->kind == CLASSIC_STUB_OS && !strcmp(stub->name, "HWPriv"))
		return hw_priv(sl, regs, err);
	if (stub->name != NULL && !strcmp(stub->name, "Enqueue"))
		return queue_call(sl, regs, err, 0);
	if (stub->name != NULL && !strcmp(stub->name, "Dequeue"))
		return queue_call(sl, regs, err, 1);
	if (stub->name != NULL && (!strcmp(stub->name, "SetDateTime") || !strcmp(stub->name, "WriteParam")))
		return host_owned_write(sl, regs, err);
	if (stub->kind == CLASSIC_STUB_OS && !strcmp(stub->name, "InitUtil"))
		return init_util(sl, regs, err);
	if (stub->kind == CLASSIC_STUB_OS && !strcmp(stub->name, "SwapMMUMode"))
		return swap_mmu_mode(sl, regs, err);
	if (stub->kind == CLASSIC_STUB_OS && !strcmp(stub->name, "FlushCodeCache"))
		return flush_code_cache(sl, regs, err);
	return CLASSIC_NATIVE_UNHANDLED;
}
