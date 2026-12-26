// CFLAGS: -std=c11 -Wall -Wextra -Werror
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for MobileBluetooth.framework (Rung 6,
 * NOT macOS Bluetooth semantics). */

#include <dlfcn.h>
#include <errno.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "mobilebluetooth_syms.h"

#define DEFAULT_FW_PATH "/System/Library/PrivateFrameworks/MobileBluetooth.framework/Versions/A/MobileBluetooth"
#define EXPECTED_ID_SUFFIX "/MobileBluetooth.framework/Versions/A/MobileBluetooth"
#define EXPECTED_VER_1_0_0 0x00010000U
#define EXPECTED_EXTDEFSYM 295U

struct seg_state {
	int has_text;
	int has_linkedit;
	uint64_t text_vmaddr;
	uint64_t le_vmaddr;
	uint64_t le_fileoff;
	uint64_t le_filesize;
};

static int has_suffix(const char *s, const char *suffix)
{
	if (s == NULL || suffix == NULL) return 0;
	size_t slen = strlen(s), suflen = strlen(suffix);
	return slen >= suflen && strcmp(s + (slen - suflen), suffix) == 0;
}

static int dup2_eintr(int oldfd, int newfd)
{
	int rc;
	do { rc = dup2(oldfd, newfd); } while (rc < 0 && errno == EINTR);
	return rc;
}

static int capture_stderr_begin(int *saved_fd, int pfd[2])
{
	if (fflush(stderr) != 0) return -1;
	*saved_fd = dup(STDERR_FILENO);
	if (*saved_fd < 0 || pipe(pfd) != 0) {
		if (*saved_fd >= 0) { close(*saved_fd); *saved_fd = -1; }
		return -1;
	}
	if (dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		close(pfd[0]); close(pfd[1]); pfd[0] = pfd[1] = -1;
		close(*saved_fd); *saved_fd = -1;
		return -1;
	}
	close(pfd[1]); pfd[1] = -1;
	return 0;
}

static int capture_stderr_end(int saved_fd, int pfd[2], char *buf, size_t buf_sz)
{
	size_t used = 0;
	int rc = 0;
	(void)fflush(stderr);
	if (dup2_eintr(saved_fd, STDERR_FILENO) < 0) {
		int err = errno;
		close(saved_fd);
		close(pfd[0]); pfd[0] = -1;
		printf("FAIL capture_stderr_end: restore STDERR_FILENO errno=%d\n", err);
		(void)fflush(stdout);
		exit(1);
	}
	close(saved_fd);
	while (rc == 0 && used + 1 < buf_sz) {
		ssize_t n = read(pfd[0], buf + used, buf_sz - 1 - used);
		if (n < 0 && errno == EINTR) continue;
		if (n < 0) { rc = -1; break; }
		if (n == 0) break;
		used += (size_t)n;
	}
	buf[used] = '\0';
	close(pfd[0]); pfd[0] = -1;
	return rc;
}

static const char *checked_dylib_name(const struct load_command *lc, const char *label)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) {
		printf("FAIL %s: truncated dylib_command (%u)\n", label, lc->cmdsize);
		return NULL;
	}
	const struct dylib_command *dc = (const struct dylib_command *)lc;
	uint32_t off = dc->dylib.name.offset;
	if (off < sizeof(*dc) || off >= lc->cmdsize) {
		printf("FAIL %s: dylib name offset %u out of bounds (%u)\n", label, off, lc->cmdsize);
		return NULL;
	}
	const char *name = (const char *)lc + off;
	if (memchr(name, '\0', lc->cmdsize - off) == NULL) {
		printf("FAIL %s: dylib name not NUL-terminated\n", label);
		return NULL;
	}
	return name;
}

