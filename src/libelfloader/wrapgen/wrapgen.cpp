
#include <algorithm>
#include <string>
#include <iostream>
#include <map>
#include <set>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <elf.h>
#include <errno.h>
#include <dlfcn.h>
#include <sys/mman.h>
#include <sstream>
#include <stdexcept>
#include <fstream>
#include <link.h>

#ifndef PATH_MAX
#	define PATH_MAX	4096
#endif

// This is a generator of assembly code for Mach-O
// libraries wrapping ELF libraries.

// TODO: use wrapgen32 to generate 32-bit wrappers.

void parse_elf(const char* elf, std::string& soname_out, std::set<std::string>& functions_out, std::set<std::string>& vars_out);
void generate_wrapper(std::ofstream& output, const char* soname, const std::set<std::string>& symbols, const std::set<std::string>& vars, const std::string& availabilitySymbol);
void generate_var_wrappers(std::ofstream& output, std::ofstream& outputHeader, const std::set<std::string>& vars);
Elf64_Off vaddr_to_offset(const Elf64_Ehdr* ehdr, Elf64_Addr vaddr);

// The GL functions whose stack arguments the generated arm64 code repacks (see generate_wrapper)
static const std::set<std::string> packed_gl_uploads = {
	"glTexSubImage3D", "glTexSubImage3DEXT", "glCompressedTexSubImage3D", "glCompressedTexSubImage3DARB"
};

// How a function uses the FILE it takes
enum file_use
{
	FILE_CALL,       // until it returns
	FILE_KEEP,       // until its library is done with what the other argument stands for
	FILE_DESCRIPTOR, // its descriptor, to map the file
	FILE_KEPT,       // it returns what such a function kept, which may be a FILE
	FILE_OPEN        // it opens a file by a name and a mode and returns the FILE
};

struct file_function
{
	int arguments;     // none of them is a floating-point value or wider than a pointer
	int file_argument; // 1-based, 0 if it takes none
	file_use use;
};

// The functions of the wrapped libraries that take or return a C library FILE, by their public prototypes. The guest's
// FILE is another struct than the host's, so these get a wrapper that passes a host FILE in its place (guest_file.h).
static const std::map<std::string, file_function> file_functions = {
	// libtiff
	{ "TIFFPrintDirectory", { 3, 2, FILE_CALL } },
	// libjpeg
	{ "jpeg_stdio_dest", { 2, 2, FILE_KEEP } },
	{ "jpeg_stdio_src", { 2, 2, FILE_KEEP } },
	// libpng; png_get_io_ptr returns what png_init_io was given
	{ "png_get_io_ptr", { 1, 0, FILE_KEPT } },
	{ "png_image_begin_read_from_stdio", { 2, 2, FILE_KEEP } },
	{ "png_image_write_to_stdio", { 6, 2, FILE_CALL } },
	{ "png_init_io", { 2, 2, FILE_KEEP } },
	// libXcursor
	{ "XcursorFileLoad", { 3, 1, FILE_CALL } },
	{ "XcursorFileLoadAllImages", { 1, 1, FILE_CALL } },
	{ "XcursorFileLoadImage", { 2, 1, FILE_CALL } },
	{ "XcursorFileLoadImages", { 2, 1, FILE_CALL } },
	{ "XcursorFileSave", { 3, 1, FILE_CALL } },
	{ "XcursorFileSaveImages", { 2, 1, FILE_CALL } },
	// libxkbfile; an XkbFileAddOnFunc passed to the XkbWriteXKB functions still gets the host FILE
	{ "XkbRF_LoadDescriptions", { 2, 1, FILE_CALL } },
	{ "XkbRF_LoadRules", { 2, 1, FILE_CALL } },
	{ "XkbWriteCFile", { 3, 1, FILE_CALL } },
	{ "XkbWriteXKBCompatMap", { 6, 1, FILE_CALL } },
	{ "XkbWriteXKBFile", { 5, 1, FILE_CALL } },
	{ "XkbWriteXKBGeometry", { 6, 1, FILE_CALL } },
	{ "XkbWriteXKBKeyTypes", { 6, 1, FILE_CALL } },
	{ "XkbWriteXKBKeycodes", { 6, 1, FILE_CALL } },
	{ "XkbWriteXKBKeymap", { 6, 1, FILE_CALL } },
	{ "XkbWriteXKBKeymapForNames", { 6, 1, FILE_CALL } },
	{ "XkbWriteXKBLayout", { 6, 1, FILE_CALL } },
	{ "XkbWriteXKBSemantics", { 6, 1, FILE_CALL } },
	{ "XkbWriteXKBSymbols", { 6, 1, FILE_CALL } },
	{ "XkbWriteXKMFile", { 2, 1, FILE_CALL } },
	{ "XkmProbe", { 1, 1, FILE_CALL } },
	{ "XkmReadFile", { 4, 1, FILE_CALL } },
	{ "XkmReadFileSection", { 4, 1, FILE_CALL } },
	{ "XkmReadFileSectionName", { 2, 1, FILE_CALL } },
	{ "XkmReadTOC", { 4, 1, FILE_CALL } },
	// libxkbcommon
	{ "xkb_compose_table_new_from_file", { 5, 2, FILE_DESCRIPTOR } },
	{ "xkb_keymap_new_from_file", { 4, 2, FILE_DESCRIPTOR } },
	// FFmpeg
	{ "av_fopen_utf8", { 2, 0, FILE_OPEN } },
	{ "av_hex_dump", { 3, 1, FILE_CALL } },
	{ "av_pkt_dump2", { 4, 1, FILE_CALL } },
	// PipeWire
	{ "pw_properties_serialize_dict", { 3, 1, FILE_CALL } },
};

