/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// macho-interface <output> <mach-o file> [<interface file>...]
//
// Writes what a static linker reads from a Mach-O dylib when it links another image against it, as
// text, to <output>: for every slice its architecture, file type and header flags, its install name
// and versions, the dylibs it loads and re-exports, its umbrella and client names, run paths,
// platform versions, Objective-C image info, and its exported symbols with their flags (not their
// addresses). The file is written only when its content changes, so that the build can make the
// images that link a dylib depend on this file instead of on the dylib itself: a change inside the
// dylib that leaves this description alone links nothing else again.
//
// A dylib that re-exports other dylibs exports their symbols too. The interface files given after
// the Mach-O file are those of the libraries it is linked with; the ones whose install name is one
// the dylib re-exports are copied into its own interface, so that it changes with theirs. A
// re-exported dylib that has no interface file among them is named on a line "reexport-unresolved".

#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAGIC_FAT 0xcafebabeu
#define MAGIC_FAT64 0xcafebabfu
#define MAGIC_32 0xfeedfaceu
#define MAGIC_64 0xfeedfacfu
#define CIGAM_32 0xcefaedfeu
#define CIGAM_64 0xcffaedfeu

#define CMD_SEGMENT 0x1u
#define CMD_SYMTAB 0x2u
#define CMD_LOAD_DYLIB 0xcu
#define CMD_ID_DYLIB 0xdu
#define CMD_SUB_FRAMEWORK 0x12u
#define CMD_SUB_UMBRELLA 0x13u
#define CMD_SUB_CLIENT 0x14u
#define CMD_SUB_LIBRARY 0x15u
#define CMD_SEGMENT_64 0x19u
#define CMD_LAZY_LOAD_DYLIB 0x20u
#define CMD_DYLD_INFO 0x22u
#define CMD_VERSION_MIN_MACOSX 0x24u
#define CMD_VERSION_MIN_IPHONEOS 0x25u
#define CMD_VERSION_MIN_TVOS 0x2fu
#define CMD_VERSION_MIN_WATCHOS 0x30u
#define CMD_BUILD_VERSION 0x32u
#define CMD_REQ_DYLD 0x80000000u
#define CMD_LOAD_WEAK_DYLIB (0x18u | CMD_REQ_DYLD)
#define CMD_RPATH (0x1cu | CMD_REQ_DYLD)
#define CMD_REEXPORT_DYLIB (0x1fu | CMD_REQ_DYLD)
#define CMD_DYLD_INFO_ONLY (0x22u | CMD_REQ_DYLD)
#define CMD_LOAD_UPWARD_DYLIB (0x23u | CMD_REQ_DYLD)
#define CMD_DYLD_EXPORTS_TRIE (0x33u | CMD_REQ_DYLD)

#define SYM_STAB 0xe0u
#define SYM_PEXT 0x10u
#define SYM_TYPE 0x0eu
#define SYM_EXT 0x01u
#define SYM_UNDF 0x0u
#define SYM_PBUD 0xcu
#define SYM_INDR 0xau

#define EXPORT_REEXPORT 0x08u
#define EXPORT_STUB_AND_RESOLVER 0x10u

static const char* progname = "macho-interface";
static const char* input_path;

static void fail(const char* fmt, ...)
{
	va_list ap;
	fprintf(stderr, "%s: %s: ", progname, input_path ? input_path : "");
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fputc('\n', stderr);
	exit(EXIT_FAILURE);
}

// A growing text buffer
struct text
{
	char* data;
	size_t len, cap;
};

static void text_append(struct text* t, const char* s, size_t n)
{
	if (t->len + n + 1 > t->cap)
	{
		size_t cap = t->cap ? t->cap : 4096;
		while (t->len + n + 1 > cap)
			cap *= 2;
		char* data = realloc(t->data, cap);
		if (!data)
			fail("out of memory");
		t->data = data;
		t->cap = cap;
	}
	memcpy(t->data + t->len, s, n);
	t->len += n;
	t->data[t->len] = '\0';
}

