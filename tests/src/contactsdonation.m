// CFLAGS: -Isrc/private-frameworks/ContactsDonation/include -framework Foundation -F/System/Library/PrivateFrameworks -framework ContactsDonation -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for ContactsDonation.framework (MRC). */

#if !defined(__LP64__)
#error "contactsdonation.m requires LP64"
#endif

#import <ContactsDonation/ContactsDonation.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "contactsdonation_syms.h"

#if __has_feature(objc_arc)
#error "contactsdonation.m must be compiled with MRC (-fno-objc-arc)"
#endif

#define CD_COMPAT_VERSION 0x00010000U /* 1.0.0 */
#define CD_CURRENT_VERSION 0x00000000U /* 0.0.0 */
#define CD_IMAGE_TAIL "/ContactsDonation.framework/Versions/A/ContactsDonation"

static int ends_with(const char *s, const char *suf)
{
	if (!s || !suf) return 0;
	size_t n = strlen(s), m = strlen(suf);
	return n >= m && strcmp(s + (n - m), suf) == 0;
}

static int dup2_eintr(int oldfd, int newfd)
{
	int rc;
	do { rc = dup2(oldfd, newfd); } while (rc < 0 && errno == EINTR);
	return rc;
}

static int find_str(const char *const *arr, size_t n, const char *s)
{
	for (size_t i = 0; i < n; i++)
		if (strcmp(arr[i], s) == 0) return (int)i;
	return -1;
}

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *file, size_t file_sz, const struct mach_header_64 *loaded,
	const uint8_t **out_base, size_t *out_sz)
{
	if (file_sz < sizeof(uint32_t)) { fprintf(stderr, "FAIL slice: file too small (%zu)\n", file_sz); return -1; }
	uint32_t magic;
	memcpy(&magic, file, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if (file_sz < sizeof(struct mach_header_64)) { fprintf(stderr, "FAIL slice: truncated MH_MAGIC_64\n"); return -1; }
		*out_base = file; *out_sz = file_sz; return 0;
	}
	if (magic != FAT_CIGAM || file_sz < sizeof(struct fat_header)) {
		fprintf(stderr, "FAIL slice: unsupported magic 0x%08x (sz=%zu)\n", magic, file_sz); return -1;
	}
	struct fat_header fh;
	memcpy(&fh, file, sizeof(fh));
	uint32_t nfat = OSSwapBigToHostInt32(fh.nfat_arch);
	if (nfat > (file_sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) {
		fprintf(stderr, "FAIL slice: nfat_arch=%u exceeds file_sz=%zu\n", nfat, file_sz); return -1;
	}
	for (uint32_t i = 0; i < nfat; i++) {
		struct fat_arch fa;
		memcpy(&fa, file + sizeof(struct fat_header) + (size_t)i * sizeof(struct fat_arch), sizeof(fa));
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa.cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa.cpusubtype);
		if (ct != loaded->cputype || (cs & ~CPU_SUBTYPE_MASK) != (loaded->cpusubtype & ~CPU_SUBTYPE_MASK))
			continue;
		size_t soff = (size_t)OSSwapBigToHostInt32(fa.offset), ssz = (size_t)OSSwapBigToHostInt32(fa.size);
		if (soff > file_sz || ssz > file_sz - soff || ssz < sizeof(struct mach_header_64)) {
			fprintf(stderr, "FAIL slice: bad bounds arch[%u] off=%zu sz=%zu\n", i, soff, ssz); return -1;
		}
		struct mach_header_64 smh;
		memcpy(&smh, file + soff, sizeof(smh));
		if (smh.magic != MH_MAGIC_64) { fprintf(stderr, "FAIL slice: arch[%u] magic=0x%08x\n", i, smh.magic); return -1; }
		*out_base = file + soff; *out_sz = ssz; return 0;
	}
	fprintf(stderr, "FAIL slice: no match for cputype=%d cpusubtype=%d\n", loaded->cputype, loaded->cpusubtype);
	return -1;
}