// The wrapper of one of file_functions. Integers and pointers all travel as longs, which every calling convention the
// wrappers are built for passes like the narrower types; what the upper half of a narrower result holds is the
// caller's to ignore.
static void generate_file_function(std::ofstream& output, const std::string& sym, const file_function& function)
{
	std::string parameters, types, arguments;
	for (int i = 1; i <= function.arguments; i++)
	{
		const std::string separator = i > 1 ? ", " : "", name = "a" + std::to_string(i);
		parameters += separator + "long " + name;
		types += separator + "long";
		arguments += separator + (i == function.file_argument ? "(long)host_file" : name);
	}
	output << "long " << sym << "(" << parameters << ") {\n";
	if (function.use == FILE_OPEN)
	{
		output << "\treturn (long)fopen((const char*)a1, (const char*)a2);\n"
			"}\n\n";
		return;
	}
	output << "\tstatic void* function;\n"
		"\tvoid* address = __atomic_load_n(&function, __ATOMIC_ACQUIRE);\n"
		"\tif (!address) {\n"
		"\t\topen_library();\n"
		"\t\taddress = _elfcalls->dlsym_fatal(__atomic_load_n(&lib_handle, __ATOMIC_ACQUIRE), \"" << sym << "\");\n"
		"\t\t__atomic_store_n(&function, address, __ATOMIC_RELEASE);\n"
		"\t}\n";
	const std::string call = "((long (*)(" + types + "))ELFCALLS_SIGN(address))(" + arguments + ")";
	if (function.use == FILE_KEPT)
	{
		output << "\treturn (long)guest_file_kept((void*)" << call << ");\n"
			"}\n\n";
		return;
	}
	const std::string file = "a" + std::to_string(function.file_argument);
	output << "\tvoid* host_file = " << (function.use == FILE_KEEP ? "guest_file_for_keeping" :
			function.use == FILE_DESCRIPTOR ? "guest_file_for_descriptor" : "guest_file_for_call") << "((FILE*)" << file << ");\n"
		"\tif (" << file << " && !host_file)\n"
		"\t\treturn 0;\n"
		"\tlong result = " << call << ";\n";
	if (function.use != FILE_KEEP)
		output << "\tguest_file_done(host_file);\n";
	output << "\treturn result;\n"
		"}\n\n";
}