static void text_printf(struct text* t, const char* fmt, ...)
{
	char small[512];
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(small, sizeof(small), fmt, ap);
	va_end(ap);
	if (n < 0)
		fail("formatting failed");
	if ((size_t) n < sizeof(small))
	{
		text_append(t, small, n);
		return;
	}
	char* big = malloc(n + 1);
	if (!big)
		fail("out of memory");
	va_start(ap, fmt);
	vsnprintf(big, n + 1, fmt, ap);
	va_end(ap);
	text_append(t, big, n);
	free(big);
}

// A list of strings
struct strings
{
	char** items;
	size_t count, cap;
};

static void strings_add(struct strings* l, char* s)
{
	if (l->count == l->cap)
	{
		l->cap = l->cap ? l->cap * 2 : 64;
		l->items = realloc(l->items, l->cap * sizeof(char*));
		if (!l->items)
			fail("out of memory");
	}
	l->items[l->count++] = s;
}

static bool strings_contains(const struct strings* l, const char* s)
{
	for (size_t i = 0; i < l->count; i++)
		if (strcmp(l->items[i], s) == 0)
			return true;
	return false;
}

static char* xstrdup_printf(const char* fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	char* s = malloc(n + 1);
	if (!s)
		fail("out of memory");
	va_start(ap, fmt);
	vsnprintf(s, n + 1, fmt, ap);
	va_end(ap);
	return s;
}

static int compare_strings(const void* a, const void* b)
{
	return strcmp(*(char* const*) a, *(char* const*) b);
}

static char* read_file(const char* path, size_t* size, bool missing_ok)
{
	FILE* f = fopen(path, "rb");
	if (!f)
	{
		if (missing_ok && errno == ENOENT)
			return NULL;
		fprintf(stderr, "%s: cannot open %s: %s\n", progname, path, strerror(errno));
		exit(EXIT_FAILURE);
	}
	struct text t = { 0 };
	char buf[65536];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
		text_append(&t, buf, n);
	if (ferror(f))
	{
		fprintf(stderr, "%s: cannot read %s\n", progname, path);
		exit(EXIT_FAILURE);
	}
	fclose(f);
	if (!t.data)
		text_append(&t, "", 0);
	*size = t.len;
	return t.data;
}

// One slice of the input, with the byte order of its fields
struct slice
{
	const uint8_t* base;
	uint64_t size;
	bool swap;
	bool is64;
};

static uint32_t rd32(const struct slice* s, uint64_t off)
{
	if (off + 4 > s->size || off + 4 < off)
		fail("truncated Mach-O file");
	const uint8_t* p = s->base + off;
	if (s->swap)
		return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3];
	return ((uint32_t) p[3] << 24) | ((uint32_t) p[2] << 16) | ((uint32_t) p[1] << 8) | p[0];
}

static uint16_t rd16(const struct slice* s, uint64_t off)
{
	if (off + 2 > s->size || off + 2 < off)
		fail("truncated Mach-O file");
	const uint8_t* p = s->base + off;
	if (s->swap)
		return (uint16_t) ((p[0] << 8) | p[1]);
	return (uint16_t) ((p[1] << 8) | p[0]);
}

static uint8_t rd8(const struct slice* s, uint64_t off)
{
	if (off >= s->size)
		fail("truncated Mach-O file");
	return s->base[off];
}

// A NUL-terminated string at off that ends before limit
static const char* rdstr(const struct slice* s, uint64_t off, uint64_t limit)
{
	if (limit > s->size)
		limit = s->size;
	if (off >= limit)
		fail("string outside its load command or table");
	const char* p = (const char*) s->base + off;
	if (!memchr(p, '\0', limit - off))
		fail("unterminated string");
	return p;
}