static int check_exports(const uint8_t *base, size_t ssz, const struct symtab_command *st, const struct dysymtab_command *dt)
{
	int f = 0;
	size_t exp_n = sizeof(kExpectedExports) / sizeof(kExpectedExports[0]);
	if (exp_n != CD_EXPECTED_EXPORTS) {
		fprintf(stderr, "FAIL exports: table=%zu != %u\n", exp_n, CD_EXPECTED_EXPORTS); return 1;
	}
	if ((size_t)st->symoff > ssz || (size_t)st->nsyms > (ssz - (size_t)st->symoff) / sizeof(struct nlist_64) ||
	    (size_t)st->stroff > ssz || (size_t)st->strsize > ssz - (size_t)st->stroff ||
	    dt->iextdefsym > st->nsyms || dt->nextdefsym > st->nsyms - dt->iextdefsym) {
		fprintf(stderr, "FAIL symtab: out-of-bounds tables\n"); return 1;
	}
	if (dt->nextdefsym != CD_EXPECTED_EXPORTS) {
		fprintf(stderr, "FAIL exports: nextdefsym=%u expected=%u\n", dt->nextdefsym, CD_EXPECTED_EXPORTS); f++;
	}
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st->symoff);
	const char *strs = (const char *)(base + st->stroff);
	unsigned char seen[CD_EXPECTED_EXPORTS] = { 0 };
	uint32_t end = dt->iextdefsym + dt->nextdefsym;
	for (uint32_t i = 0; i < st->nsyms; i++) {
		int in_ext = (i >= dt->iextdefsym && i < end);
		uint8_t masked = (uint8_t)(syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT));
		if (!in_ext) {
			if (masked == (N_SECT | N_EXT)) { fprintf(stderr, "FAIL exports: stray ext idx=%u\n", i); f++; }
			continue;
		}
		if (masked != (N_SECT | N_EXT)) {
			fprintf(stderr, "FAIL exports: idx=%u bad n_type=0x%02x\n", i, syms[i].n_type); f++; continue;
		}
		uint32_t strx = syms[i].n_un.n_strx;
		if (strx >= st->strsize || !memchr(strs + strx, '\0', st->strsize - strx)) {
			fprintf(stderr, "FAIL exports: idx=%u bad strx=%u\n", i, strx); f++; continue;
		}
		const char *nm = strs + strx;
		if (strncmp(nm, "_OBJC_IVAR_", 11) == 0 &&
		    find_str(kAllowedIvars, sizeof(kAllowedIvars) / sizeof(kAllowedIvars[0]), nm) < 0) {
			fprintf(stderr, "FAIL exports: unexpected ivar %s\n", nm); f++; continue;
		}
		int k = find_str(kExpectedExports, exp_n, nm);
		if (k < 0) { fprintf(stderr, "FAIL exports: extra %s\n", nm); f++; }
		else if (seen[k]) { fprintf(stderr, "FAIL exports: dup %s\n", nm); f++; }
		else seen[k] = 1;
	}
	for (size_t k = 0; k < exp_n; k++)
		if (!seen[k]) { fprintf(stderr, "FAIL exports: missing %s\n", kExpectedExports[k]); f++; }
	return f;
}