int main(int argc, const char** argv)
{
	std::string elfLibrary;
	std::set<std::string> functions, vars;
	std::string soname;
	std::ofstream output;

	if (argc != 4 && argc != 5)
	{
		std::cerr << "Usage: " << argv[0] << " <library-name> <output-file> <var-access-header> [<availability-function>]\n";
		return 1;
	}

	elfLibrary = argv[1];
	output.open(argv[2]);

	try
	{
		if (!output.is_open())
			throw std::runtime_error("Cannot open output file");

		if (access(elfLibrary.c_str(), R_OK) == -1)
		{
			// Try loading the library and then ask the loader where it found the library.
			// It is simpler than parsing /etc/ld.so.conf.

			void* handle = dlopen(elfLibrary.c_str(), RTLD_LAZY | RTLD_LOCAL);
			struct link_map* lm = NULL;

			if (!handle)
			{
				std::stringstream ss;
				ss << "Cannot load " << elfLibrary << ": " << dlerror();
				throw std::runtime_error(ss.str());
			}

			if (dlinfo(handle, RTLD_DI_LINKMAP, &lm) == 0)
			{
				elfLibrary = lm->l_name;
			}
			else
			{
				std::stringstream ss;
				std::cerr << "Cannot locate " << elfLibrary << ": " << dlerror();
				throw std::runtime_error(ss.str());
			}

			dlclose(handle);
		}

		parse_elf(elfLibrary.c_str(), soname, functions, vars);
		generate_wrapper(output, soname.c_str(), functions, vars, argc == 5 ? argv[4] : "");

		if (!vars.empty())
		{
			std::ofstream outputHeader(argv[3]);
			if (!outputHeader.is_open())
				throw std::runtime_error("Cannot open output macro header file");

			generate_var_wrappers(output, outputHeader, vars);
		}
	}
	catch (const std::exception& e)
	{
		std::cerr << e.what() << std::endl;
		return 1;
	}

	return 0;
}

void parse_elf(const char* elf, std::string& soname, std::set<std::string>& symbols, std::set<std::string>& vars)
{
	int fd;
	const Elf64_Ehdr* ehdr;
	const char* strings = NULL;
	uint64_t length;

	fd = open(elf, O_RDONLY);
	if (fd < 0)
	{
		std::stringstream ss;
		ss << "Error opening " << elf << ": " << strerror(errno);
		throw std::runtime_error(ss.str());
	}

	length = lseek(fd, 0, SEEK_END);

	ehdr = (Elf64_Ehdr*) mmap(NULL, length, PROT_READ, MAP_SHARED, fd, 0);
	if (ehdr == MAP_FAILED)
	{
		std::stringstream ss;
		ss << "Cannot mmap ELF file: " << strerror(errno);
		throw std::runtime_error(ss.str());
	}

	close(fd);

	if (memcmp(ehdr->e_ident, ELFMAG, SELFMAG) != 0 || ehdr->e_ident[EI_CLASS] != ELFCLASS64)
	{
		std::stringstream ss;
		ss << elf << " is not a 64-bit ELF";
		throw std::runtime_error(ss.str());
	}

	if (ehdr->e_type != ET_DYN)
	{
		std::stringstream ss;
		ss << elf << " is not a dynamic library ELF";
		throw std::runtime_error(ss.str());
	}

	if (ehdr->e_machine != EM_X86_64 && ehdr->e_machine != EM_AARCH64)
	{
		std::stringstream ss;
		ss << elf << " is not a supported 64-bit ELF (expected x86-64 or aarch64)";
		throw std::runtime_error(ss.str());
	}

	// Now read program headers, find a PT_DYNAMIC segment type
	for (int i = 0; i < ehdr->e_phnum; i++)
	{
		const Elf64_Phdr* phdr;

		phdr = (const Elf64_Phdr*) (((char*) ehdr) + ehdr->e_phoff + (i * ehdr->e_phentsize));

		if (phdr->p_type == PT_DYNAMIC)
		{
			Elf64_Xword off_strtab, off_soname;

			off_strtab = off_soname = 0;

			for (int j = 0; j < phdr->p_filesz; j += sizeof(Elf64_Dyn))
			{
				const Elf64_Dyn* dyn;

				dyn = (const Elf64_Dyn*) (((char*) ehdr) + phdr->p_offset + j);
				
				switch (dyn->d_tag)
				{
					case DT_STRTAB:
						off_strtab = vaddr_to_offset(ehdr, dyn->d_un.d_val);
						break;
					case DT_SONAME:
						off_soname = vaddr_to_offset(ehdr, dyn->d_un.d_val);
						break;
					case DT_NULL:
						goto end_dyn;
				}
			}
end_dyn:

			if (off_strtab != 0)
			{
				strings = (const char*) ((char*) ehdr) + off_strtab;

				if (off_soname != 0)
				{
					// Read DT_SONAME value from the string table
					soname = strings + off_soname;
				}
			}

			break;
		}
	}

	if (strings != NULL)
	{
		// Load symbol list
		const Elf64_Shdr* shdr;

		for (int i = 0; i < ehdr->e_shnum; i++)
		{
			shdr = (const Elf64_Shdr*) (((char*) ehdr) + ehdr->e_shoff + (i * ehdr->e_shentsize));
			if (shdr->sh_type == SHT_DYNSYM)
			{
				for (int j = 0; j < shdr->sh_size; j += sizeof(Elf64_Sym))
				{
					const Elf64_Sym* sym;

					sym = (const Elf64_Sym*) (((char*) ehdr) + shdr->sh_offset + j);

					if (ELF64_ST_TYPE(sym->st_info) != STT_OBJECT && ELF64_ST_TYPE(sym->st_info) != STT_FUNC)
						continue;
					if (ELF64_ST_BIND(sym->st_info) != STB_GLOBAL)
						continue;
					if (sym->st_shndx == SHN_UNDEF || sym->st_value == 0)
						continue;
					if (ELF64_ST_VISIBILITY(sym->st_other) != STV_DEFAULT)
						continue;

					if (ELF64_ST_TYPE(sym->st_info) == STT_FUNC)
						symbols.insert(strings + sym->st_name);
					else
						vars.insert(strings + sym->st_name);
				}

				break;
			}
		}
	}

	if (soname.empty())
	{
		std::cerr << "WARNING: No DT_SONAME in " << elf << ".\n";

		const char* slash = strrchr(elf, '/');
		if (slash != NULL)
			soname = slash + 1;
		else
			soname = elf;
	}
	if (symbols.empty())
	{
		std::stringstream ss;
		ss << "No symbols found in " << elf;
		throw std::runtime_error(ss.str());
	}

	munmap((void*) ehdr, length);
}