static const char* lc_string(const struct slice* s, uint64_t lc, uint32_t cmdsize, uint32_t field)
{
	uint32_t off = rd32(s, lc + field);
	if (off >= cmdsize)
		fail("load command string offset out of range");
	return rdstr(s, lc + off, lc + cmdsize);
}

static const char* version_string(uint32_t v, char* buf, size_t len)
{
	snprintf(buf, len, "%u.%u.%u", v >> 16, (v >> 8) & 0xff, v & 0xff);
	return buf;
}

static uint64_t uleb(const uint8_t** p, const uint8_t* end)
{
	uint64_t result = 0;
	unsigned shift = 0;
	for (;;)
	{
		if (*p >= end)
			fail("truncated export trie");
		uint8_t byte = *(*p)++;
		if (shift < 64)
			result |= (uint64_t) (byte & 0x7f) << shift;
		shift += 7;
		if (!(byte & 0x80))
			break;
		if (shift > 70)
			fail("bad ULEB128 in the export trie");
	}
	return result;
}

struct trie_walk
{
	const uint8_t* start;
	const uint8_t* end;
	struct strings* out;
	struct strings* dylibs; // the load commands that a re-export's ordinal counts
	char* name;
	size_t name_cap;
	unsigned long visits;
};

static void trie_node(struct trie_walk* w, uint64_t offset, size_t name_len, unsigned depth)
{
	if (offset >= (uint64_t) (w->end - w->start))
		fail("export trie node out of range");
	if (depth > 4096 || ++w->visits > 16u * (unsigned long) (w->end - w->start) + 16)
		fail("export trie has a cycle");

	const uint8_t* p = w->start + offset;
	uint64_t terminal_size = uleb(&p, w->end);
	const uint8_t* children = p + terminal_size;
	if (terminal_size > (uint64_t) (w->end - p))
		fail("export trie terminal out of range");
	if (terminal_size)
	{
		uint64_t flags = uleb(&p, children);
		if (flags & EXPORT_REEXPORT)
		{
			uint64_t ordinal = uleb(&p, children);
			const char* import = (const char*) p;
			if (!memchr(import, '\0', children - p))
				fail("unterminated re-export name in the export trie");
			const char* lib = (ordinal >= 1 && ordinal <= w->dylibs->count) ? w->dylibs->items[ordinal - 1] : NULL;
			strings_add(w->out, xstrdup_printf("export\t%.*s\t0x%llx\treexport\t%s\t%s", (int) name_len, w->name,
				(unsigned long long) flags, lib ? lib : "?", *import ? import : "(same name)"));
		}
		else
			strings_add(w->out, xstrdup_printf("export\t%.*s\t0x%llx", (int) name_len, w->name, (unsigned long long) flags));
	}

	p = children;
	if (p >= w->end)
		fail("truncated export trie");
	uint8_t child_count = *p++;
	for (unsigned i = 0; i < child_count; i++)
	{
		const char* edge = (const char*) p;
		const uint8_t* nul = memchr(edge, '\0', w->end - p);
		if (!nul)
			fail("unterminated edge in the export trie");
		size_t edge_len = (size_t) (nul - p);
		p = nul + 1;
		uint64_t child = uleb(&p, w->end);
		if (name_len + edge_len + 1 > w->name_cap)
		{
			while (name_len + edge_len + 1 > w->name_cap)
				w->name_cap = w->name_cap ? w->name_cap * 2 : 256;
			w->name = realloc(w->name, w->name_cap);
			if (!w->name)
				fail("out of memory");
		}
		memcpy(w->name + name_len, edge, edge_len);
		trie_node(w, child, name_len + edge_len, depth + 1);
	}
}

