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
#define PEF_RELOC_HEADER_SIZE 12    /* Listing 8-5 */
#define PEF_NO_SECTION (-1)         /* Listing 8-3: no main, init or term */
#define PEF_EXPORT_HASH_ENTRY_SIZE 4  /* Figure 8-23 */
#define PEF_EXPORT_KEY_SIZE 4         /* Figure 8-24 */
#define PEF_EXPORTED_SYMBOL_SIZE 10   /* Listing 8-7 */
#define PEF_EXPORT_SECTION_ABSOLUTE (-2)  /* Listing 8-7: symbolValue is an absolute address */
#define PEF_EXPORT_SECTION_REEXPORT (-3)  /* Listing 8-7: symbolValue is an imported symbol index */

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
	PEF_ERR_LOADER_STRING,
	PEF_ERR_LOADER_SYMBOL_RANGE,
	PEF_ERR_RELOC_BAD_OPCODE,
	PEF_ERR_RELOC_THIRD_PARTY,
	PEF_ERR_RELOC_BOUNDS,
	PEF_ERR_RELOC_BAD_SECTION,
	PEF_ERR_RELOC_BAD_IMPORT,
	PEF_ERR_RELOC_TRUNCATED,
	PEF_ERR_RELOC_REPEAT_RANGE,
	PEF_ERR_RELOC_REPEAT_NESTED,
	PEF_ERR_RELOC_REPEAT_STALL,
	PEF_ERR_RELOC_HEADER_SECTION,
	PEF_ERR_RELOC_HEADER_DUPLICATE,
	PEF_ERR_PREPARE_BUFFER,
	PEF_ERR_PREPARE_ADDRESS,
	PEF_ERR_IMPORT_LIBRARY,
	PEF_ERR_IMPORT_SYMBOL,
	PEF_ERR_EXPORT_BOUNDS,
	PEF_ERR_EXPORT_CHAIN,
	PEF_ERR_EXPORT_SECTION,
	PEF_ERR_NOT_FOUND,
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
   the import tables are validated by pef_loader_open; the export fields are checked by the
   functions below and the relocation fields are recorded for later users. */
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
	uint32_t strings_nul_end;  /* bytes from strings_offset up to and after the table's last NUL */
	uint32_t export_hash_offset;
	uint32_t export_hash_power;  /* the hash table has 1 << power entries */
	uint32_t exported_symbol_count;
};

/* Table 8-3. Annotation only: values above PEF_SYMBOL_GLUE are passed through. PEF_SYMBOL_TOC is the
   direct data area symbol: the TOC of a PowerPC fragment, the A5 world of a CFM-68K one (RT 8-21). */
enum pef_symbol_class {
	PEF_SYMBOL_CODE = 0,
	PEF_SYMBOL_DATA = 1,
	PEF_SYMBOL_TVECT = 2,
	PEF_SYMBOL_TOC = 3,
	PEF_SYMBOL_GLUE = 4,
};

/* Listing 8-4. name is NUL-terminated, inside the container's buffer, in the file's own text encoding. */
struct pef_import_library {
	const char *name;
	uint32_t old_imp_version;
	uint32_t current_version;
	uint32_t symbol_count;
	uint32_t first_symbol;  /* index of this library's first imported symbol */
	int weak;         /* options 0x40: preparation goes on if the library is missing */
	int init_before;  /* options 0x80: the library must be initialized before this fragment */
};

/* Figure 8-7 and 8-8. */
struct pef_import_symbol {
	const char *name;  /* NUL-terminated, inside the container's buffer */
	uint8_t symbol_class;  /* enum pef_symbol_class */
	int weak;
};

const char *pef_status_string(enum pef_status status);

/* Validates the header and section table of buf and keeps buf; the caller keeps it alive. Accepts the
   architectures 'pwpc' and 'm68k' (RT 8-5) and nothing else. A CFM-68K application's 'rseg' 0 descriptor
   has 'rseg' in tag2 and is not a container: PEF_ERR_BAD_TAG2 (GUESS G49). */
enum pef_status pef_open(const uint8_t *buf, size_t len, struct pef_container *out);

enum pef_status pef_section(const struct pef_container *c, unsigned index, struct pef_section *out);

/* Whether the loader allocates and fills a section of this kind (Table 8-1): code, unpacked data,
   pattern data, constant and executable data are instantiated; the loader, debug, exception and
   traceback kinds, and any kind not in the table, are not. s must not be NULL; only s->kind is read. */
