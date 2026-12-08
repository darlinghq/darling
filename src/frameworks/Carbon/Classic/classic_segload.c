/* SPDX-License-Identifier: GPL-3.0-only */
/* The Segment Loader's native routines. Sources:
   - Mac OS Runtime Architectures (RT), chapter 10, Figure 10-5 (p. 10-11) and its step 2: the loaded jump table entry is
     "segment number, JMP abs.L address", the loader stores the segment number. Inside Macintosh: Processes, Segment Manager
     Figure 7-4 (p. 7-8) labels that first word "offset"; the two conflict and RT wins (UnloadSeg needs the number back).
   - Inside Macintosh: Processes, Segment Manager (chapter 7, public PDF): the unloaded entry (Figure 7-3), the segment header
     (4 bytes: the offset of the segment's first jump-table entry from the beginning of the jump table, and the number of
     entries), _LoadSeg (stack: segment number, word), UnloadSeg(routineAddr: Ptr) and its warning against unloading code in the
     call chain (7-8, 7-9), "the last 6 bytes of an entry always execute", CurJTOffset (7-11).
   - Where a routine's offset counts from is GUESS C38: from the first byte after the header (Executor, MIT, src/segment.cpp:314,
     and Retro68's Elf2Mac/Object.cc, read as source).
   - Inside Macintosh: Files, Introduction to File Management, GetAppParms (p. 1-58) and the Finder information (p. 1-58, 1-59);
     Processes, Process Manager, ExitToShell; Memory, Memory Management Utilities, "Manipulating the Processor Caches"
     (pp. 4-28 to 4-33) for _HWPriv; Multiversal's SegmentLdr.yaml (MIT) for the signatures. CountAppFiles, GetAppFiles and
     ClrAppFiles have no trap word there: they are library glue over AppParmHandle, so they run in the application and need
     only the empty list that GetAppParms hands out.
   Entries here are 8 bytes. Unloaded: offset word, MOVE.W #n,-(SP) (0x3F3C n), _LoadSeg (0xA9F0). Loaded: n, JMP abs.L (0x4EF9
   address). A call enters an entry 2 bytes in, so both forms run their last 6 bytes. */
#include <stdlib.h>
#include <string.h>

#include "classic_be.h"
#include "classic_internal.h"
#include "classic_segload.h"

#define JT_ENTRY 8u
#define SEG_HEADER 4u
#define SEG_FAR 0xFFFFu    /* the far-model header (task L3b) */
#define SEG_CFM68K 0xFFFDu /* the CFM-68K header (RT Figure 9-1): its %_segLoader patches _LoadSeg, we never load it */
#define OP_PUSH_W 0x3F3Cu  /* MOVE.W #n,-(SP) */
#define OP_JMP_L 0x4EF9u
#define TRAP_LOADSEG 0xA9F0u
#define APP_NAME_BYTES 34u    /* CurApName */
#define APP_NAME_MAX 33u      /* the longest Pascal string it holds */
#define APP_FILES_BYTES 8u    /* a master pointer, then the Finder information: message word, count word */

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

static int is_loaded(const uint8_t *e, int16_t id)
{
	return classic_get16(e + 2) == OP_JMP_L && (int16_t)classic_get16(e) == id;
}

/* A routine's offset is inside the segment: a word, and short of the end of the resource (it counts from after the header). */
static int offset_in(const struct classic_seg *seg, uint32_t offset)
{
	return offset <= 0xFFFFu && offset + SEG_HEADER < seg->length;
}