static void describe_slice(const struct slice* s, struct text* out, struct strings* reexports)
{
	uint64_t header_size = s->is64 ? 32 : 28;
	uint32_t cputype = rd32(s, 4);
	uint32_t cpusubtype = rd32(s, 8);
	uint32_t filetype = rd32(s, 12);
	uint32_t ncmds = rd32(s, 16);
	uint32_t sizeofcmds = rd32(s, 20);
	uint32_t flags = rd32(s, 24);
	if (header_size + sizeofcmds > s->size)
		fail("load commands extend past the end of the slice");

	// the capability bits of the subtype (CPU_SUBTYPE_MASK) are left out: they do not change what links
	text_printf(out, "slice\t%u\t%u\tfiletype\t%u\tflags\t0x%x\n", cputype, cpusubtype & 0x00ffffffu, filetype, flags);

	struct strings dylibs = { 0 };
	struct strings symbols = { 0 };
	uint64_t lc = header_size;
	uint64_t end = header_size + sizeofcmds;
	uint32_t symoff = 0, nsyms = 0, stroff = 0, strsize = 0;
	uint32_t export_off = 0, export_size = 0;
	char v1[32], v2[32];

	for (uint32_t i = 0; i < ncmds; i++)
	{
		if (lc + 8 > end)
			fail("load command %u extends past the load commands", i);
		uint32_t cmd = rd32(s, lc);
		uint32_t cmdsize = rd32(s, lc + 4);
		if (cmdsize < 8 || lc + cmdsize > end)
			fail("load command %u has a bad size", i);

		switch (cmd)
		{
			case CMD_ID_DYLIB:
			case CMD_LOAD_DYLIB:
			case CMD_LOAD_WEAK_DYLIB:
			case CMD_REEXPORT_DYLIB:
			case CMD_LAZY_LOAD_DYLIB:
			case CMD_LOAD_UPWARD_DYLIB:
			{
				if (cmdsize < 24)
					fail("dylib load command too small");
				const char* name = lc_string(s, lc, cmdsize, 8);
				uint32_t timestamp = rd32(s, lc + 12);
				uint32_t current = rd32(s, lc + 16);
				uint32_t compat = rd32(s, lc + 20);
				const char* kind = "load";
				switch (cmd)
				{
					case CMD_ID_DYLIB: kind = "id"; break;
					case CMD_LOAD_WEAK_DYLIB: kind = "load-weak"; break;
					case CMD_REEXPORT_DYLIB: kind = "reexport"; break;
					case CMD_LAZY_LOAD_DYLIB: kind = "load-lazy"; break;
					case CMD_LOAD_UPWARD_DYLIB: kind = "load-upward"; break;
				}
				// an image that links this dylib copies its timestamp and versions into its own load command
				text_printf(out, "%s\t%s\tcompat\t%s\tcurrent\t%s\ttimestamp\t%u\n", kind, name,
					version_string(compat, v1, sizeof(v1)), version_string(current, v2, sizeof(v2)), timestamp);
				if (cmd != CMD_ID_DYLIB)
					strings_add(&dylibs, (char*) name);
				if (cmd == CMD_REEXPORT_DYLIB && !strings_contains(reexports, name))
					strings_add(reexports, strdup(name));
				break;
			}
			case CMD_SUB_FRAMEWORK:
			case CMD_SUB_UMBRELLA:
			case CMD_SUB_CLIENT:
			case CMD_SUB_LIBRARY:
			case CMD_RPATH:
			{
				if (cmdsize < 12)
					fail("load command too small");
				const char* kind = "rpath";
				switch (cmd)
				{
					case CMD_SUB_FRAMEWORK: kind = "sub-framework"; break;
					case CMD_SUB_UMBRELLA: kind = "sub-umbrella"; break;
					case CMD_SUB_CLIENT: kind = "sub-client"; break;
					case CMD_SUB_LIBRARY: kind = "sub-library"; break;
				}
				text_printf(out, "%s\t%s\n", kind, lc_string(s, lc, cmdsize, 8));
				break;
			}
			case CMD_BUILD_VERSION:
				if (cmdsize < 24)
					fail("LC_BUILD_VERSION too small");
				text_printf(out, "build-version\t%u\tminos\t%s\tsdk\t%s\n", rd32(s, lc + 8),
					version_string(rd32(s, lc + 12), v1, sizeof(v1)), version_string(rd32(s, lc + 16), v2, sizeof(v2)));
				break;
			case CMD_VERSION_MIN_MACOSX:
			case CMD_VERSION_MIN_IPHONEOS:
			case CMD_VERSION_MIN_TVOS:
			case CMD_VERSION_MIN_WATCHOS:
				if (cmdsize < 16)
					fail("version load command too small");
				text_printf(out, "version-min\t0x%x\t%s\tsdk\t%s\n", cmd,
					version_string(rd32(s, lc + 8), v1, sizeof(v1)), version_string(rd32(s, lc + 12), v2, sizeof(v2)));
				break;
			case CMD_SYMTAB:
				if (cmdsize < 24)
					fail("LC_SYMTAB too small");
				symoff = rd32(s, lc + 8);
				nsyms = rd32(s, lc + 12);
				stroff = rd32(s, lc + 16);
				strsize = rd32(s, lc + 20);
				break;
			case CMD_DYLD_INFO:
			case CMD_DYLD_INFO_ONLY:
				if (cmdsize < 48)
					fail("LC_DYLD_INFO too small");
				export_off = rd32(s, lc + 40);
				export_size = rd32(s, lc + 44);
				break;
			case CMD_DYLD_EXPORTS_TRIE:
				if (cmdsize < 16)
					fail("LC_DYLD_EXPORTS_TRIE too small");
				export_off = rd32(s, lc + 8);
				export_size = rd32(s, lc + 12);
				break;
			case CMD_SEGMENT:
			case CMD_SEGMENT_64:
			{
				// the Objective-C image info, which the linker checks for compatibility between images
				uint64_t seg_size = s->is64 ? 72 : 56;
				uint64_t sect_size = s->is64 ? 80 : 68;
				if (cmdsize < seg_size)
					fail("segment load command too small");
				uint32_t nsects = rd32(s, lc + seg_size - 8);
				if (nsects > (cmdsize - seg_size) / sect_size)
					fail("segment load command has more sections than fit");
				for (uint32_t j = 0; j < nsects; j++)
				{
					uint64_t sect = lc + seg_size + j * sect_size;
					char sectname[17], segname[17];
					memcpy(sectname, s->base + sect, 16);
					memcpy(segname, s->base + sect + 16, 16);
					sectname[16] = segname[16] = '\0';
					if (strcmp(sectname, "__objc_imageinfo") != 0 && strcmp(sectname, "__image_info") != 0)
						continue;
					uint64_t size = s->is64 ? ((uint64_t) rd32(s, sect + 40) | ((uint64_t) rd32(s, sect + 44) << 32)) : rd32(s, sect + 36);
					uint32_t offset = rd32(s, sect + (s->is64 ? 48 : 40));
					if (size >= 8 && offset)
						text_printf(out, "objc-image-info\t%s\t%s\t0x%x\t0x%x\n", segname, sectname,
							rd32(s, offset), rd32(s, (uint64_t) offset + 4));
				}
				break;
			}
		}
		lc += cmdsize;
	}

	if (export_size)
	{
		if ((uint64_t) export_off + export_size > s->size)
			fail("export trie outside the slice");
		struct trie_walk w = {
			.start = s->base + export_off,
			.end = s->base + export_off + export_size,
			.out = &symbols,
			.dylibs = &dylibs,
		};
		trie_node(&w, 0, 0, 0);
		free(w.name);
	}

	if (nsyms)
	{
		uint64_t entry = s->is64 ? 16 : 12;
		if ((uint64_t) symoff + (uint64_t) nsyms * entry > s->size || (uint64_t) stroff + strsize > s->size)
			fail("symbol table outside the slice");
		for (uint32_t i = 0; i < nsyms; i++)
		{
			uint64_t sym = symoff + i * entry;
			uint32_t strx = rd32(s, sym);
			uint8_t type = rd8(s, sym + 4);
			uint16_t desc = rd16(s, sym + 6);
			if ((type & SYM_STAB) || !(type & SYM_EXT) || (type & SYM_PEXT))
				continue;
			uint8_t kind = type & SYM_TYPE;
			if (kind == SYM_UNDF || kind == SYM_PBUD)
				continue;
			const char* name = rdstr(s, (uint64_t) stroff + strx, (uint64_t) stroff + strsize);
			if (kind == SYM_INDR)
			{
				// n_value is the string table index of the symbol it stands for
				uint32_t target = rd32(s, sym + ((s->is64 && s->swap) ? 12 : 8));
				strings_add(&symbols, xstrdup_printf("symbol\t%s\t0x%x\t0x%x\tindirect\t%s", name, kind, desc,
					rdstr(s, (uint64_t) stroff + target, (uint64_t) stroff + strsize)));
			}
			else
				strings_add(&symbols, xstrdup_printf("symbol\t%s\t0x%x\t0x%x", name, kind, desc));
		}
	}

	qsort(symbols.items, symbols.count, sizeof(char*), compare_strings);
	for (size_t i = 0; i < symbols.count; i++)
	{
		text_printf(out, "%s\n", symbols.items[i]);
		free(symbols.items[i]);
	}
	free(symbols.items);
	free(dylibs.items);
}

