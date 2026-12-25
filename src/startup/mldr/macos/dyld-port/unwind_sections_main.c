/* SPDX-License-Identifier: GPL-3.0-only */
/* Verifies _dyld_find_unwind_sections for main, a dlopen'd dylib, and address 0. */
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <mach-o/dyld_priv.h>
#include <stdio.h>

int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	struct dyld_unwind_sections info = { 0 };
	bool ok_main = _dyld_find_unwind_sections((void *)&main, &info);
	bool main_mh = ok_main && info.mh == _dyld_get_image_header(0);
	bool main_sec = ok_main && ((info.dwarf_section && info.dwarf_section_length > 0) || (info.compact_unwind_section && info.compact_unwind_section_length > 0));

	void *h = dlopen(argv[1], RTLD_NOW);
	if (!h) { printf("dlopen failed: %s\n", dlerror()); return 3; }
	void *sym = dlsym(h, "probe_fn");
	if (!sym) { printf("dlsym failed: %s\n", dlerror()); return 4; }
	Dl_info di = { 0 };
	int ok_da = dladdr(sym, &di);
	struct dyld_unwind_sections dinfo = { 0 };
	bool ok_lib = _dyld_find_unwind_sections(sym, &dinfo);
	bool lib_mh = ok_lib && ok_da && dinfo.mh == (const struct mach_header *)di.dli_fbase;
	bool lib_sec = ok_lib && ((dinfo.dwarf_section && dinfo.dwarf_section_length > 0) || (dinfo.compact_unwind_section && dinfo.compact_unwind_section_length > 0));
	dlclose(h);

	struct dyld_unwind_sections zinfo = { 0 };
	bool ok_zero = _dyld_find_unwind_sections(0, &zinfo);

	printf("main %d/%d/%d lib %d/%d/%d zero %d\n", ok_main, main_mh, main_sec, ok_lib, lib_mh, lib_sec, ok_zero);
	return (ok_main && main_mh && main_sec && ok_lib && lib_mh && lib_sec && !ok_zero) ? 0 : 1;
}