int pef_section_is_instantiated(const struct pef_section *s);

/*
 * Expands the pattern-initialized data in src (the packedSize bytes of a kind 2 section) into dst.
 * dst_len must be the section's unpackedSize and the pattern must fill it exactly (GUESS G9).
 * On failure the contents of dst are unspecified. dst may be NULL when dst_len is 0.
 */
enum pef_status pef_unpack_pidata(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len);
/* Finds the loader section of c and decodes its header. Checks that the library and symbol tables
   fit in the section, that main, init and term name instantiated sections and offsets inside them,
   and every imported library and symbol (see the accessors), so the accessors cannot fail on a
   valid index. The result points into c's buffer. */
enum pef_status pef_loader_open(const struct pef_container *c, struct pef_loader *out);

/* Imported library or symbol index: PEF_ERR_BAD_INDEX past the counts in l. Besides that, they fail with
   PEF_ERR_RESERVED_NONZERO for a library whose reserved fields are not 0, PEF_ERR_LOADER_STRING for a
   name that is not NUL-terminated inside the string table, and PEF_ERR_LOADER_SYMBOL_RANGE for a library
   whose symbols are not all inside the symbol table. */
enum pef_status pef_loader_library(const struct pef_loader *l, uint32_t index, struct pef_import_library *out);
enum pef_status pef_loader_symbol(const struct pef_loader *l, uint32_t index, struct pef_import_symbol *out);

/* One section as the relocations see it: where it was instantiated (guest address) and its
 * defaultAddress from the section header. */
struct pef_reloc_section {
	uint32_t address;
	uint32_t default_address;
	uint8_t instantiated;
};

struct pef_reloc_ctx {
	const struct pef_reloc_section *sections;  /* indexed by section number */
	uint32_t section_count;
	const uint32_t *imports;  /* guest address of each imported symbol, by import index */
	uint32_t import_count;
};

/* Runs reloc_blocks 16-bit big-endian relocation blocks (Listing 8-6) over section, which is
 * section_len bytes. relocAddress starts at offset 0. All values are guest uint32 and stored
 * big-endian. On failure the section may be partly relocated and must be discarded. The instructions mean
 * the same for both architectures (GUESS G47). RelocTVector12 relocates 12-byte items (Table 8-5); whether a
 * CFM-68K application's vectors are relocated that way is open (CFM68K.md CG22). */
enum pef_status pef_relocate(uint8_t *section, uint32_t section_len, const uint8_t *relocs,
	uint32_t reloc_blocks, const struct pef_reloc_ctx *ctx);

/* Listing 8-5, for the section it was found for. */
struct pef_reloc_header {
	uint8_t present;  /* 1 if the loader has a relocation header for this section */
	uint32_t reloc_count;  /* 16-bit relocation blocks */
	uint32_t first_reloc_offset;  /* bytes from the start of the relocation area */
};

/* Main, init or term of a loader, as the guest address of the transition vector (Listing 8-3). */
struct pef_entry {
	uint8_t present;
	uint32_t address;
};

struct pef_entry_points {
	struct pef_entry main, init, term;
};

/* Computes the entry points of l from the section addresses set by pef_instantiate: the guest address of
   the named position, the same for both architectures, and nothing is decoded. Init and term name
   transition vectors (RT 8-17), 8 bytes in a library, {code, TOC} or {code, A5}. What main designates in an
   m68k container is open (CFM68K.md CG20, GUESS G48). An absent entry (section -1) has present 0.
   PEF_ERR_PREPARE_ADDRESS if an address does not fit 32 bits. */
enum pef_status pef_entry_points(const struct pef_loader *l, const struct pef_reloc_section *sections,
	struct pef_entry_points *out);

/* How the caller supplies imports. Both callbacks return nonzero if found. find_library says whether
   the library is available; find_symbol is only called for an available library and stores the
   address the importer's pointer must receive: a plain code address for a code symbol (class 0), the
   data address for a data symbol (class 1), and the address of the transition vector only for a
   tvector symbol (class 2). For TOC (3), glue (4) and other classes the text gives no rule; the
   caller stores the symbol's address. */
struct pef_resolver {
	void *ctx;
	int (*find_library)(void *ctx, const struct pef_import_library *lib);
	int (*find_symbol)(void *ctx, const struct pef_import_library *lib, const struct pef_import_symbol *sym,
		uint32_t *address);
};