// With a non-empty availabilitySymbol the library is optional: a missing ELF library
// does not abort the process when the wrapper is loaded. The wrapper then exports
// "int <availabilitySymbol>(void)", which tells whether the library is usable. ARM64 loaders can bridge
// individual symbols, which an optional wrapper also exposes through <availabilitySymbol>_for.
// Calling any wrapped function while the library is missing still fails fatally, so a
// client has to check the availability function first.
void generate_wrapper(std::ofstream& output, const char* soname, const std::set<std::string>& symbols, const std::set<std::string>& vars, const std::string& availabilitySymbol)
{
	output << "#include <elfcalls.h>\n"
		"extern struct elf_calls* _elfcalls;\n\n"
		"extern const char __elfname[];\n\n";

	// The functions below are symbol resolvers: the first call to each one goes
	// through ld64's resolver helper, which calls the resolver and then jumps to
	// the function it returned with the caller's arguments still in place.
	// On x86-64 the helper only saves the integer argument registers, while
	// looking the symbol up in the ELF library can clobber the XMM registers
	// carrying floating-point and vector arguments. preserve_all makes the
	// resolver itself save them.
	output << "#ifdef __x86_64__\n"
		"#define WRAPGEN_RESOLVER __attribute__((preserve_all))\n"
		"#else\n"
		"#define WRAPGEN_RESOLVER\n"
		"#endif\n\n";

	// State: 0 = uninitialized, 1 = opening in progress, 2 = resolved (lib_handle valid or unavailable).
	output << "static void* lib_handle;\n"
		"static int lib_state;\n"
		"extern int sched_yield(void);\n\n"
		"static void* acquire_library(int fatal) {\n"
		"\tif (__builtin_expect(__atomic_load_n(&lib_state, __ATOMIC_ACQUIRE) == 2, 1)) {\n"
		"\t\tvoid* h = __atomic_load_n(&lib_handle, __ATOMIC_ACQUIRE);\n"
		"\t\tif (h || !fatal)\n"
		"\t\t\treturn h;\n"
		"\t}\n"
		"\tif (!fatal && (!_elfcalls || !_elfcalls->dlopen))\n"
		"\t\treturn 0;\n"
		"\tfor (;;) {\n"
		"\t\tint expected = 0;\n"
		"\t\tif (__atomic_compare_exchange_n(&lib_state, &expected, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {\n"
		"\t\t\tvoid* h = fatal ? _elfcalls->dlopen_fatal(__elfname) : _elfcalls->dlopen(__elfname);\n"
		"\t\t\t__atomic_store_n(&lib_handle, h, __ATOMIC_RELEASE);\n"
		"\t\t\t__atomic_store_n(&lib_state, 2, __ATOMIC_RELEASE);\n"
		"\t\t\treturn h;\n"
		"\t\t}\n"
		"\t\tif (expected == 1) {\n"
		"\t\t\tsched_yield();\n"
		"\t\t\tcontinue;\n"
		"\t\t}\n"
		"\t\tvoid* h = __atomic_load_n(&lib_handle, __ATOMIC_ACQUIRE);\n"
		"\t\tif (h || !fatal)\n"
		"\t\t\treturn h;\n"
		"\t\t// An optional availability check recorded a missing library, yet a wrapped symbol was called.\n"
		"\t\tint done = 2;\n"
		"\t\tif (__atomic_compare_exchange_n(&lib_state, &done, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {\n"
		"\t\t\tvoid* rh = _elfcalls->dlopen_fatal(__elfname);\n"
		"\t\t\t__atomic_store_n(&lib_handle, rh, __ATOMIC_RELEASE);\n"
		"\t\t\t__atomic_store_n(&lib_state, 2, __ATOMIC_RELEASE);\n"
		"\t\t\treturn rh;\n"
		"\t\t}\n"
		"\t\tsched_yield();\n"
		"\t}\n"
		"}\n\n"
		"static void open_library(void) {\n"
		"\tacquire_library(1);\n"
		"}\n\n";
	// A mandatory or optional host library is opened lazily when first needed (not in a constructor),
	// so linking an unused wrapper pays no ELF dlopen() cost during process startup.

	if (!availabilitySymbol.empty())
	{
		// Open optional libraries lazily and thread-safely on the first availability check.
		// Do not transition lib_state until _elfcalls and _elfcalls->dlopen are available.
		output << "__attribute__((visibility(\"default\"))) int " << availabilitySymbol <<
			"_for(const char* const* names, size_t count) {\n"
			"\tvoid* h = acquire_library(0);\n"
			"\tif (!h || !_elfcalls || !_elfcalls->dlsym)\n"
			"\t\treturn 0;\n"
			"\tfor (size_t i = 0; i < count; ++i)\n"
			"\t\tif (!_elfcalls->dlsym(h, names[i]))\n"
			"\t\t\treturn 0;\n"
			"\treturn 1;\n"
			"}\n\n"
			"__attribute__((visibility(\"default\"))) int " << availabilitySymbol << "(void) {\n"
			"#ifdef __arm64__\n"
			"\tstatic const char* const symbols[] = {\n";
		for (const std::string& name : symbols)
			output << "\t\t\"" << name << "\",\n";
		for (const std::string& name : vars)
			output << "\t\t\"" << name << "\",\n";
		output << "\t};\n"
			"\treturn " << availabilitySymbol << "_for(symbols, sizeof(symbols) / sizeof(*symbols));\n"
			"#else\n"
			"\treturn acquire_library(0) != 0;\n"
			"#endif\n"
			"}\n\n";
	}

	// The host library is deliberately not released when the wrapper goes away.
	// The wrapper's terminator runs when the process exits, and releasing the
	// library then unmaps it while native threads (display link, driver worker
	// threads) are still running or exiting: their thread-specific-data
	// destructors, registered by libraries such as libGLdispatch, then run
	// against freed or unmapped code and data. On macOS the process just ends.
	// A host library stays mapped until the process ends.

	// dyld runs symbol resolvers while binding, and for non-lazy binds (chained fixups, bind_at_load)
	// that happens before libSystem's initializer sets _elfcalls. Such resolvers return a trampoline
	// that looks the symbol up on its first call.
	output << "#if defined(__arm64__)\n"
		"struct lazy_symbol { void* address; const char* name; };\n\n"
		"__attribute__((visibility(\"hidden\"), used))\n"
		"void* __elf_lazy_resolve(struct lazy_symbol* symbol) {\n"
		"\tvoid* addr = __atomic_load_n(&symbol->address, __ATOMIC_ACQUIRE);\n"
		"\tif (!addr) {\n"
		"\t\topen_library();\n"
		"\t\taddr = _elfcalls->dlsym_fatal(__atomic_load_n(&lib_handle, __ATOMIC_ACQUIRE), symbol->name);\n"
		"\t\t__atomic_store_n(&symbol->address, addr, __ATOMIC_RELEASE);\n"
		"\t}\n"
		"\treturn addr;\n"
		"}\n\n"
		"__asm__(\".text\\n.p2align 2\\n.private_extern ___elf_lazy_common\\n"
		"___elf_lazy_common:\\n"
		"\\tldr x17, [x16]\\n"
		"\\tcbz x17, 1f\\n"
		"\\tbr x17\\n"
		"1:\\tstp x29, x30, [sp, #-16]!\\n"
		"\\tmov x29, sp\\n"
		"\\tsub sp, sp, #208\\n"
		"\\tstp x0, x1, [sp]\\n\\tstp x2, x3, [sp, #16]\\n\\tstp x4, x5, [sp, #32]\\n\\tstp x6, x7, [sp, #48]\\n"
		"\\tstp x8, xzr, [sp, #64]\\n"
		"\\tstp q0, q1, [sp, #80]\\n\\tstp q2, q3, [sp, #112]\\n\\tstp q4, q5, [sp, #144]\\n\\tstp q6, q7, [sp, #176]\\n"
		"\\tmov x0, x16\\n"
		"\\tbl ___elf_lazy_resolve\\n"
		"\\tmov x17, x0\\n"
		"\\tldp x0, x1, [sp]\\n\\tldp x2, x3, [sp, #16]\\n\\tldp x4, x5, [sp, #32]\\n\\tldp x6, x7, [sp, #48]\\n"
		"\\tldr x8, [sp, #64]\\n"
		"\\tldp q0, q1, [sp, #80]\\n\\tldp q2, q3, [sp, #112]\\n\\tldp q4, q5, [sp, #144]\\n\\tldp q6, q7, [sp, #176]\\n"
		"\\tmov sp, x29\\n"
		"\\tldp x29, x30, [sp], #16\\n"
		"\\tbr x17\\n\");\n"
		"#endif\n\n";

	// ld64 has no symbol resolvers for PowerPC. A wrapped function there is a trampoline of its own: the first
	// call looks the host symbol up (the registers that carry arguments are kept across the lookup) and every call
	// jumps to the host function with the caller's arguments in place. The symbol's lazy_symbol is in r11.
	output << "#if defined(__ppc__)\n"
		"struct lazy_symbol { void* address; const char* name; };\n\n"
		"__attribute__((visibility(\"hidden\"), used))\n"
		"void* __elf_lazy_resolve(struct lazy_symbol* symbol) {\n"
		"\tvoid* addr = __atomic_load_n(&symbol->address, __ATOMIC_ACQUIRE);\n"
		"\tif (!addr) {\n"
		"\t\topen_library();\n"
		"\t\taddr = _elfcalls->dlsym_fatal(__atomic_load_n(&lib_handle, __ATOMIC_ACQUIRE), symbol->name);\n"
		"\t\t__atomic_store_n(&symbol->address, addr, __ATOMIC_RELEASE);\n"
		"\t}\n"
		"\treturn addr;\n"
		"}\n\n"
		"__asm__(\".text\\n.align 2\\n.private_extern ___elf_lazy_common\\n"
		"___elf_lazy_common:\\n"
		"\\tlwz r12, 0(r11)\\n"
		"\\tcmpwi r12, 0\\n"
		"\\tbeq Lelf_lazy_resolve\\n"
		"\\tmtctr r12\\n"
		"\\tbctr\\n"
		"Lelf_lazy_resolve:\\n"
		"\\tmflr r0\\n"
		"\\tstw r0, 8(r1)\\n"
		"\\tstwu r1, -192(r1)\\n";
	for (int i = 3; i <= 10; i++)
		output << "\\tstw r" << i << ", " << 56 + (i - 3) * 4 << "(r1)\\n";
	for (int i = 1; i <= 13; i++)
		output << "\\tstfd f" << i << ", " << 88 + (i - 1) * 8 << "(r1)\\n";
	output << "\\tmr r3, r11\\n"
		"\\tbl ___elf_lazy_resolve\\n"
		"\\tmr r12, r3\\n";
	for (int i = 3; i <= 10; i++)
		output << "\\tlwz r" << i << ", " << 56 + (i - 3) * 4 << "(r1)\\n";
	for (int i = 1; i <= 13; i++)
		output << "\\tlfd f" << i << ", " << 88 + (i - 1) * 8 << "(r1)\\n";
	output << "\\taddi r1, r1, 192\\n"
		"\\tlwz r0, 8(r1)\\n"
		"\\tmtlr r0\\n"
		"\\tmtctr r12\\n"
		"\\tbctr\\n\");\n"
		"#endif\n\n";

	// Guest call sites bind directly to the host function through the resolver generated below, so a
	// variadic prototype means the guest passes its arguments in one layout while the host reads them in
	// another. That mismatch is not detectable here and crashes at run time: it killed every Darling app
	// at once through libdbus's dbus_message_append_args. A generated shim cannot fix it, because the
	// variadic tail has to be forwarded under a different ABI, which needs assembly per call site. So
	// flag these in the generated wrapper rather than emit one that fails mysteriously at run time.
	static const std::set<std::string> variadic_symbols = {
		// libdbus
		"dbus_message_append_args",
		"dbus_message_get_args",
		// libtiff
		"TIFFGetField",
		"TIFFSetField",
		"TIFFGetFieldDefaulted",
		"TIFFError",
		"TIFFErrorExt",
		"TIFFWarning",
	};

	if (std::any_of(symbols.begin(), symbols.end(), [](const std::string& s) { return packed_gl_uploads.count(s) != 0; }))
	{
		output << "#if defined(__arm64__)\n"
			"__attribute__((visibility(\"hidden\"), used)) bool __elf_bridged;\n"
			"__attribute__((constructor)) static void find_layout(void) {\n"
			"\t__elf_bridged = elfcalls_bridged();\n"
			"}\n"
			"#endif\n\n";
	}

	if (std::any_of(symbols.begin(), symbols.end(), [](const std::string& s) { return file_functions.count(s) != 0; }))
		output << "#include <guest_file.h>\n\n";

	for (const std::string& sym : symbols)
	{
		const auto file = file_functions.find(sym);
		if (file != file_functions.end())
		{
			generate_file_function(output, sym, file->second);
			continue;
		}
		// ABI adapters for every caller of these four GL entry points, not for
		// any particular application. Their prototypes (OpenGL/glext.h) have
		// eight register arguments followed by two 32-bit scalars and a
		// pointer, which go on the stack. The Darwin arm64 calling convention
		// packs stack arguments to their natural size (offsets 0, 4 and 8),
		// while AAPCS64 on Linux gives each its own 8-byte slot (0, 8 and 16).
		// wrapgen has no prototypes, so it cannot convert stack arguments in
		// general; the adapter below repacks them for these signatures only.
		// On an x86_64 host, mldr's bridge takes the Darwin layout itself. The
		// wrapper may be built on another kind of host than it runs on, so the
		// adapter tests ___elf_bridged at run time.
		bool packedGLUpload = packed_gl_uploads.count(sym) != 0;
		// wrapgen emits a wrapper for every exported symbol, whether or not any guest image imports
		// it, so refusing to generate one would break the build for a symbol nothing calls - TIFFError
		// is exactly that case today. The wrapper is only dangerous when it is actually called, so warn
		// in the generated translation unit instead: it still reaches the compiler log and any developer
		// who adds a call site, without failing an unrelated build.
		if (variadic_symbols.count(sym))
		{
			output << "#warning \"wrapgen: '" << sym << "' from " << soname
				<< " is variadic. A guest caller passes arguments in a different layout than the host"
				<< " expects and the call will crash. Call it through a hand-written shim that does not"
				<< " forward the variadic tail, or avoid it.\"\n";
		}
		output << "#if defined(__arm64__)\n"
			"__attribute__((visibility(\"hidden\"), used))\n"
			"struct lazy_symbol __elf_lazy_symbol_" << sym << " = { 0, \"" << sym << "\" };\n"
			"extern void __elf_lazy_" << sym << "(void);\n"
			"__asm__(\".text\\n.p2align 2\\n.private_extern ___elf_lazy_" << sym << "\\n"
			"___elf_lazy_" << sym << ":\\n"
			"\\tadrp x16, ___elf_lazy_symbol_" << sym << "@PAGE\\n"
			"\\tadd x16, x16, ___elf_lazy_symbol_" << sym << "@PAGEOFF\\n"
			"\\tb ___elf_lazy_common\\n\");\n"
			"#endif\n";
		if (packedGLUpload)
		{
			output << "#if defined(__arm64__)\n"
				"extern void __elf_abi_" << sym << "(void);\n"
				"__asm__(\".text\\n.p2align 2\\n.private_extern ___elf_abi_" << sym << "\\n"
				"___elf_abi_" << sym << ":\\n"
				"\\tadrp x16, ___elf_bridged@PAGE\\n"
				"\\tldrb w16, [x16, ___elf_bridged@PAGEOFF]\\n"
				"\\tcbz w16, 1f\\n"
				"\\tb ___elf_lazy_" << sym << "\\n"
				"1:\\n"
				"\\tstp x29, x30, [sp, #-16]!\\n"
				"\\tmov x29, sp\\n"
				"\\tsub sp, sp, #32\\n"
				"\\tldr w9, [x29, #16]\\n"
				"\\tldr w10, [x29, #20]\\n"
				"\\tldr x11, [x29, #24]\\n"
				"\\tstr x9, [sp]\\n"
				"\\tstr x10, [sp, #8]\\n"
				"\\tstr x11, [sp, #16]\\n"
				"\\tbl ___elf_lazy_" << sym << "\\n"
				"\\tmov sp, x29\\n"
				"\\tldp x29, x30, [sp], #16\\n"
				"\\tret\\n\");\n"
				"#endif\n";
		}
		output << "#if defined(__ppc__)\n"
			"__attribute__((visibility(\"hidden\"), used))\n"
			"struct lazy_symbol __elf_lazy_symbol_" << sym << " = { 0, \"" << sym << "\" };\n"
			"__asm__(\".text\\n.align 2\\n.globl _" << sym << "\\n"
			"_" << sym << ":\\n"
			"\\tmflr r0\\n"
			"\\tbcl 20, 31, L" << sym << "$pb\\n"
			"L" << sym << "$pb:\\n"
			"\\tmflr r11\\n"
			"\\tmtlr r0\\n"
			"\\taddis r11, r11, ha16(___elf_lazy_symbol_" << sym << "-L" << sym << "$pb)\\n"
			"\\taddi r11, r11, lo16(___elf_lazy_symbol_" << sym << "-L" << sym << "$pb)\\n"
			"\\tb ___elf_lazy_common\\n\");\n"
			"#else\n";
		output << "WRAPGEN_RESOLVER void* " << sym << "() {\n"
			"\t__asm__(\".symbol_resolver _" << sym << "\");\n"
			"#if defined(__arm64__)\n";
		if (packedGLUpload)
			output << "\treturn __elf_abi_" << sym << ";\n";
		else
			// Always the trampoline, so that binding never opens the host library.
			output << "\treturn __elf_lazy_" << sym << ";\n";
		output <<
			"#endif\n"
			"#if !defined(__arm64__)\n"
			"\topen_library();\n"
			"\treturn _elfcalls->dlsym_fatal(__atomic_load_n(&lib_handle, __ATOMIC_ACQUIRE), \"" << sym << "\");\n"
			"#endif\n"
			"}\n"
			"#endif\n\n";
	}
	// The run-time loader uses the private symbol; package tooling also
	// uses the section to distinguish an optional dependency.
	output << "asm(\".section __TEXT," << (availabilitySymbol.empty() ? "__elfname" : "__elfoptional") << "\\n"
		".private_extern ___elfname\\n"
		"___elfname: .asciz \\\"" << soname << "\\\"\");\n";
}