/* Loads CODE id (locked), checks its header against the jump table and records it. On failure nothing stays locked. */
static struct classic_seg *load_code(struct classic_segloader *sl, int16_t id, struct classic_error *err)
{
	struct classic_seg *seg;
	uint8_t *host;
	uint32_t address, length, first, count, jt_length = sl->img->jt_length;
	uint16_t header;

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
	if (header == SEG_FAR || header == SEG_CFM68K) {
		classic_fail(err, CLASSIC_ERR_UNSUPPORTED, header == SEG_FAR
			? "_LoadSeg: CODE %d has a far-model header (0xFFFF), which this loader does not support yet (task L3b)"
			: "_LoadSeg: CODE %d is a CFM-68K segment (header 0xFFFD): its application's own %%_segLoader has to patch _LoadSeg, "
			  "and no patch is installed", id);
		goto refuse;
	}
	first = header;
	count = classic_get16(host + 2);
	if (count == 0 || first % JT_ENTRY || first > jt_length || count > (jt_length - first) / JT_ENTRY) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: CODE %d says its %u jump table entries start %u bytes into a table of %u",
			id, count, first, jt_length);
		goto refuse;
	}
	if (!(seg = seg_of(sl, id))) {
		if (sl->nsegs == jt_length / JT_ENTRY) {
			classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: more segments than the %u jump table entries", sl->nsegs);
			goto refuse;
		}
		seg = &sl->segs[sl->nsegs++];
	}
	*seg = (struct classic_seg){ id, 1, address, length, first, count };
	return seg;
refuse:
	sl->io.release(sl->io.ctx, id);
	return NULL;
}

/* _LoadSeg (stack: the return address, which is the end of the jump table entry that called, then the segment number). Loads the
   segment, turns all its entries into their loaded form and goes on at the entry that called, which now jumps to the routine.
   The LoadTrap global (call _Debugger before the first routine runs, 7-9) is ignored (GUESS C45). */
static enum classic_native load_seg(struct classic_segloader *sl, uint8_t *regs, struct classic_error *err)
{
	uint32_t sp = classic_get32(regs + CLASSIC_REG_A7), ret, entry, i;
	const uint8_t *stack;
	struct classic_seg *seg;
	uint8_t *e, *table;
	int16_t id;
	int fresh;

	if (!(stack = guest(sl, sp, 6, "_LoadSeg", err)))
		return CLASSIC_NATIVE_FAILED;
	ret = classic_get32(stack);
	id = (int16_t)classic_get16(stack + 4);
	entry = ret - JT_ENTRY;
	if (!(e = entry_at(sl, entry, "_LoadSeg", err)))
		return CLASSIC_NATIVE_FAILED;
	if (!is_unloaded(e, id)) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg of segment %d did not come from its unloaded jump table entry at 0x%08x", id, entry);
		return CLASSIC_NATIVE_FAILED;
	}
	seg = seg_of(sl, id);
	fresh = !seg || !seg->loaded;
	if (fresh && !(seg = load_code(sl, id, err)))
		return CLASSIC_NATIVE_FAILED;
	if (entry < jt_start(sl) + seg->first || entry >= jt_start(sl) + seg->first + JT_ENTRY * seg->count) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: the entry at 0x%08x is not one of segment %d's %u (from 0x%08x)", entry, id,
			seg->count, jt_start(sl) + seg->first);
		goto refuse;
	}
	table = guest(sl, jt_start(sl) + seg->first, JT_ENTRY * seg->count, "_LoadSeg", err);
	if (!table)
		goto refuse;
	/* all of them are checked before the first is written, so a refusal leaves the table as it was */
	for (i = 0; i < seg->count; i++) {
		e = table + JT_ENTRY * i;
		if (is_loaded(e, id))
			continue;
		if (!is_unloaded(e, id) || !offset_in(seg, classic_get16(e))) {
			classic_fail(err, CLASSIC_ERR_RESOURCE, "_LoadSeg: entry %u of segment %d is neither unloaded nor loaded, or its offset 0x%x "
				"is outside the %u bytes of CODE %d", i, id, classic_get16(e), seg->length, id);
			goto refuse;
		}
	}
	for (i = 0; i < seg->count; i++) {
		e = table + JT_ENTRY * i;
		if (is_loaded(e, id))
			continue;
		classic_put32(e + 4, seg->address + SEG_HEADER + classic_get16(e));  /* offsets count from after the header */
		classic_put16(e, (uint16_t)id);
		classic_put16(e + 2, OP_JMP_L);
	}
	classic_put32(regs + CLASSIC_REG_A7, sp + 6);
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