static int check_macho(const char *path, const struct mach_header_64 *loaded)
{
	int f = 0, fd = open(path, O_RDONLY);
	struct stat st;
	if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) {
		fprintf(stderr, "FAIL macho: open/fstat %s errno=%d\n", path, errno);
		if (fd >= 0) close(fd);
		return 1;
	}
	size_t file_sz = (size_t)st.st_size, got = 0;
	uint8_t *file = (uint8_t *)malloc(file_sz);
	if (!file) { close(fd); fprintf(stderr, "FAIL macho: malloc(%zu)\n", file_sz); return 1; }
	while (got < file_sz) {
		ssize_t r = read(fd, file + got, file_sz - got);
		if (r < 0 && errno == EINTR) continue;
		if (r <= 0) { fprintf(stderr, "FAIL macho: read %s errno=%d\n", path, errno); free(file); close(fd); return 1; }
		got += (size_t)r;
	}
	close(fd);

	const uint8_t *base = NULL;
	size_t ssz = 0;
	if (select_slice(file, file_sz, loaded, &base, &ssz) != 0) { free(file); return 1; }
	struct mach_header_64 mh;
	memcpy(&mh, base, sizeof(mh));
	if (mh.sizeofcmds > ssz - sizeof(mh) || mh.cputype != loaded->cputype ||
	    mh.ncmds != loaded->ncmds || mh.sizeofcmds != loaded->sizeofcmds) {
		fprintf(stderr, "FAIL macho: slice/loaded header mismatch\n"); free(file); return 1;
	}
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0;
	struct symtab_command symtab = { 0 };
	struct dysymtab_command dysym = { 0 };
	const uint8_t *cmds = base + sizeof(mh);
	for (uint32_t i = 0; i < mh.ncmds; i++) {
		if (mh.sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc %u\n", i); f++; break; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh.sizeofcmds - off) {
			fprintf(stderr, "FAIL macho: bad cmdsize %u at %u\n", lc->cmdsize, i); f++; break;
		}
		if (lc->cmd == LC_ID_DYLIB) {
			id_n++;
			const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			int dn_rc = dylib_name(lc, &nm);
			if (dn_rc != 0 || !ends_with(nm, "/ContactsDonation") ||
			    dc->dylib.compatibility_version != CD_COMPAT_VERSION ||
			    dc->dylib.current_version != CD_CURRENT_VERSION) {
				if (dn_rc == 0)
					fprintf(stderr, "FAIL macho: LC_ID_DYLIB %s compat=0x%x cur=0x%x\n",
						nm, dc->dylib.compatibility_version, dc->dylib.current_version);
				else
					fprintf(stderr, "FAIL macho: malformed LC_ID_DYLIB\n");
				f++;
			}
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB ||
			   lc->cmd == LC_REEXPORT_DYLIB || lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name cmd=0x%x\n", lc->cmd); f++; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD cmd=0x%x %s\n", lc->cmd, nm); extra_n++; }
			else {
				load_n++;
				if (strstr(nm, "Contacts.framework") || strstr(nm, "ContactsFoundation") ||
				    strstr(nm, "CoreFoundation") || strstr(nm, "CoreTelephony")) {
					fprintf(stderr, "FAIL macho: forbidden dep %s\n", nm); f++;
				}
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) has_sys++;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) has_objc++;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) has_fnd++;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); f++; }
			}
		} else if (lc->cmd == LC_SYMTAB) {
			sym_n++;
			if (lc->cmdsize < sizeof(symtab)) { fprintf(stderr, "FAIL macho: trunc LC_SYMTAB\n"); f++; }
			else memcpy(&symtab, lc, sizeof(symtab));
		} else if (lc->cmd == LC_DYSYMTAB) {
			dysym_n++;
			if (lc->cmdsize < sizeof(dysym)) { fprintf(stderr, "FAIL macho: trunc LC_DYSYMTAB\n"); f++; }
			else memcpy(&dysym, lc, sizeof(dysym));
		}
		off += lc->cmdsize;
	}
	if (off != mh.sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 3 ||
	    has_sys != 1 || has_objc != 1 || has_fnd != 1 || sym_n != 1 || dysym_n != 1) {
		fprintf(stderr, "FAIL macho: off=%u/%u id=%u load=%u(%u,%u,%u) extra=%u sym=%u dysym=%u\n",
			off, mh.sizeofcmds, id_n, load_n, has_sys, has_objc, has_fnd, extra_n, sym_n, dysym_n);
		f++;
	}
	if (sym_n == 1 && dysym_n == 1) f += check_exports(base, ssz, &symtab, &dysym);
	free(file);
	return f;
}