void generate_var_wrappers(std::ofstream& output, std::ofstream& outputHeader, const std::set<std::string>& vars)
{
	outputHeader << "#pragma once\n\n";
	outputHeader << "#ifdef __cplusplus\n"
		"extern \"C\" {\n"
		"#endif\n\n";

	for (const std::string& sym : vars)
	{
		output << "void* __elf_get_" << sym << "(void) {\n"
			"\topen_library();\n"
			"\treturn _elfcalls->dlsym_fatal(__atomic_load_n(&lib_handle, __ATOMIC_ACQUIRE), \"" << sym << "\");\n"
			"}\n\n";
		
		outputHeader << "extern __typeof(" << sym << ")* __elf_get_" << sym << "(void);\n"
			"#define " << sym << " (*__elf_get_" << sym << "())\n\n";
	}

	outputHeader << "\n\n#ifdef __cplusplus\n"
		"}\n"
		"#endif\n\n";
}

Elf64_Off vaddr_to_offset(const Elf64_Ehdr* ehdr, Elf64_Xword vaddr)
{
	for (int i = 0; i < ehdr->e_phnum; i++)
	{
		const Elf64_Phdr* phdr;
		Elf64_Addr vstart, vend;

		phdr = (const Elf64_Phdr*) (((char*) ehdr) + ehdr->e_phoff + (i * ehdr->e_phentsize));
		vstart = phdr->p_vaddr;
		vend = phdr->p_vaddr + phdr->p_memsz;
		if (vstart <= vaddr && vaddr < vend) {
			return phdr->p_offset + vaddr - vstart;
		}
	}

	return 0;
}