static int check_segment(const struct load_command *lc, int is64, struct seg_state *st)
{
	const char *segname;
	uint64_t vmaddr, fileoff, filesize;
	uint32_t nsects;
	size_t hdr_sz, sect_sz;
	if (is64) {
		const struct segment_command_64 *sc = (const struct segment_command_64 *)lc;
		hdr_sz = sizeof(*sc); sect_sz = sizeof(struct section_64);
		if (lc->cmdsize < hdr_sz) { printf("FAIL LC_SEGMENT_64: truncated\n"); return 1; }
		segname = sc->segname; vmaddr = sc->vmaddr; fileoff = sc->fileoff; filesize = sc->filesize; nsects = sc->nsects;
	} else {
		const struct segment_command *sc = (const struct segment_command *)lc;
		hdr_sz = sizeof(*sc); sect_sz = sizeof(struct section);
		if (lc->cmdsize < hdr_sz) { printf("FAIL LC_SEGMENT: truncated\n"); return 1; }
		segname = sc->segname; vmaddr = sc->vmaddr; fileoff = sc->fileoff; filesize = sc->filesize; nsects = sc->nsects;
	}
	if (nsects > (lc->cmdsize - hdr_sz) / sect_sz) { printf("FAIL segment: invalid nsects=%u\n", nsects); return 1; }
	if (strncmp(segname, "__TEXT", 16) == 0) { st->has_text = 1; st->text_vmaddr = vmaddr; }
	else if (strncmp(segname, "__LINKEDIT", 16) == 0) { st->has_linkedit = 1; st->le_vmaddr = vmaddr; st->le_fileoff = fileoff; st->le_filesize = filesize; }
	const uint8_t *sects = (const uint8_t *)lc + hdr_sz;
	for (uint32_t j = 0; j < nsects; j++) {
		const char *sectname = (const char *)(sects + (size_t)j * sect_sz);
		if (strncmp(sectname, "__objc_classlist", 16) == 0) {
			printf("FAIL Mach-O: unexpected __objc_classlist section\n");
			return 1;
		}
	}
	return 0;
}

static int check_objc_exports(const uint8_t *base, int is64, const struct seg_state *st,
			      uint32_t symoff, uint32_t nsyms, uint32_t stroff, uint32_t strsize,
			      uint32_t iextdefsym, uint32_t nextdefsym)
{
	if (!st->has_text || !st->has_linkedit || st->le_vmaddr < st->text_vmaddr) {
		printf("FAIL Mach-O: missing/invalid __TEXT or __LINKEDIT\n");
		return 1;
	}
	size_t nlist_sz = is64 ? sizeof(struct nlist_64) : sizeof(struct nlist);
	if (iextdefsym > nsyms || nextdefsym > nsyms - iextdefsym ||
	    (uint64_t)symoff < st->le_fileoff || (uint64_t)stroff < st->le_fileoff ||
	    (uint64_t)symoff - st->le_fileoff > st->le_filesize ||
	    (uint64_t)stroff - st->le_fileoff > st->le_filesize ||
	    (uint64_t)nsyms > (st->le_filesize - ((uint64_t)symoff - st->le_fileoff)) / nlist_sz ||
	    (uint64_t)strsize > st->le_filesize - ((uint64_t)stroff - st->le_fileoff)) {
		printf("FAIL Mach-O: symtab/strtab out of __LINKEDIT bounds\n");
		return 1;
	}
	const uint8_t *le_base = base + (uintptr_t)(st->le_vmaddr - st->text_vmaddr);
	const uint8_t *sym_base = le_base + (size_t)((uint64_t)symoff - st->le_fileoff);
	const char *strtab = (const char *)(le_base + (size_t)((uint64_t)stroff - st->le_fileoff));
	int f = 0;
	for (uint32_t i = 0; i < nextdefsym; i++) {
		uint32_t strx;
		if (is64) strx = ((const struct nlist_64 *)(sym_base + (size_t)(iextdefsym + i) * nlist_sz))->n_un.n_strx;
		else strx = ((const struct nlist *)(sym_base + (size_t)(iextdefsym + i) * nlist_sz))->n_un.n_strx;
		if (strx >= strsize || memchr(strtab + strx, '\0', strsize - strx) == NULL) {
			printf("FAIL Mach-O: symbol %u strx=%u out of bounds\n", i, strx);
			return f + 1;
		}
		const char *nm = strtab + strx;
		if (strncmp(nm, "_OBJC_CLASS_$_", 14) == 0 || strncmp(nm, "_OBJC_METACLASS_$_", 18) == 0) {
			printf("FAIL Mach-O: unexpected ObjC export %s\n", nm);
			f++;
		}
	}
	return f;
}