static int check_fwd_closed_stderr(const char *label, id target, SEL sel, int is_direct)
{
	const int sentinel = EILSEQ;
	int saved_fd = -1, after_errno = -1, ok = 0;
	const char *reason = "ok";
	void *ret = (void *)0x1;
	if (fflush(stderr) != 0 || (saved_fd = dup(STDERR_FILENO)) < 0) {
		fprintf(stderr, "FAIL fwd %s: save stderr errno=%d\n", label, errno); return 1;
	}
	if (close(STDERR_FILENO) != 0) {
		int e = errno;
		if (dup2_eintr(saved_fd, STDERR_FILENO) < 0) {
			printf("FAIL fwd %s: close stderr (%d) and restore failed (%d)\n", label, e, errno);
			fflush(stdout); close(saved_fd); return 1;
		}
		close(saved_fd);
		fprintf(stderr, "FAIL fwd %s: close stderr errno=%d\n", label, e); return 1;
	}
	@try {
		if (is_direct) {
			NSMethodSignature *sig = [target methodSignatureForSelector:sel];
			NSInvocation *inv = sig ? [NSInvocation invocationWithMethodSignature:sig] : nil;
			if (inv) {
				[inv setSelector:sel]; [inv setTarget:target];
				errno = sentinel;
				[target forwardInvocation:inv];
				after_errno = errno;
				[inv getReturnValue:&ret];
				ok = (ret == NULL);
				if (!ok) reason = "non-null";
			} else {
				reason = sig ? "nil-inv" : "nil-sig";
			}
		} else {
			errno = sentinel;
			id r = [target performSelector:sel];
			after_errno = errno;
			ok = (r == nil);
			if (!ok) reason = "non-null";
		}
	} @catch (NSException *e) { after_errno = errno; (void)e; ok = 0; reason = "exception"; }
	clearerr(stderr);
	int restore_rc = dup2_eintr(saved_fd, STDERR_FILENO), restore_err = errno;
	close(saved_fd);
	if (restore_rc < 0) {
		printf("FAIL fwd %s: restore stderr errno=%d\n", label, restore_err);
		fflush(stdout); return 1;
	}
	/* Runtime forwarding may change errno outside forwardInvocation:; check errno directly only. */
	if (!ok || (is_direct && after_errno != sentinel)) {
		fprintf(stderr, "FAIL fwd %s: reason=%s ok=%d errno=%d exp=%d\n", label, reason, ok, after_errno, sentinel); return 1;
	}
	return 0;
}

int main(void)
{
	@autoreleasepool {
		int f = 0;
		const char *img_path = NULL;
		const struct mach_header_64 *loaded = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); i++) {
			const char *nm = _dyld_get_image_name(i);
			if (nm && ends_with(nm, CD_IMAGE_TAIL)) {
				img_path = nm;
				loaded = (const struct mach_header_64 *)_dyld_get_image_header(i);
				break;
			}
		}
		if (!img_path || !loaded) { fprintf(stderr, "FAIL dyld: missing %s\n", CD_IMAGE_TAIL); return 1; }
		f += check_macho(img_path, loaded);

		(void)dlerror();
		void *h = dlopen(img_path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h) { fprintf(stderr, "FAIL dlopen %s: %s\n", img_path, dlerror() ?: "NULL"); return 1; }

#define CHK_STR(sym, val) { #sym, &sym, @val },
		const struct { const char *name; NSString *const *addr; NSString *exp; } kStrings[] = { CD_STRINGS(CHK_STR) };
#undef CHK_STR
		for (size_t i = 0; i < sizeof(kStrings) / sizeof(kStrings[0]); i++) {
			NSString *const *dp = (NSString *const *)dlsym(h, kStrings[i].name);
			if (!dp || dp != kStrings[i].addr || !*dp ||
			    ![*dp isKindOfClass:[NSString class]] || ![*dp isEqualToString:kStrings[i].exp]) {
				const char *got = (dp && *dp && [*dp isKindOfClass:[NSString class]])
					? [*dp UTF8String] : "NON_STR_OR_NULL";
				fprintf(stderr, "FAIL string %s dp=%p exp_addr=%p got=%s exp=%s\n",
					kStrings[i].name, (const void *)dp, (const void *)kStrings[i].addr,
					got ? got : "NULL", [kStrings[i].exp UTF8String]);
				f++;
			}
		}
		if (![CNDDonationsEnabledNotificationName isEqualToString:@"CNDDonationsEnabledPreferencesKey"] ||
		    ![CNDDonationsEnabledPreferencesKey isEqualToString:@"CNDDonationsEnabledPreferencesKey"]) {
			fprintf(stderr, "FAIL string CNDDonationsEnabled* mismatch\n"); f++;
		}

		/* Presence-only dlsym check for the 4 GUESS globals; do not dereference transforms. */
		const char *const kGlobals[] = {
			"CNDSIMCardItemIdentifierTransform", "CNDSIMCardItemValueTransform",
			"ContactsDonationVersionNumber", "ContactsDonationVersionString",
		};
		for (size_t i = 0; i < sizeof(kGlobals) / sizeof(kGlobals[0]); i++)
			if (!dlsym(h, kGlobals[i])) { fprintf(stderr, "FAIL global: dlsym(%s) NULL\n", kGlobals[i]); f++; }