/* Everything pef_prepare needs and returns. All arrays have one entry per section of the container,
   except imports. */
struct pef_prepare_io {
	uint8_t *const *hosts;  /* in: host buffers, as for pef_instantiate */
	struct pef_reloc_section *sections;  /* in: address of each section; out: the rest (pef_instantiate) */
	struct pef_reloc_header *headers;  /* scratch, filled by pef_reloc_headers */
	uint32_t *imports;  /* out: guest address of each imported symbol, as for pef_resolve_imports */
	uint32_t import_capacity;
	struct pef_resolver resolver;  /* in */
	struct pef_entry_points entries;  /* out: main, init and term as guest addresses */
};

/* Prepares the fragment c (chapter 1, "Preparing a Closure", steps 2 to 4 and the entry points):
   validates the loader and the relocation headers, instantiates the sections, resolves the imports and
   runs every section's relocations over its host buffer, in that order, then computes main, init and
   term. Nothing is written before the loader, the relocation headers and every buffer and address have
   been checked. Any failure leaves the buffers unspecified and must discard them. The init routine is
   not run: that is the caller's job. Fails like the functions it calls, and with PEF_ERR_NO_LOADER
   if c has no loader section. Relocations may touch any byte below the section's totalSize (GUESS G38). */
enum pef_status pef_prepare(const struct pef_container *c, struct pef_prepare_io *io);

/* Exported symbols (Listing 8-7, Figures 8-22 to 8-24). The export key table follows the hash table and the
   exported symbol table follows the key table, in the order of Figure 8-22. */

/* Where the symbol lives, from the sectionIndex field of Listing 8-7. */
enum pef_export_kind {
	PEF_EXPORT_IN_SECTION,  /* value is an offset from the start of section `section` */
	PEF_EXPORT_ABSOLUTE,    /* sectionIndex -2: value is an absolute address */
	PEF_EXPORT_REEXPORT,    /* sectionIndex -3: value is the index of an imported symbol that is re-exported */
};

struct pef_export {
	const char *name;  /* inside the container's buffer and NOT NUL-terminated: use name_len */
	uint32_t name_len;
	uint8_t symbol_class;  /* enum pef_symbol_class; the flag bits of the class byte are dropped */
	enum pef_export_kind kind;
	int32_t section;  /* the section index for PEF_EXPORT_IN_SECTION (not checked against the container) */
	uint32_t value;
};

/* The hash word of a name (Figure 8-24): its length in the upper 16 bits and an encoding of its bytes in
   the lower 16. Stops at len bytes or at the first NUL, whichever comes first. */
uint32_t pef_hash_word(const char *name, uint16_t len);

/* The hash table slot of a hash word for a table of 1 << power entries; power must not exceed 30. */
uint32_t pef_hash_index(uint32_t hash_word, uint32_t power);

/* Checks that the export hash table, export key table and exported symbol table fit in the loader
   section, that every hash chain lies inside the tables, and that every exported symbol decodes (see
   pef_export_symbol). PEF_ERR_EXPORT_BOUNDS: more exports than the 18-bit chain index can reach, a hash
   table power above 30, or a table that leaves the section. PEF_ERR_EXPORT_CHAIN: a hash chain that
   leaves the exported symbol table. */
enum pef_status pef_exports_check(const struct pef_loader *l);

/* Exported symbol `index`, in table order. Besides the statuses of pef_exports_check it fails with
   PEF_ERR_BAD_INDEX past the exported symbol count, PEF_ERR_LOADER_STRING for a name that leaves the string
   table, and PEF_ERR_EXPORT_SECTION for a sectionIndex that is -1 or below -3, or a re-exported import
   index outside the imported symbol table. */
enum pef_status pef_export_symbol(const struct pef_loader *l, uint32_t index, struct pef_export *out);

/* Looks a name up the way Figure 8-22 describes: hash word, hash slot, then the chain. Only entries whose
   key matches are decoded, so a damaged entry elsewhere does not fail the lookup. A NUL inside the first
   name_len bytes ends the name. PEF_ERR_NOT_FOUND when there is no such export, including a name longer
   than the 16-bit length field can record. */
enum pef_status pef_find_export(const struct pef_loader *l, const char *name, size_t name_len, struct pef_export *out);

#endif
