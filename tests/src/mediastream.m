// CFLAGS: -Isrc/private-frameworks/MediaStream/include -framework Foundation -F/System/Library/PrivateFrameworks -framework MediaStream -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for MediaStream.framework
   (MRC, Mach-O export/version/dependency checks, and forwarding behavior). */

#if !defined(__LP64__)
#error "mediastream.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <MediaStream/MediaStream.h>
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

#if __has_feature(objc_arc)
#error "mediastream.m must be compiled with MRC (-fno-objc-arc)"
#endif

#define MS_IMAGE_TAIL "/MediaStream.framework/Versions/A/MediaStream"
#define MS_EXPECTED_EXPORTS 69U
#define MS_EXPECTED_COMPAT 0x00010000U /* 1.0.0 */
#define MS_EXPECTED_CURRENT 0x035c00aaU /* 860.0.170 */

#if defined(__arm64__) || defined(__aarch64__)
#define MS_WANT_CPU CPU_TYPE_ARM64
#elif defined(__x86_64__)
#define MS_WANT_CPU CPU_TYPE_X86_64
#else
#error "unsupported LP64 architecture"
#endif

static const char *const kExpectedExports[MS_EXPECTED_EXPORTS] = {
	"_MSAlbumSharingInitialize",
	"_MSMSLocalizedString",
	"_MSMediaStreamInitialize",
	"_OBJC_CLASS_$_MSAMNotificationInfo",
	"_OBJC_CLASS_$_MSASConnection",
	"_OBJC_CLASS_$_MSASPlatformImplementation",
	"_OBJC_CLASS_$_MSAlertManager",
	"_OBJC_CLASS_$_MSAuthenticationManager",
	"_OBJC_CLASS_$_MSBatteryPowerMonitor",
	"_OBJC_CLASS_$_MSClientSidePauseContext",
	"_OBJC_CLASS_$_MSConnection",
	"_OBJC_CLASS_$_MSMSPlatform",
	"_OBJC_CLASS_$_MSPBTimerContext",
	"_OBJC_CLASS_$_MSPauseManager",
	"_OBJC_CLASS_$_MSPowerAssertionManager",
	"_OBJC_CLASS_$_MSPowerBudget",
	"_OBJC_CLASS_$_XPCClientConnection",
	"_OBJC_CLASS_$_XPCNSClientConnection",
	"_OBJC_CLASS_$_XPCNSRequest",
	"_OBJC_CLASS_$_XPCNSServiceConnection",
	"_OBJC_CLASS_$_XPCNSServiceListener",
	"_OBJC_CLASS_$_XPCRequest",
	"_OBJC_CLASS_$_XPCServiceConnection",
	"_OBJC_CLASS_$_XPCServiceListener",
	"_OBJC_METACLASS_$_MSAMNotificationInfo",
	"_OBJC_METACLASS_$_MSASConnection",
	"_OBJC_METACLASS_$_MSASPlatformImplementation",
	"_OBJC_METACLASS_$_MSAlertManager",
	"_OBJC_METACLASS_$_MSAuthenticationManager",
	"_OBJC_METACLASS_$_MSBatteryPowerMonitor",
	"_OBJC_METACLASS_$_MSClientSidePauseContext",
	"_OBJC_METACLASS_$_MSConnection",
	"_OBJC_METACLASS_$_MSMSPlatform",
	"_OBJC_METACLASS_$_MSPBTimerContext",
	"_OBJC_METACLASS_$_MSPauseManager",
	"_OBJC_METACLASS_$_MSPowerAssertionManager",
	"_OBJC_METACLASS_$_MSPowerBudget",
	"_OBJC_METACLASS_$_XPCClientConnection",
	"_OBJC_METACLASS_$_XPCNSClientConnection",
	"_OBJC_METACLASS_$_XPCNSRequest",
	"_OBJC_METACLASS_$_XPCNSServiceConnection",
	"_OBJC_METACLASS_$_XPCNSServiceListener",
	"_OBJC_METACLASS_$_XPCRequest",
	"_OBJC_METACLASS_$_XPCServiceConnection",
	"_OBJC_METACLASS_$_XPCServiceListener",
	"_XPCSetLogBlocks",
	"__MSASSetDaemon",
	"__MSSetDaemon",
	"__XPCLog",
	"__XPCShouldLog",
	"_kMSASConnectionErrorDomain",
	"_kMSASServiceName",
	"_kMSAuthenticationManagerDidReceiveAuthenticationChangeNotification",
	"_kMSBatteryPowerMonitorExternalPowerSourceChangedNotification",
	"_kMSCServerSideConfigurationDidChangeNotification",
	"_kMSCXPCReplyError",
	"_kMSCXPCReplyRetval",
	"_kMSIDSFacility",
	"_kMSMMCSFacility",
	"_kMSMachServiceName",
	"_kMSPerfFacility",
	"_kMSPhotoStreamFacility",
	"_kMSPowerBudgetDidBeginAllowingFileTransferNotification",
	"_kMSPowerBudgetDidEndAllowingFileTransferNotification",
	"_kMSServerSideConfigurationDidChangeNotification",
	"_kMSSharedStreamFacility",
	"_kMSmstreamdErrorDomain",
	"_kMSmstreamdFacility",
	"_kXPCSequenceKey",
};