#define CHK_CLS(c, s) { #c, #s },
		const struct { const char *cls; const char *sup; } kClasses[] = { CD_CLASSES(CHK_CLS) };
#undef CHK_CLS
		for (size_t i = 0; i < sizeof(kClasses) / sizeof(kClasses[0]); i++) {
			Class c = objc_getClass(kClasses[i].cls), s = objc_getClass(kClasses[i].sup);
			if (!c || !s || class_getSuperclass(c) != s) {
				fprintf(stderr, "FAIL class %s: expected super %s\n", kClasses[i].cls, kClasses[i].sup);
				f++; continue;
			}
			unsigned int ivc = 0;
			Ivar *ivs = class_copyIvarList(c, &ivc);
			if (ivs) free(ivs);
			unsigned int exp_ivc = strcmp(kClasses[i].cls, "CNDonationOrigin") == 0 ? 5U : 0U;
			if (ivc != exp_ivc) { fprintf(stderr, "FAIL class %s: ivars=%u exp=%u\n", kClasses[i].cls, ivc, exp_ivc); f++; }
		}
		if (class_getInstanceSize([CNDonationOrigin class]) != 48 ||
		    class_getInstanceSize([CNMutableDonationOrigin class]) != 48) {
			fprintf(stderr, "FAIL size: origin=%zu mutable=%zu exp=48\n",
				class_getInstanceSize([CNDonationOrigin class]),
				class_getInstanceSize([CNMutableDonationOrigin class]));
			f++;
		}

		Class probes[] = {
			[CNDonationOrigin class], [CNMutableDonationOrigin class],
			[CNDonationValue class], [_CNEmailAddressDonationValue class],
			[_CNDExtensionContext class], [_CNDHostExtensionContext class],
			[_CNDRemoteExtensionContext class],
		};
		for (size_t i = 0; i < sizeof(probes) / sizeof(probes[0]); i++) {
			Class c = probes[i];
			const char *cn = class_getName(c);
			char lbl[128];
			snprintf(lbl, sizeof(lbl), "direct-class:%s", cn);
			f += check_fwd_closed_stderr(lbl, (id)c, NSSelectorFromString(@"cdProbeUnknownCls"), 1);
			snprintf(lbl, sizeof(lbl), "dispatched-class:%s", cn);
			f += check_fwd_closed_stderr(lbl, (id)c, NSSelectorFromString(@"cdProbeUnknownCls"), 0);
			id inst = [[c alloc] init];
			if (!inst) { fprintf(stderr, "FAIL alloc/init %s\n", cn); f++; continue; }
			snprintf(lbl, sizeof(lbl), "direct-instance:%s", cn);
			f += check_fwd_closed_stderr(lbl, inst, NSSelectorFromString(@"cdProbeUnknownInst"), 1);
			snprintf(lbl, sizeof(lbl), "dispatched-instance:%s", cn);
			f += check_fwd_closed_stderr(lbl, inst, NSSelectorFromString(@"cdProbeUnknownInst"), 0);
			[inst release];
		}

		if (dlclose(h) != 0) { fprintf(stderr, "FAIL dlclose: %s\n", dlerror() ?: "unknown"); f++; }
		if (f != 0) { fprintf(stderr, "FAIL: contactsdonation_test (%d failures)\n", f); return 1; }
		printf("PASS: contactsdonation_test\n");
		return 0;
	}
}