static int check_macho_headers(const void *fw_base)
{
	const uint8_t *base = (const uint8_t *)fw_base;
	uint32_t magic, ncmds, sizeofcmds, hdr_size;
	int is64, f = 0;
	uint32_t id_count = 0, load_count = 0, forbidden_count = 0, sig_count = 0;
	uint32_t dysym_count = 0, symtab_count = 0, nextdefsym = 0, iextdefsym = 0;
	uint32_t symoff = 0, nsyms = 0, stroff = 0, strsize = 0, off = 0;
	struct seg_state st = { 0 };

	memcpy(&magic, base, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
		is64 = 1; hdr_size = (uint32_t)sizeof(*mh);
		ncmds = mh->ncmds; sizeofcmds = mh->sizeofcmds;
	} else if (magic == MH_MAGIC) {
		const struct mach_header *mh = (const struct mach_header *)base;
		is64 = 0; hdr_size = (uint32_t)sizeof(*mh);
		ncmds = mh->ncmds; sizeofcmds = mh->sizeofcmds;
	} else {
		printf("FAIL Mach-O: unexpected magic 0x%x\n", magic);
		return 1;
	}

	for (uint32_t i = 0; i < ncmds; i++) {
		if (sizeofcmds - off < sizeof(struct load_command)) {
			printf("FAIL Mach-O: truncated load_command at off=%u\n", off);
			return f + 1;
		}
		const struct load_command *lc = (const struct load_command *)(base + hdr_size + off);
		if (lc->cmdsize < sizeof(*lc) || lc->cmdsize > sizeofcmds - off) {
			printf("FAIL Mach-O: invalid cmdsize=%u at off=%u (rem=%u)\n",
			       lc->cmdsize, off, sizeofcmds - off);
			return f + 1;
		}
		if (lc->cmd == LC_ID_DYLIB) {
			const char *name = checked_dylib_name(lc, "LC_ID_DYLIB");
			id_count++;
			if (name == NULL) {
				f++;
			} else {
				const struct dylib_command *dc = (const struct dylib_command *)lc;
				if (!has_suffix(name, EXPECTED_ID_SUFFIX) ||
				    dc->dylib.compatibility_version != EXPECTED_VER_1_0_0 ||
				    dc->dylib.current_version != EXPECTED_VER_1_0_0) {
					printf("FAIL LC_ID_DYLIB: name=%s compat=0x%x curr=0x%x\n",
					       name, dc->dylib.compatibility_version, dc->dylib.current_version);
					f++;
				}
			}
		} else if (lc->cmd == LC_LOAD_DYLIB) {
			const char *name = checked_dylib_name(lc, "LC_LOAD_DYLIB");
			load_count++;
			if (name == NULL || (strcmp(name, "libSystem.B.dylib") != 0 &&
			    !has_suffix(name, "/libSystem.B.dylib"))) {
				printf("FAIL LC_LOAD_DYLIB: unexpected dep %s\n", name != NULL ? name : "(invalid)");
				f++;
			}
		} else if (lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
			   lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			printf("FAIL Mach-O: forbidden dylib command 0x%x\n", lc->cmd);
			forbidden_count++;
		} else if (lc->cmd == LC_CODE_SIGNATURE) {
			if (lc->cmdsize < sizeof(struct linkedit_data_command)) { printf("FAIL LC_CODE_SIGNATURE: truncated\n"); f++; }
			sig_count++;
		} else if (lc->cmd == LC_DYSYMTAB) {
			const struct dysymtab_command *ds = (const struct dysymtab_command *)lc;
			dysym_count++;
			if (lc->cmdsize < sizeof(*ds)) { printf("FAIL LC_DYSYMTAB: truncated\n"); f++; }
			else { iextdefsym = ds->iextdefsym; nextdefsym = ds->nextdefsym; }
		} else if (lc->cmd == LC_SYMTAB) {
			const struct symtab_command *sm = (const struct symtab_command *)lc;
			symtab_count++;
			if (lc->cmdsize < sizeof(*sm)) { printf("FAIL LC_SYMTAB: truncated\n"); f++; }
			else { symoff = sm->symoff; nsyms = sm->nsyms; stroff = sm->stroff; strsize = sm->strsize; }
		} else if ((is64 && lc->cmd == LC_SEGMENT_64) || (!is64 && lc->cmd == LC_SEGMENT)) {
			f += check_segment(lc, is64, &st);
		}
		off += lc->cmdsize;
	}

	if (id_count != 1 || load_count != 1 || forbidden_count != 0 || sig_count < 1 ||
	    dysym_count != 1 || nextdefsym != EXPECTED_EXTDEFSYM || symtab_count != 1) {
		printf("FAIL Mach-O counts: id=%u load=%u forbid=%u sig=%u dysym=%u extdef=%u symtab=%u\n",
		       id_count, load_count, forbidden_count, sig_count, dysym_count, nextdefsym, symtab_count);
		return f + 1;
	}
	return f + check_objc_exports(base, is64, &st, symoff, nsyms, stroff, strsize, iextdefsym, nextdefsym);
}