static int ends_with(const char *s, const char *suf)
{
	if (!s || !suf) return 0;
	size_t n = strlen(s), m = strlen(suf);
	return n >= m && strcmp(s + (n - m), suf) == 0;
}

static int cmp_cstr(const void *a, const void *b)
{
	const char *sa = *(const char *const *)a;
	const char *sb = *(const char *const *)b;
	return strcmp(sa, sb);
}

static int find_loaded_image(const char **out_path, const void **out_hdr)
{
	uint32_t count = _dyld_image_count();
	for (uint32_t i = 0; i < count; ++i) {
		const char *name = _dyld_get_image_name(i);
		if (ends_with(name, MS_IMAGE_TAIL)) {
			const struct mach_header *hdr = _dyld_get_image_header(i);
			if (!hdr) {
				fprintf(stderr, "FAIL dyld: image %s has NULL header\n", name);
				return -1;
			}
			*out_path = name;
			*out_hdr = hdr;
			return 0;
		}
	}
	fprintf(stderr, "FAIL dyld: loaded image ending in %s not found\n", MS_IMAGE_TAIL);
	return -1;
}

static uint8_t *read_file_all(const char *path, size_t *out_size)
{
	int fd = open(path, O_RDONLY);
	if (fd < 0) {
		fprintf(stderr, "FAIL io: open(%s) failed: %s\n", path, strerror(errno));
		return NULL;
	}
	struct stat st;
	if (fstat(fd, &st) != 0 || st.st_size < 0) {
		fprintf(stderr, "FAIL io: fstat(%s) failed: %s\n", path, strerror(errno));
		close(fd);
		return NULL;
	}
	size_t size = (size_t)st.st_size;
	if (size < sizeof(uint32_t)) {
		fprintf(stderr, "FAIL io: file %s too small (%zu bytes)\n", path, size);
		close(fd);
		return NULL;
	}
	uint8_t *buf = (uint8_t *)malloc(size);
	if (!buf) {
		fprintf(stderr, "FAIL io: malloc(%zu) failed\n", size);
		close(fd);
		return NULL;
	}
	size_t done = 0;
	while (done < size) {
		ssize_t rrc = read(fd, buf + done, size - done);
		if (rrc < 0) {
			if (errno == EINTR) continue;
			fprintf(stderr, "FAIL io: read(%s) failed at %zu/%zu: %s\n",
				path, done, size, strerror(errno));
			free(buf);
			close(fd);
			return NULL;
		}
		if (rrc == 0) {
			fprintf(stderr, "FAIL io: unexpected EOF reading %s at %zu/%zu\n",
				path, done, size);
			free(buf);
			close(fd);
			return NULL;
		}
		done += (size_t)rrc;
	}
	close(fd);
	*out_size = size;
	return buf;
}