static void describe_thin(const uint8_t* base, uint64_t size, struct text* out, struct strings* reexports)
{
	struct slice s = { .base = base, .size = size };
	if (size < 28)
		fail("not a Mach-O file");
	uint32_t magic = (uint32_t) base[0] | ((uint32_t) base[1] << 8) | ((uint32_t) base[2] << 16) | ((uint32_t) base[3] << 24);
	switch (magic)
	{
		case MAGIC_32: break;
		case MAGIC_64: s.is64 = true; break;
		case CIGAM_32: s.swap = true; break;
		case CIGAM_64: s.swap = true; s.is64 = true; break;
		default: fail("not a Mach-O file");
	}
	describe_slice(&s, out, reexports);
}

static void describe(const uint8_t* data, uint64_t size, struct text* out, struct strings* reexports)
{
	if (size < 8)
		fail("not a Mach-O file");
	uint32_t magic = ((uint32_t) data[0] << 24) | ((uint32_t) data[1] << 16) | ((uint32_t) data[2] << 8) | data[3];
	if (magic != MAGIC_FAT && magic != MAGIC_FAT64)
	{
		describe_thin(data, size, out, reexports);
		return;
	}

	// the fat header is big-endian
	struct slice fat = { .base = data, .size = size, .swap = true };
	uint32_t count = rd32(&fat, 4);
	uint64_t entry = magic == MAGIC_FAT64 ? 32 : 20;
	if (count == 0 || 8 + count * entry > size)
		fail("bad fat header");
	text_printf(out, "fat\t%u\n", count);
	for (uint32_t i = 0; i < count; i++)
	{
		uint64_t e = 8 + i * entry;
		uint64_t offset, slice_size;
		if (magic == MAGIC_FAT64)
		{
			offset = ((uint64_t) rd32(&fat, e + 8) << 32) | rd32(&fat, e + 12);
			slice_size = ((uint64_t) rd32(&fat, e + 16) << 32) | rd32(&fat, e + 20);
		}
		else
		{
			offset = rd32(&fat, e + 8);
			slice_size = rd32(&fat, e + 12);
		}
		if (offset > size || slice_size > size - offset)
			fail("fat slice %u outside the file", i);
		describe_thin(data + offset, slice_size, out, reexports);
	}
}