/* UnloadSeg(routineAddr: Ptr), a Pascal procedure (stack: the return address, then the address of any externally referenced
   routine of the segment, which is 2 bytes into its jump table entry). Puts all the segment's entries back to their unloaded form,
   so the next call loads it again, and makes the segment relocatable. A routine whose segment is not loaded is left alone, as on a
   Mac, where the unloaded form is what the call finds. Called from inside the segment itself it is refused (IM 7-8, 7-9); the
   rest of the call chain is not walked (GUESS C47). */
static enum classic_native unload_seg(struct classic_segloader *sl, uint8_t *regs, struct classic_error *err)
{
	uint32_t sp = classic_get32(regs + CLASSIC_REG_A7), ret, routine, i;
	const uint8_t *stack;
	struct classic_seg *seg;
	uint8_t *e, *table;
	int16_t id;

	if (!(stack = guest(sl, sp, 8, "UnloadSeg", err)))
		return CLASSIC_NATIVE_FAILED;
	ret = classic_get32(stack);
	routine = classic_get32(stack + 4);
	if (!(e = entry_at(sl, routine - 2, "UnloadSeg", err)))
		return CLASSIC_NATIVE_FAILED;
	id = (int16_t)classic_get16(e);
	if (classic_get16(e + 2) == OP_PUSH_W)
		goto done;
	if (classic_get16(e + 2) != OP_JMP_L) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "UnloadSeg: the jump table entry at 0x%08x is neither loaded nor unloaded", routine - 2);
		return CLASSIC_NATIVE_FAILED;
	}
	if (!(seg = seg_of(sl, id)) || !seg->loaded) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "UnloadSeg: the entry at 0x%08x says segment %d is loaded, and the loader never loaded it",
			routine - 2, id);
		return CLASSIC_NATIVE_FAILED;
	}
	if (ret >= seg->address && ret - seg->address < seg->length) {
		classic_fail(err, CLASSIC_ERR_RESOURCE, "UnloadSeg: called from inside segment %d (return address 0x%08x): a segment cannot be "
			"unloaded while its code runs (Segment Manager 7-8, 7-9)", id, ret);
		return CLASSIC_NATIVE_FAILED;
	}
	if (!(table = guest(sl, jt_start(sl) + seg->first, JT_ENTRY * seg->count, "UnloadSeg", err)))
		return CLASSIC_NATIVE_FAILED;
	for (i = 0; i < seg->count; i++) {  /* the offset comes back from the address, so it is checked before anything is written */
		e = table + JT_ENTRY * i;
		if (is_loaded(e, id) && !offset_in(seg, classic_get32(e + 4) - seg->address - SEG_HEADER)) {
			classic_fail(err, CLASSIC_ERR_RESOURCE, "UnloadSeg: entry %u of segment %d jumps to 0x%08x, outside its CODE at 0x%08x, %u bytes",
				i, id, classic_get32(e + 4), seg->address, seg->length);
			return CLASSIC_NATIVE_FAILED;
		}
	}
	for (i = 0; i < seg->count; i++) {
		e = table + JT_ENTRY * i;
		if (!is_loaded(e, id))
			continue;
		classic_put16(e, (uint16_t)(classic_get32(e + 4) - seg->address - SEG_HEADER));
		classic_put16(e + 2, OP_PUSH_W);
		classic_put16(e + 4, (uint16_t)id);
		classic_put16(e + 6, TRAP_LOADSEG);
	}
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
	return CLASSIC_OK;
}

void classic_segload_free(struct classic_segloader *sl)
{
	free(sl->segs);
	sl->segs = NULL;
}

enum classic_native classic_segload_serve(struct classic_segloader *sl, const struct classic_stub *stub, uint8_t *regs,
	struct classic_error *err)
{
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
	return CLASSIC_NATIVE_UNHANDLED;
}