static int select_slice(const uint8_t *file_buf, size_t file_size,
			const uint8_t **out_base, size_t *out_size)
{
	if (!file_buf || file_size < sizeof(uint32_t)) {
		fprintf(stderr, "FAIL slice: file buffer too small (%zu)\n", file_size);
		return -1;
	}
	uint32_t magic = 0;
	memcpy(&magic, file_buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if (file_size < sizeof(struct mach_header_64)) {
			fprintf(stderr, "FAIL slice: truncated thin MH_MAGIC_64 header (%zu)\n", file_size);
			return -1;
		}
		*out_base = file_buf;
		*out_size = file_size;
		return 0;
	}
	if (magic == FAT_CIGAM) {
		if (file_size < sizeof(struct fat_header)) {
			fprintf(stderr, "FAIL slice: truncated fat_header (%zu)\n", file_size);
			return -1;
		}
		struct fat_header fh;
		memcpy(&fh, file_buf, sizeof(fh));
		uint32_t nfat = OSSwapBigToHostInt32(fh.nfat_arch);
		size_t avail = file_size - sizeof(struct fat_header);
		if (nfat == 0 || avail / sizeof(struct fat_arch) < nfat) {
			fprintf(stderr, "FAIL slice: invalid nfat_arch=%u for file_size=%zu\n",
				nfat, file_size);
			return -1;
		}
		for (uint32_t i = 0; i < nfat; ++i) {
			struct fat_arch fa;
			memcpy(&fa, file_buf + sizeof(struct fat_header) + (size_t)i * sizeof(struct fat_arch),
			       sizeof(fa));
			cpu_type_t cputype = (cpu_type_t)OSSwapBigToHostInt32((uint32_t)fa.cputype);
			uint32_t off = OSSwapBigToHostInt32(fa.offset);
			uint32_t sz = OSSwapBigToHostInt32(fa.size);
			if ((size_t)off > file_size || (size_t)sz > file_size - (size_t)off) {
				fprintf(stderr, "FAIL slice: fat_arch[%u] out of bounds (off=%u sz=%u file=%zu)\n",
					i, off, sz, file_size);
				return -1;
			}
			if (cputype == MS_WANT_CPU) {
				if ((size_t)sz < sizeof(struct mach_header_64)) {
					fprintf(stderr, "FAIL slice: matching slice too small (%u)\n", sz);
					return -1;
				}
				uint32_t smagic = 0;
				memcpy(&smagic, file_buf + off, sizeof(smagic));
				if (smagic != MH_MAGIC_64) {
					fprintf(stderr, "FAIL slice: matching slice magic=0x%x (expected MH_MAGIC_64)\n",
						smagic);
					return -1;
				}
				*out_base = file_buf + off;
				*out_size = sz;
				return 0;
			}
		}
		fprintf(stderr, "FAIL slice: no fat slice for cputype=0x%x\n", (unsigned)MS_WANT_CPU);
		return -1;
	}
	fprintf(stderr, "FAIL slice: unsupported Mach-O magic=0x%x\n", magic);
	return -1;
}