static int same_image_and_name(const void *addr, const void *fw_base, const char *sym)
{
	Dl_info di;
	memset(&di, 0, sizeof(di));
	if (addr == NULL || dladdr(addr, &di) == 0 || di.dli_fbase != fw_base || di.dli_sname == NULL)
		return 0;
	return strcmp(di.dli_sname, sym) == 0;
}

static int check_stub_call(void *(*fn)(void), const char *sym)
{
	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[512], expected[256];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL stub %s: stderr capture setup\n", sym);
		return 1;
	}
	errno = EDOM;
	void *ret = fn();
	int err_after = errno;
	snprintf(expected, sizeof(expected), "Stub called: %s (MobileBluetooth)\n", sym);
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    ret != NULL || err_after != EDOM || strstr(buf, expected) == NULL) {
		printf("FAIL stub %s: writable stderr/errno(%d)/ret=%p\n", sym, err_after, ret);
		return 1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : DEFAULT_FW_PATH;
	void *(*fns[286])(void);
	Dl_info fw;
	int f = 0;

	(void)dlerror();
	void *h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (h == NULL) {
		const char *err = dlerror();
		printf("FAIL dlopen(%s): %s\n", path, err != NULL ? err : "unknown");
		return 1;
	}
	(void)dlerror();
	void *probe = dlsym(h, k_globals[0]);
	memset(&fw, 0, sizeof(fw));
	if (probe == NULL || dlerror() != NULL || dladdr(probe, &fw) == 0 ||
	    fw.dli_fname == NULL || fw.dli_fbase == NULL ||
	    !has_suffix(fw.dli_fname, "/MobileBluetooth")) {
		printf("FAIL dladdr(%s) path check (fname=%s)\n",
		       k_globals[0], fw.dli_fname != NULL ? fw.dli_fname : "(null)");
		(void)dlclose(h);
		return 1;
	}
	f += check_macho_headers(fw.dli_fbase);

	/* Never dereference placeholder globals. */
	for (size_t i = 0; i < 9; i++) {
		(void)dlerror();
		void *p = dlsym(h, k_globals[i]);
		if (p == NULL || dlerror() != NULL || !same_image_and_name(p, fw.dli_fbase, k_globals[i])) {
			printf("FAIL global %s lookup/dladdr\n", k_globals[i]);
			f++;
		}
	}
	for (size_t i = 0; i < 286; i++) {
		(void)dlerror();
		void *p = dlsym(h, k_stubs[i]);
		if (p == NULL || dlerror() != NULL || !same_image_and_name(p, fw.dli_fbase, k_stubs[i])) {
			printf("FAIL stub %s lookup/dladdr\n", k_stubs[i]);
			fns[i] = NULL;
			f++;
		} else {
			memcpy(&fns[i], &p, sizeof(fns[i]));
			f += check_stub_call(fns[i], k_stubs[i]);
		}
	}

	if (fflush(stderr) != 0) { printf("FAIL fflush before closed stderr\n"); (void)dlclose(h); return f + 1; }
	int saved_fd = dup(STDERR_FILENO);
	if (saved_fd < 0) { printf("FAIL dup(STDERR_FILENO)\n"); (void)dlclose(h); return f + 1; }
	close(STDERR_FILENO);
	for (size_t i = 0; i < 286; i++) {
		if (fns[i] == NULL) continue;
		errno = EINVAL;
		void *ret = fns[i]();
		int err_after = errno;
		clearerr(stderr);
		if (ret != NULL || err_after != EINVAL) {
			(void)dup2_eintr(saved_fd, STDERR_FILENO);
			close(saved_fd);
			printf("FAIL stub %s closed stderr errno=%d exp=%d ret=%p\n",
			       k_stubs[i], err_after, EINVAL, ret);
			(void)dlclose(h);
			return f + 1;
		}
	}
	clearerr(stderr);
	if (dup2_eintr(saved_fd, STDERR_FILENO) < 0) {
		close(saved_fd); printf("FAIL restore STDERR_FILENO\n"); (void)dlclose(h); return f + 1;
	}
	close(saved_fd);
	if (dlclose(h) != 0) {
		const char *err = dlerror();
		printf("FAIL dlclose: %s\n", err != NULL ? err : "unknown");
		f++;
	}
	if (f != 0) { printf("FAIL mobilebluetooth: %d failure(s)\n", f); return 1; }
	printf("PASS mobilebluetooth: 9 globals + 286 stubs ok (Rung 6, NOT macOS semantics)\n");
	return 0;
}
