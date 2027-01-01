/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared by the classic_*.c files; not an interface. */
#ifndef CLASSIC_INTERNAL_H
#define CLASSIC_INTERNAL_H

#include "classic_image.h"

enum classic_status classic_fail(struct classic_error *err, enum classic_status status, const char *fmt, ...)
	__attribute__((format(printf, 3, 4)));

/* Maps length bytes (rounded up to whole pages) into r through the host, checking what it returns: page aligned,
   at or above CLASSIC_LOWMEM_SIZE, ending at or below limit (img->address_limit). */
enum classic_status classic_map(const struct classic_host *host, uint64_t limit, uint32_t length, struct classic_region *r,
	struct classic_error *err);

/* Layout of img->support. */
#define CLASSIC_DISPATCH_OFFSET 0
#define CLASSIC_DISPATCH_SIZE 0x400u
#define CLASSIC_IDENT_OFFSET 0x400u
#define CLASSIC_IDENT_SIZE 0x100u
#define CLASSIC_NATIVE_OFFSET 0x500u
/* The ROM header fields the identity block carries, at their offsets from the address ROMBase holds (Inside Macintosh volume V, Compatibility
   Guidelines: the ROM version word is the word at ROMBase + 8), and the Darling text after them. */
#define CLASSIC_IDENT_ROM_VERSION_AT 8u
#define CLASSIC_IDENT_TEXT_AT 0x10u

/* The ROM version of the machine a CPU model stands for (Gestalt 'romv' and the word at ROMBase + 8); GUESS C27 */
uint16_t classic_rom_version(enum classic_model model);

/* The bytes the stub page needs for nstubs stubs: the dispatcher region, the identity block, the stubs and one readable
   word after the last stub. */
uint32_t classic_support_length(uint32_t nstubs);

/* Maps the stub page and fills in the dispatcher, the stubs, the vectors and both trap tables (in img->lowmem, which must be
   mapped). The dispatcher's entry depends on the exception frame of the model. Sets img->support, dispatcher, identity,
   native_base, nstubs and stubs. */
enum classic_status classic_build_traps(const struct classic_host *host, enum classic_model model, struct classic_image *img,
	struct classic_error *err);

/* CODE 0 (Segment Manager, Figure 7-2), validated: header fields and the jump table that follows the header. */
struct classic_code0 {
	const uint8_t *jt;
	uint32_t above, below, jt_length, jt_offset;
};

/* Reads SIZE (warning through the host, filling the SIZE fields of img) and CODE 0, before anything is mapped. */
/* the warning about the SIZE resource's addressing flag, once the mode is chosen (classic_world.c) */
void classic_warn_addressing(const struct classic_host *host, const struct classic_options *opt, const struct classic_image *img);
enum classic_status classic_read_size(const struct classic_host *host, const struct classic_res *res, struct classic_image *img,
	struct classic_error *err);
enum classic_status classic_read_code0(const struct classic_res *res, struct classic_code0 *c, struct classic_error *err);

/* Maps the A5 world and the stack and sets a5, jt_offset, jt_length, pc, a7, sr, stack_base and appl_limit. */
enum classic_status classic_build_world(const struct classic_host *host, const struct classic_options *opt,
	const struct classic_code0 *c, struct classic_image *img, struct classic_error *err);

/* One member of cfrg 0 (Mac OS Runtime Architectures Listing 1-3): the architecture at 0, update level at 7, usage at 22, locator kind at 23, and
   the locator's first and second words at 24 and 28, which for a resource locator are the resource type and ID (GUESS C70). */
struct classic_cfrg_member {
	uint32_t arch;
	uint8_t update, usage, where;
	uint32_t type;
	uint32_t id;
	uint32_t current_version, old_def_version;
	/* an application's library folder: the ID of its 'alis' resource, 0 for none */
	int16_t app_subdir;
	/* the fragment's name, a Pascal string inside the resource */
	const uint8_t *name;
};

/* Calls visit for each member of cfrg 0 in order until it returns nonzero. *present is 0 (and nothing is visited) when the
   application has no cfrg 0. CLASSIC_ERR_RESOURCE when the header or a member does not fit the resource. */
typedef int (*classic_cfrg_visit)(void *ctx, const struct classic_cfrg_member *member);
enum classic_status classic_cfrg_walk(const struct classic_res *res, classic_cfrg_visit visit, void *ctx, int *present,
	struct classic_error *err);

/* The address of the generated low-memory global called name, which must be size bytes and lie below 64 KiB: the one
   place a name becomes an address. Fails with CLASSIC_ERR_TABLE naming the global when the list lacks it or sizes it differently. */
enum classic_status classic_lowmem_address(const char *name, uint32_t size, uint32_t *address, struct classic_error *err);

/* The host pointer of the low-memory global called name, which must be size bytes (the generated list); NULL with err set if the
   list has no such global or defines it with another size. */
uint8_t *classic_lowmem_at(struct classic_image *img, const char *name, uint32_t size, struct classic_error *err);

/* Writes the documented initial values of the low-memory globals the builder owns (generated address list). */
enum classic_status classic_lowmem_init(struct classic_image *img, const struct classic_options *opt,
	struct classic_error *err);

/* Writes the initial values of the low-memory globals of a PowerPC (PEF) classic process into block, which is the memory at
   address 0 (CLASSIC_LOWMEM_SIZE bytes, zeroed): CurApName (app_name, at most 31 bytes), CurApRefNum (app_refnum), ROM85 and SysEvtMask. */
enum classic_status classic_lowmem_fill_process(uint8_t *block, const char *app_name, int16_t app_refnum,
	struct classic_error *err);
/* Sets SoundBase (0x266), the pointer to the main sound buffer of the Sound Driver (370 words that classic programs fill with samples, or
   with silence, directly), to the guest address buffer */
enum classic_status classic_lowmem_set_sound_base(uint8_t *block, uint32_t buffer, struct classic_error *err);

/* Maps the sound buffers of the Sound Driver (img->sound), fills them with silence and points SoundBase at the main one. 68k programs fill the
   main buffer with samples, or with silence, by writing through SoundBase (Inside Macintosh volume II, the Sound Driver, "Sound Buffers"):
   a SoundBase of 0 makes them store into low memory. */
enum classic_status classic_lowmem_sound_buffers(const struct classic_host *host, struct classic_image *img, struct classic_error *err);

/* Marks all generated low-memory globals and both trap tables in bitmap (CLASSIC_LOWMEM_SIZE / 8 bytes). */
void classic_lowmem_bitmap(uint8_t bitmap[CLASSIC_LOWMEM_SIZE / 8]);

/* Visits every trap slot and non-dispatcher exact-word variant for R1 trace metadata. */
typedef void (*classic_trace_visit_fn)(void *ctx, uint16_t word, uint8_t status, uint8_t flags, const char *name);
enum classic_status classic_traps_visit(classic_trace_visit_fn fn, void *ctx, struct classic_error *err);

#endif