static int dylib_name_from_lc(const uint8_t *lc_ptr, uint32_t cmdsize, const char **out)
{
	if (cmdsize < sizeof(struct dylib_command)) return -1;
	struct dylib_command dc;
	memcpy(&dc, lc_ptr, sizeof(dc));
	uint32_t noff = dc.dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= cmdsize) return -1;
	const char *name = (const char *)(lc_ptr + noff);
	if (!memchr(name, '\0', (size_t)(cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int check_exports(const uint8_t *base, size_t slice_size,
			 const struct symtab_command *st,
			 const struct dysymtab_command *dst)
{
	int f = 0;
	if (dst->nextdefsym != MS_EXPECTED_EXPORTS) {
		fprintf(stderr, "FAIL exports: nextdefsym=%u (expected %u)\n",
			dst->nextdefsym, MS_EXPECTED_EXPORTS);
		return 1;
	}
	if ((size_t)st->symoff > slice_size ||
	    (size_t)st->nsyms > (slice_size - (size_t)st->symoff) / sizeof(struct nlist_64)) {
		fprintf(stderr, "FAIL exports: symtab out of bounds (off=%u n=%u slice=%zu)\n",
			st->symoff, st->nsyms, slice_size);
		return 1;
	}
	if ((size_t)st->stroff > slice_size || (size_t)st->strsize > slice_size - (size_t)st->stroff) {
		fprintf(stderr, "FAIL exports: strtab out of bounds (off=%u sz=%u slice=%zu)\n",
			st->stroff, st->strsize, slice_size);
		return 1;
	}
	if (dst->iextdefsym > st->nsyms || dst->nextdefsym > st->nsyms - dst->iextdefsym) {
		fprintf(stderr, "FAIL exports: extdef range [%u, +%u) exceeds nsyms=%u\n",
			dst->iextdefsym, dst->nextdefsym, st->nsyms);
		return 1;
	}

	const char *strtab = (const char *)(base + st->stroff);
	const uint8_t *symbytes = base + st->symoff;
	const char *actual[MS_EXPECTED_EXPORTS];
	uint32_t actual_n = 0;

	for (uint32_t k = 0; k < dst->nextdefsym; ++k) {
		uint32_t i = dst->iextdefsym + k;
		struct nlist_64 sym;
		memcpy(&sym, symbytes + (size_t)i * sizeof(struct nlist_64), sizeof(sym));
		if ((sym.n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) {
			fprintf(stderr, "FAIL exports: sym[%u] unexpected n_type=0x%x\n",
				i, (unsigned)sym.n_type);
			++f;
			continue;
		}
		uint32_t sidx = sym.n_un.n_strx;
		if (sidx >= st->strsize || !memchr(strtab + sidx, '\0', (size_t)(st->strsize - sidx))) {
			fprintf(stderr, "FAIL exports: sym[%u] invalid strx=%u\n", i, sidx);
			++f;
			continue;
		}
		const char *sname = strtab + sidx;
		if (strncmp(sname, "_OBJC_IVAR_", 11) == 0) {
			fprintf(stderr, "FAIL exports: leaked ivar symbol %s\n", sname);
			++f;
			continue;
		}
		actual[actual_n++] = sname;
	}

	uint32_t total_ext_sect = 0;
	for (uint32_t i = 0; i < st->nsyms; ++i) {
		struct nlist_64 sym;
		memcpy(&sym, symbytes + (size_t)i * sizeof(struct nlist_64), sizeof(sym));
		if ((sym.n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) == (N_SECT | N_EXT)) {
			++total_ext_sect;
		}
	}
	if (total_ext_sect != MS_EXPECTED_EXPORTS) {
		fprintf(stderr, "FAIL exports: total N_SECT|N_EXT symbols=%u (expected %u)\n",
			total_ext_sect, MS_EXPECTED_EXPORTS);
		++f;
	}

	if (actual_n != MS_EXPECTED_EXPORTS) {
		fprintf(stderr, "FAIL exports: collected %u valid symbols (expected %u)\n",
			actual_n, MS_EXPECTED_EXPORTS);
		return f + 1;
	}

	qsort(actual, MS_EXPECTED_EXPORTS, sizeof(actual[0]), cmp_cstr);
	for (size_t i = 0; i < MS_EXPECTED_EXPORTS; ++i) {
		if (strcmp(actual[i], kExpectedExports[i]) != 0) {
			fprintf(stderr, "FAIL exports: mismatch at sorted[%zu]: got=%s expected=%s\n",
				i, actual[i], kExpectedExports[i]);
			++f;
		}
	}
	return f;
}

static int check_macho_slice(const uint8_t *base, size_t slice_size)
{
	int f = 0;
	struct mach_header_64 mh;
	memcpy(&mh, base, sizeof(mh));
	if (mh.magic != MH_MAGIC_64) {
		fprintf(stderr, "FAIL macho: bad magic=0x%x\n", mh.magic);
		return 1;
	}
	if (mh.sizeofcmds > slice_size - sizeof(struct mach_header_64) ||
	    mh.sizeofcmds < sizeof(struct load_command)) {
		fprintf(stderr, "FAIL macho: invalid sizeofcmds=%u for slice_size=%zu\n",
			mh.sizeofcmds, slice_size);
		return 1;
	}

	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0;
	struct symtab_command symtab;
	struct dysymtab_command dysymtab;
	memset(&symtab, 0, sizeof(symtab));
	memset(&dysymtab, 0, sizeof(dysymtab));
	const uint8_t *cmds = base + sizeof(struct mach_header_64);

	for (uint32_t i = 0; i < mh.ncmds; ++i) {
		if (mh.sizeofcmds - off < sizeof(struct load_command)) {
			fprintf(stderr, "FAIL macho: lc check failed, truncated load_command %u\n", i);
			return f + 1;
		}
		struct load_command lc;
		memcpy(&lc, cmds + off, sizeof(lc));
		if (lc.cmdsize < sizeof(struct load_command) || lc.cmdsize > mh.sizeofcmds - off) {
			fprintf(stderr, "FAIL macho: lc check failed, bad cmdsize=%u at %u (rem=%u)\n",
				lc.cmdsize, i, mh.sizeofcmds - off);
			return f + 1;
		}
		const uint8_t *lc_ptr = cmds + off;
		if (lc.cmd == LC_ID_DYLIB) {
			++id_n;
			struct dylib_command dc;
			const char *name = NULL;
			if (lc.cmdsize < sizeof(dc) || dylib_name_from_lc(lc_ptr, lc.cmdsize, &name) != 0) {
				fprintf(stderr, "FAIL macho: lc check failed, invalid LC_ID_DYLIB\n");
				++f;
			} else {
				memcpy(&dc, lc_ptr, sizeof(dc));
				if (!ends_with(name, "/MediaStream") ||
				    dc.dylib.compatibility_version != MS_EXPECTED_COMPAT ||
				    dc.dylib.current_version != MS_EXPECTED_CURRENT) {
					fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB %s compat=0x%x cur=0x%x\n",
						name, dc.dylib.compatibility_version, dc.dylib.current_version);
					++f;
				}
			}
		} else if (lc.cmd == LC_LOAD_DYLIB || lc.cmd == LC_LOAD_WEAK_DYLIB ||
			   lc.cmd == LC_REEXPORT_DYLIB || lc.cmd == LC_LOAD_UPWARD_DYLIB ||
			   lc.cmd == LC_LAZY_LOAD_DYLIB) {
			const char *name = NULL;
			if (dylib_name_from_lc(lc_ptr, lc.cmdsize, &name) != 0) {
				fprintf(stderr, "FAIL macho: lc check failed, bad dylib name bounds cmd=0x%x\n",
					lc.cmd);
				++f;
			} else {
				if (strstr(name, "Accounts") || strstr(name, "CoreFoundation") ||
				    strstr(name, "CoreMediaStream") || strstr(name, "IOKit")) {
					fprintf(stderr, "FAIL macho: forbidden dependency %s\n", name);
					++f;
				}
				if (lc.cmd != LC_LOAD_DYLIB) {
					fprintf(stderr, "FAIL macho: unexpected non-LOAD cmd=0x%x (%s)\n",
						lc.cmd, name);
					++extra_n;
				} else {
					++load_n;
					if (ends_with(name, "/libSystem.B.dylib") || strcmp(name, "libSystem.B.dylib") == 0) {
						++has_sys;
					} else if (ends_with(name, "/libobjc.A.dylib") || strcmp(name, "libobjc.A.dylib") == 0) {
						++has_objc;
					} else if (strstr(name, "/Foundation.framework/") && ends_with(name, "/Foundation")) {
						++has_fnd;
					} else {
						fprintf(stderr, "FAIL macho: unexpected LC_LOAD_DYLIB %s\n", name);
						++f;
					}
				}
			}
		} else if (lc.cmd == LC_SYMTAB) {
			++sym_n;
			if (lc.cmdsize < sizeof(symtab)) {
				fprintf(stderr, "FAIL macho: lc check failed, truncated LC_SYMTAB\n");
				++f;
			} else {
				memcpy(&symtab, lc_ptr, sizeof(symtab));
			}
		} else if (lc.cmd == LC_DYSYMTAB) {
			++dysym_n;
			if (lc.cmdsize < sizeof(dysymtab)) {
				fprintf(stderr, "FAIL macho: lc check failed, truncated LC_DYSYMTAB\n");
				++f;
			} else {
				memcpy(&dysymtab, lc_ptr, sizeof(dysymtab));
			}
		} else if (lc.cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			struct linkedit_data_command cs;
			if (lc.cmdsize < sizeof(cs)) {
				fprintf(stderr, "FAIL macho: lc check failed, truncated LC_CODE_SIGNATURE\n");
				++f;
			} else {
				memcpy(&cs, lc_ptr, sizeof(cs));
				if (cs.datasize == 0 || (size_t)cs.dataoff > slice_size ||
				    (size_t)cs.datasize > slice_size - (size_t)cs.dataoff) {
					fprintf(stderr, "FAIL macho: invalid LC_CODE_SIGNATURE off=%u sz=%u slice=%zu\n",
						cs.dataoff, cs.datasize, slice_size);
					++f;
				}
			}
		}
		off += lc.cmdsize;
	}

	if (off != mh.sizeofcmds || id_n != 1 || extra_n != 0 ||
	    load_n != 3 || has_sys != 1 || has_objc != 1 || has_fnd != 1 ||
	    sym_n != 1 || dysym_n != 1 || csig_n < 1) {
		fprintf(stderr,
			"FAIL macho: lc check failed off=%u/%u id=%u load=%u(%u,%u,%u) extra=%u sym=%u dysym=%u csig=%u\n",
			off, mh.sizeofcmds, id_n, load_n, has_sys, has_objc, has_fnd,
			extra_n, sym_n, dysym_n, csig_n);
		++f;
	}

	if (sym_n == 1 && dysym_n == 1) {
		f += check_exports(base, slice_size, &symtab, &dysymtab);
	}
	return f;
}

static int check_sym_owner(const void *addr, const void *base, const char *sym)
{
	Dl_info di;
	memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != base ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) {
		fprintf(stderr, "FAIL dladdr %s (got fbase=%p expected=%p sname=%s)\n",
			sym, di.dli_fbase, base, di.dli_sname ? di.dli_sname : "NULL");
		return 1;
	}
	return 0;
}

static int run_forward_case(id target, const char *class_label, const char *case_label,
			    SEL sel, int is_direct, int sentinel)
{
	int f = 0;
	int saved_fd = dup(STDERR_FILENO);
	if (saved_fd < 0) {
		fprintf(stderr, "FAIL forward %s %s: dup(stderr) failed: %s\n",
			class_label, case_label, strerror(errno));
		return 1;
	}
	if (fflush(stderr) != 0) {
		fprintf(stderr, "FAIL forward %s %s: fflush(stderr) failed: %s\n",
			class_label, case_label, strerror(errno));
		close(saved_fd);
		return 1;
	}
	if (close(STDERR_FILENO) != 0) {
		fprintf(stderr, "FAIL forward %s %s: close(stderr) failed: %s\n",
			class_label, case_label, strerror(errno));
		close(saved_fd);
		return 1;
	}

	int observed_errno = -1;
	int had_sig = 1;
	int had_exc = 0;
	int bad_ret = 0;
	char exc_buf[256];
	exc_buf[0] = '\0';

	@try {
		if (is_direct) {
			NSMethodSignature *sig = [target methodSignatureForSelector:sel];
			if (!sig) {
				had_sig = 0;
			} else {
				NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
				[inv setSelector:sel];
				void *ret = (void *)(uintptr_t)0x1;
				errno = sentinel;
				[target forwardInvocation:inv];
				observed_errno = errno;
				[inv getReturnValue:&ret];
				if (ret != NULL) bad_ret = 1;
			}
		} else {
			errno = sentinel;
			id ret = [target performSelector:sel];
			observed_errno = errno;
			if (ret != nil) bad_ret = 1;
		}
	} @catch (NSException *e) {
		observed_errno = errno;
		had_exc = 1;
		snprintf(exc_buf, sizeof(exc_buf), "%s: %s",
			 [[e name] UTF8String], [e reason] ? [[e reason] UTF8String] : "");
	}

	clearerr(stderr);
	int restore_rc;
	do { restore_rc = dup2(saved_fd, STDERR_FILENO); } while (restore_rc < 0 && errno == EINTR);
	int restore_err = errno;
	close(saved_fd);

	if (restore_rc < 0) {
		printf("FAIL forward %s %s: dup2 restore failed: %s\n",
			class_label, case_label, strerror(restore_err));
		fflush(stdout);
		return 1;
	}
	if (had_exc) {
		fprintf(stderr, "FAIL forward %s %s (is_direct=%d): exception %s\n",
			class_label, case_label, is_direct, exc_buf);
		++f;
	} else if (!had_sig) {
		fprintf(stderr, "FAIL forward %s %s (is_direct=%d): methodSignatureForSelector returned nil\n",
			class_label, case_label, is_direct);
		++f;
	} else {
		/* Runtime forwarding may change errno outside forwardInvocation:; check errno directly only. */
		if (is_direct && observed_errno != sentinel) {
			fprintf(stderr, "FAIL forward %s %s (is_direct=%d): errno=%d expected=%d\n",
				class_label, case_label, is_direct, observed_errno, sentinel);
			++f;
		}
		if (bad_ret) {
			fprintf(stderr, "FAIL forward %s %s (is_direct=%d): non-zero return value\n",
				class_label, case_label, is_direct);
			++f;
		}
	}
	return f;
}

static int check_class_entry(void *h, const void *fbase, const char *cn)
{
	int f = 0;
	NSString *name = [NSString stringWithUTF8String:cn];
	Class cls = objc_getClass(cn);
	if (!cls) {
		fprintf(stderr, "FAIL class %s: objc_getClass returned Nil\n", cn);
		return 1;
	}
	if (NSClassFromString(name) != cls) {
		fprintf(stderr, "FAIL class %s: NSClassFromString mismatch\n", cn);
		++f;
	}
	if (class_getSuperclass(cls) != [NSObject class]) {
		fprintf(stderr, "FAIL class %s: superclass is not NSObject\n", cn);
		++f;
	}

	char cs[128], ms[128];
	snprintf(cs, sizeof(cs), "OBJC_CLASS_$_%s", cn);
	snprintf(ms, sizeof(ms), "OBJC_METACLASS_$_%s", cn);
	void *cp = dlsym(h, cs);
	if (!cp) {
		fprintf(stderr, "FAIL class %s: dlsym NULL for %s\n", cn, cs);
		++f;
	} else if ((Class)cp != cls) {
		fprintf(stderr, "FAIL class %s: dlsym %s mismatch\n", cn, cs);
		++f;
	} else {
		f += check_sym_owner(cp, fbase, cs);
	}

	void *mp = dlsym(h, ms);
	Class meta = object_getClass(cls);
	if (!mp) {
		fprintf(stderr, "FAIL class %s: dlsym NULL for %s\n", cn, ms);
		++f;
	} else if (!meta || !class_isMetaClass(meta) || (Class)mp != meta) {
		fprintf(stderr, "FAIL class %s: metaclass mismatch for %s\n", cn, ms);
		++f;
	} else {
		f += check_sym_owner(mp, fbase, ms);
	}

	unsigned int ivc = 0;
	Ivar *ivars = class_copyIvarList(cls, &ivc);
	if (ivars) free(ivars);
	if (ivc != 0) {
		fprintf(stderr, "FAIL class %s: ivar_count=%u (expected 0)\n", cn, ivc);
		++f;
	}

	id inst = nil;
	@try {
		inst = [[cls alloc] init];
	} @catch (NSException *e) {
		fprintf(stderr, "FAIL class %s: alloc/init threw %s\n", cn, [[e name] UTF8String]);
		return f + 1;
	}
	if (!inst) {
		fprintf(stderr, "FAIL class %s: alloc/init returned nil\n", cn);
		return f + 1;
	}

	f += run_forward_case(cls, cn, "direct-class",
			      NSSelectorFromString(@"msDirectClass"), 1, EACCES);
	f += run_forward_case(cls, cn, "dispatch-class",
			      NSSelectorFromString(@"msDispatchClass"), 0, EINVAL);
	f += run_forward_case(inst, cn, "direct-instance",
			      NSSelectorFromString(@"msDirectInst"), 1, EPERM);
	f += run_forward_case(inst, cn, "dispatch-instance",
			      NSSelectorFromString(@"msDispatchInst"), 0, EXDEV);

	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		int f = 0;
		const char *img_path = NULL;
		const void *img_hdr = NULL;
		if (find_loaded_image(&img_path, &img_hdr) != 0) {
			return 1;
		}

		size_t file_size = 0;
		uint8_t *file_buf = read_file_all(img_path, &file_size);
		if (!file_buf) {
			return 1;
		}
		const uint8_t *slice_base = NULL;
		size_t slice_size = 0;
		if (select_slice(file_buf, file_size, &slice_base, &slice_size) != 0) {
			free(file_buf);
			return 1;
		}
		f += check_macho_slice(slice_base, slice_size);
		free(file_buf);

		(void)dlerror();
		void *h = dlopen(img_path, RTLD_LAZY | RTLD_NOLOAD);
		const char *dlerr = dlerror();
		if (!h || dlerr) {
			fprintf(stderr, "FAIL dlopen(%s): %s\n", img_path, dlerr ? dlerr : "NULL");
			return 1;
		}

		static const char *const kClasses[21] = {
			"MSAMNotificationInfo",
			"MSASConnection",
			"MSASPlatformImplementation",
			"MSAlertManager",
			"MSAuthenticationManager",
			"MSBatteryPowerMonitor",
			"MSClientSidePauseContext",
			"MSConnection",
			"MSMSPlatform",
			"MSPBTimerContext",
			"MSPauseManager",
			"MSPowerAssertionManager",
			"MSPowerBudget",
			"XPCClientConnection",
			"XPCNSClientConnection",
			"XPCNSRequest",
			"XPCNSServiceConnection",
			"XPCNSServiceListener",
			"XPCRequest",
			"XPCServiceConnection",
			"XPCServiceListener",
		};
		for (size_t i = 0; i < sizeof(kClasses) / sizeof(kClasses[0]); ++i) {
			f += check_class_entry(h, img_hdr, kClasses[i]);
		}

		const struct { const char *sym; NSString *expected; } kStrings[17] = {
			{ "kMSASConnectionErrorDomain", @"MSASConnectionErrorDomain" },
			{ "kMSASServiceName", @"com.apple.mediastream.sharing" },
			{ "kMSAuthenticationManagerDidReceiveAuthenticationChangeNotification", @"MSAuthenticationManagerDidReceiveAuthenticationChangeNotification" },
			{ "kMSBatteryPowerMonitorExternalPowerSourceChangedNotification", @"MSBatteryPowerMonitorExternalPowerSourceChangedNotification" },
			{ "kMSCServerSideConfigurationDidChangeNotification", @"MSCServerSideConfigurationDidChangeNotification" },
			{ "kMSCXPCReplyError", @"error" },
			{ "kMSCXPCReplyRetval", @"retval" },
			{ "kMSIDSFacility", @"IDS" },
			{ "kMSMMCSFacility", @"mmcs" },
			{ "kMSMachServiceName", @"com.apple.mediastream.mstreamd" },
			{ "kMSPerfFacility", @"perf" },
			{ "kMSPhotoStreamFacility", @"PS" },
			{ "kMSPowerBudgetDidBeginAllowingFileTransferNotification", @"MSPowerBudgetDidBeginAllowingFileTransferNotification" },
			{ "kMSPowerBudgetDidEndAllowingFileTransferNotification", @"MSPowerBudgetDidEndAllowingFileTransferNotification" },
			{ "kMSSharedStreamFacility", @"AS" },
			{ "kMSmstreamdErrorDomain", @"mstreamdErrorDomain" },
			{ "kMSmstreamdFacility", @"mstreamd" },
		};
		for (size_t i = 0; i < sizeof(kStrings) / sizeof(kStrings[0]); ++i) {
			NSString * const *ptr = (NSString * const *)dlsym(h, kStrings[i].sym);
			if (!ptr) {
				fprintf(stderr, "FAIL string: dlsym NULL for %s\n", kStrings[i].sym);
				++f;
				continue;
			}
			f += check_sym_owner(ptr, img_hdr, kStrings[i].sym);
			NSString *val = *ptr;
			if (!val || ![val isKindOfClass:[NSString class]] ||
			    ![val isEqualToString:kStrings[i].expected]) {
				fprintf(stderr, "FAIL string %s: unexpected value\n", kStrings[i].sym);
				++f;
			}
		}

		/* Force a hard link reference to kMSCServerSideConfigurationDidChangeNotification. */
		if (!kMSCServerSideConfigurationDidChangeNotification ||
		    ![kMSCServerSideConfigurationDidChangeNotification
			isEqualToString:@"MSCServerSideConfigurationDidChangeNotification"]) {
			fprintf(stderr, "FAIL string: direct link check failed for kMSCServerSideConfigurationDidChangeNotification\n");
			++f;
		}

		static const char *const kGuessConstants[2] = {
			"kMSServerSideConfigurationDidChangeNotification",
			"kXPCSequenceKey",
		};
		for (size_t i = 0; i < sizeof(kGuessConstants) / sizeof(kGuessConstants[0]); ++i) {
			const void *const *ptr = (const void *const *)dlsym(h, kGuessConstants[i]);
			if (!ptr) {
				fprintf(stderr, "FAIL guess-const: dlsym NULL for %s\n", kGuessConstants[i]);
				++f;
				continue;
			}
			f += check_sym_owner(ptr, img_hdr, kGuessConstants[i]);
			if (*ptr != NULL) {
				fprintf(stderr, "FAIL guess-const %s: expected NULL slot, got %p\n",
					kGuessConstants[i], *ptr);
				++f;
			}
		}

		static const char *const kGuessFuncs[8] = {
			"MSAlbumSharingInitialize",
			"MSMSLocalizedString",
			"MSMediaStreamInitialize",
			"XPCSetLogBlocks",
			"_MSASSetDaemon",
			"_MSSetDaemon",
			"_XPCLog",
			"_XPCShouldLog",
		};
		for (size_t i = 0; i < sizeof(kGuessFuncs) / sizeof(kGuessFuncs[0]); ++i) {
			void *fp = dlsym(h, kGuessFuncs[i]);
			if (!fp) {
				fprintf(stderr, "FAIL guess-func: dlsym NULL for %s\n", kGuessFuncs[i]);
				++f;
				continue;
			}
			f += check_sym_owner(fp, img_hdr, kGuessFuncs[i]);
			errno = EXDEV;
			void *gr = ((void *(*)(void))fp)();
			int ge = errno;
			if (gr != NULL || ge != EXDEV) {
				fprintf(stderr, "FAIL guess-func %s: ret=%p errno=%d expected=%d\n",
					kGuessFuncs[i], gr, ge, EXDEV);
				++f;
			}
		}

		dlclose(h);
		if (f != 0) {
			fprintf(stderr, "FAIL mediastream_test: %d failure(s)\n", f);
			return 1;
		}
		printf("PASS: mediastream_test\n");
		return 0;
	}
}
