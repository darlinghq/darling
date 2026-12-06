/* SPDX-License-Identifier: GPL-3.0-only */
/* Parser for the Preferred Executable Format container (Mac OS Runtime Architectures, ch. 8). */
#ifndef PEF_PEF_H
#define PEF_PEF_H

#include <stddef.h>
#include <stdint.h>

#define PEF_HEADER_SIZE 40          /* Listing 8-1 */
#define PEF_SECTION_HEADER_SIZE 28  /* Listing 8-2 */
#define PEF_LOADER_HEADER_SIZE 56   /* Listing 8-3 */
#define PEF_IMPORTED_LIBRARY_SIZE 24  /* Listing 8-4 */
#define PEF_IMPORTED_SYMBOL_SIZE 4    /* Figure 8-7 */
#define PEF_NO_SECTION (-1)         /* Listing 8-3: no main, init or term */

enum pef_status {
	PEF_OK = 0,
	PEF_ERR_TOO_SHORT,
	PEF_ERR_BAD_TAG1,
	PEF_ERR_BAD_TAG2,
	PEF_ERR_BAD_ARCHITECTURE,
	PEF_ERR_BAD_VERSION,
	PEF_ERR_SECTION_TABLE_BOUNDS,
	PEF_ERR_SECTION_CONTENTS_BOUNDS,
	PEF_ERR_RESERVED_NONZERO,
	PEF_ERR_BAD_SECTION_KIND,
	PEF_ERR_SECTION_ORDER,
	PEF_ERR_MULTIPLE_LOADER,
	PEF_ERR_INST_COUNT,
	PEF_ERR_BAD_SIZES,
	PEF_ERR_READONLY_ZERO_FILL,
	PEF_ERR_BAD_INDEX,
	PEF_ERR_PIDATA_TRUNCATED,
	PEF_ERR_PIDATA_OVERRUN,
	PEF_ERR_PIDATA_SHORT,
	PEF_ERR_PIDATA_OPCODE,
	PEF_ERR_PIDATA_ARGUMENT,
	PEF_ERR_NO_LOADER,
	PEF_ERR_LOADER_TOO_SHORT,
	PEF_ERR_LOADER_BOUNDS,
	PEF_ERR_LOADER_SECTION,
};

enum pef_arch { PEF_ARCH_PPC, PEF_ARCH_M68K };

/* Table 8-1 */
enum pef_section_kind {
	PEF_SECTION_CODE = 0,
	PEF_SECTION_UNPACKED_DATA = 1,
	PEF_SECTION_PATTERN_DATA = 2,
	PEF_SECTION_CONSTANT = 3,
	PEF_SECTION_LOADER = 4,
	PEF_SECTION_DEBUG = 5,
	PEF_SECTION_EXECUTABLE_DATA = 6,
	PEF_SECTION_EXCEPTION = 7,
	PEF_SECTION_TRACEBACK = 8,
};

/* Table 8-2 */
enum pef_share_kind { PEF_SHARE_PROCESS = 1, PEF_SHARE_GLOBAL = 4, PEF_SHARE_PROTECTED = 5 };

struct pef_container {
	const uint8_t *buf;
	size_t len;
	enum pef_arch arch;
	uint32_t format_version;
	uint32_t date_time_stamp;
	uint32_t old_def_version;
	uint32_t old_imp_version;
	uint32_t current_version;
	uint16_t section_count;
	uint16_t inst_section_count;
};

struct pef_section {
	int32_t name_offset;  /* -1: no name */
	uint32_t default_address;
	uint32_t total_size;
	uint32_t unpacked_size;
	uint32_t packed_size;
	uint32_t container_offset;
	uint8_t kind;        /* enum pef_section_kind */
	uint8_t share_kind;  /* enum pef_share_kind; not validated */
	uint8_t alignment;
};

/* The decoded loader header (Listing 8-3). Offsets are in bytes; the main, init and term offsets are
   from the start of their section, every other offset from the start of the loader section. Only
   the import tables are validated; the relocation and export fields are recorded for later users. */
struct pef_loader {
	const uint8_t *buf;  /* the loader section contents, inside the container's buffer */
	size_t len;
	int32_t main_section;  /* PEF_NO_SECTION, or an instantiated section */
	uint32_t main_offset;
	int32_t init_section;
	uint32_t init_offset;
	int32_t term_section;
	uint32_t term_offset;
	uint32_t library_count;
	uint32_t symbol_count;  /* total imported symbols */
	uint32_t reloc_section_count;
	uint32_t reloc_instr_offset;
	uint32_t strings_offset;
	uint32_t strings_end;  /* end of the string table: export_hash_offset if above strings_offset, else len */
	uint32_t export_hash_offset;
	uint32_t export_hash_power;  /* the hash table has 1 << power entries */
	uint32_t exported_symbol_count;
};

const char *pef_status_string(enum pef_status status);

/* Validates the header and section table of buf and keeps buf; the caller keeps it alive. */
enum pef_status pef_open(const uint8_t *buf, size_t len, struct pef_container *out);

enum pef_status pef_section(const struct pef_container *c, unsigned index, struct pef_section *out);

/*
 * Expands the pattern-initialized data in src (the packedSize bytes of a kind 2 section) into dst.
 * dst_len must be the section's unpackedSize and the pattern must fill it exactly (GUESS G9).
 * On failure the contents of dst are unspecified. dst may be NULL when dst_len is 0.
 */
enum pef_status pef_unpack_pidata(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len);
/* Finds the loader section of c and decodes its header. Checks that the library and symbol tables
   fit in the section and that main, init and term name instantiated sections and offsets inside
   them. The result points into c's buffer. */
enum pef_status pef_loader_open(const struct pef_container *c, struct pef_loader *out);

#endif