// The install names that an interface file describes (its "id" lines, not those of what it folds in)
static bool interface_has_id(const char* content, const char* name)
{
	size_t name_len = strlen(name);
	const char* line = content;
	while (*line)
	{
		const char* eol = strchr(line, '\n');
		size_t len = eol ? (size_t) (eol - line) : strlen(line);
		if (len > 3 + name_len && strncmp(line, "id\t", 3) == 0 && strncmp(line + 3, name, name_len) == 0
			&& line[3 + name_len] == '\t')
			return true;
		if (!eol)
			break;
		line = eol + 1;
	}
	return false;
}

static void make_parent_directory(const char* path)
{
	char* dir = strdup(path);
	if (!dir)
		fail("out of memory");
	for (char* p = dir + 1; *p; p++)
	{
		if (*p != '/')
			continue;
		*p = '\0';
		if (mkdir(dir, 0777) != 0 && errno != EEXIST)
		{
			fprintf(stderr, "%s: cannot create %s: %s\n", progname, dir, strerror(errno));
			exit(EXIT_FAILURE);
		}
		*p = '/';
	}
	free(dir);
}

static void write_if_different(const char* path, const struct text* content)
{
	size_t old_size;
	char* old = read_file(path, &old_size, true);
	if (old && old_size == content->len && memcmp(old, content->data, old_size) == 0)
	{
		free(old);
		return;
	}
	free(old);

	make_parent_directory(path);
	char* tmp = xstrdup_printf("%s.tmp.%ld", path, (long) getpid());
	FILE* f = fopen(tmp, "wb");
	if (!f)
	{
		fprintf(stderr, "%s: cannot create %s: %s\n", progname, tmp, strerror(errno));
		exit(EXIT_FAILURE);
	}
	if (fwrite(content->data, 1, content->len, f) != content->len || fclose(f) != 0)
	{
		fprintf(stderr, "%s: cannot write %s\n", progname, tmp);
		unlink(tmp);
		exit(EXIT_FAILURE);
	}
	if (rename(tmp, path) != 0)
	{
		fprintf(stderr, "%s: cannot rename %s to %s: %s\n", progname, tmp, path, strerror(errno));
		unlink(tmp);
		exit(EXIT_FAILURE);
	}
	free(tmp);
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "Usage: %s <output> <mach-o file> [<interface file of a linked library>...]\n", progname);
		return EXIT_FAILURE;
	}
	const char* output = argv[1];
	input_path = argv[2];

	size_t size;
	char* data = read_file(input_path, &size, false);
	struct text out = { 0 };
	struct strings reexports = { 0 };
	text_append(&out, "macho-interface 1\n", 18);
	describe((const uint8_t*) data, size, &out, &reexports);
	free(data);

	// what the dylib re-exports, from the interface files of the libraries it is linked with
	int ncandidates = argc - 3;
	char** candidates = calloc(ncandidates ? ncandidates : 1, sizeof(char*));
	bool* folded = calloc(ncandidates ? ncandidates : 1, sizeof(bool));
	if (!candidates || !folded)
		fail("out of memory");
	for (int i = 0; i < ncandidates; i++)
	{
		size_t len;
		candidates[i] = read_file(argv[3 + i], &len, false);
	}
	for (size_t r = 0; r < reexports.count; r++)
	{
		const char* name = reexports.items[r];
		int match = -1;
		for (int i = 0; i < ncandidates && match < 0; i++)
			if (interface_has_id(candidates[i], name))
				match = i;
		if (match < 0)
		{
			text_printf(&out, "reexport-unresolved\t%s\n", name);
			continue;
		}
		// a library that is re-exported more than once (by several slices) is folded in once
		if (folded[match])
			continue;
		folded[match] = true;
		text_printf(&out, "fold\t%s\n", name);
		// each folded line is marked, so that its "id" lines are not taken for this dylib's
		const char* line = candidates[match];
		while (*line)
		{
			const char* eol = strchr(line, '\n');
			size_t n = eol ? (size_t) (eol - line) : strlen(line);
			text_append(&out, "|", 1);
			text_append(&out, line, n);
			text_append(&out, "\n", 1);
			if (!eol)
				break;
			line = eol + 1;
		}
	}

	write_if_different(output, &out);
	return EXIT_SUCCESS;
}
