/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#if !defined(__LP64__)
#error "stsxpchelperclient.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <STSXPCHelperClient/STSXPCHelperClient.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "stsxpchelperclient.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kImageTail = "/STSXPCHelperClient.framework/Versions/A/STSXPCHelperClient";
static const uint32_t kExpectedVersion = 0x00010000U; /* 1.0.0 */
static const size_t kExpectedExports = 35U;

struct ClassSpec {
	const char *name;
	const char *super_name;
};

struct StringSpec {
	const char *sym;
	NSString *expected;
};

static const struct ClassSpec kClasses[] = {
	{ "STSCHAlternativeCarrier", "NSObject" }, { "STSCHBluetoothAlternativeCarrier", "STSCHAlternativeCarrier" },
	{ "STSCHNdefRecordBundle", "NSObject" }, { "STSCHNfcAlternativeCarrier", "STSCHAlternativeCarrier" },
	{ "STSCHWiFiAwareAlternativeCarrier", "STSCHAlternativeCarrier" }, { "STSCHWiFiAwareDiscoveryChannelInfo", "NSObject" },
	{ "STSCHWiFiAwareSecurityInfo", "NSObject" }, { "STSConnectionHandover", "NSObject" },
	{ "STSDiffieHellmanParameter", "NSObject" }, { "STSHelperLibrary", "NSObject" },
	{ "STSNDEFRecord", "NSObject" }, { "STSRemoteTransceiverProxy", "NSObject" },
};

static const struct StringSpec kStrings[] = {
	{ "NFCD_XPCHELPER_ERROR_DOMAIN", @"nfcd" }, { "STSUAStepupEventKeyAppletIdentifier", @"appletIdentifier" },
	{ "STSUAStepupEventKeyEndpointData", @"endpointIdentifier" }, { "STSUAStepupEventKeyProtocolVersion", @"ProtocolVersion" },
	{ "STSUAStepupEventKeySharedSecretData", @"sharedSecret" }, { "STS_XCPHELPER_ERROR_BT_SUBDOMAIN", @"BluetoothDomain" },
	{ "STS_XCPHELPER_ERROR_DOMAIN", @"STSXPCHelperErrorDomain" }, { "STS_XCPHELPER_ERROR_WIFI_SUBDOMAIN", @"WifiDomain" },
};

static const char *const kErrorGlobals[] = {
	"STSBluetoothErrorDescriptions", "STSWifiErrorDescriptions", "STSXPCHelperErrorDescriptions",
};

static const char *const kExpectedExportsList[35] = {
	"_NFCD_XPCHELPER_ERROR_DOMAIN", "_OBJC_CLASS_$_STSCHAlternativeCarrier", "_OBJC_CLASS_$_STSCHBluetoothAlternativeCarrier",
	"_OBJC_CLASS_$_STSCHNdefRecordBundle", "_OBJC_CLASS_$_STSCHNfcAlternativeCarrier", "_OBJC_CLASS_$_STSCHWiFiAwareAlternativeCarrier",
	"_OBJC_CLASS_$_STSCHWiFiAwareDiscoveryChannelInfo", "_OBJC_CLASS_$_STSCHWiFiAwareSecurityInfo", "_OBJC_CLASS_$_STSConnectionHandover",
	"_OBJC_CLASS_$_STSDiffieHellmanParameter", "_OBJC_CLASS_$_STSHelperLibrary", "_OBJC_CLASS_$_STSNDEFRecord",
	"_OBJC_CLASS_$_STSRemoteTransceiverProxy", "_OBJC_METACLASS_$_STSCHAlternativeCarrier", "_OBJC_METACLASS_$_STSCHBluetoothAlternativeCarrier",
	"_OBJC_METACLASS_$_STSCHNdefRecordBundle", "_OBJC_METACLASS_$_STSCHNfcAlternativeCarrier", "_OBJC_METACLASS_$_STSCHWiFiAwareAlternativeCarrier",
	"_OBJC_METACLASS_$_STSCHWiFiAwareDiscoveryChannelInfo", "_OBJC_METACLASS_$_STSCHWiFiAwareSecurityInfo", "_OBJC_METACLASS_$_STSConnectionHandover",
	"_OBJC_METACLASS_$_STSDiffieHellmanParameter", "_OBJC_METACLASS_$_STSHelperLibrary", "_OBJC_METACLASS_$_STSNDEFRecord",
	"_OBJC_METACLASS_$_STSRemoteTransceiverProxy", "_STSBluetoothErrorDescriptions", "_STSUAStepupEventKeyAppletIdentifier",
	"_STSUAStepupEventKeyEndpointData", "_STSUAStepupEventKeyProtocolVersion", "_STSUAStepupEventKeySharedSecretData",
	"_STSWifiErrorDescriptions", "_STSXPCHelperErrorDescriptions", "_STS_XCPHELPER_ERROR_BT_SUBDOMAIN",
	"_STS_XCPHELPER_ERROR_DOMAIN", "_STS_XCPHELPER_ERROR_WIFI_SUBDOMAIN",
};

static int ends_with(const char *s, const char *suf)
{
	if (!s || !suf) return 0;
	size_t n = strlen(s), m = strlen(suf);
	return n >= m && strcmp(s + (n - m), suf) == 0;
}

static uint32_t read_be32(const void *p)
{
	const uint8_t *b = (const uint8_t *)p;
	return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
	       ((uint32_t)b[2] << 8) | (uint32_t)b[3];
}

static int dup2_eintr(int oldfd, int newfd)
{
	int rc;
	do { rc = dup2(oldfd, newfd); } while (rc < 0 && errno == EINTR);
	return rc;
}

static const char *find_loaded_image(void)
{
	uint32_t count = _dyld_image_count();
	for (uint32_t i = 0; i < count; i++) {
		const char *name = _dyld_get_image_name(i);
		if (ends_with(name, kImageTail)) return name;
	}
	return NULL;
}

static int select_slice(const uint8_t *buf, size_t file_size, const uint8_t **out_base, size_t *out_size)
{
	if (!buf || file_size < sizeof(uint32_t)) return -1;
	uint32_t magic = 0; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) { *out_base = buf; *out_size = file_size; return 0; }
	if (magic != FAT_CIGAM || file_size < sizeof(struct fat_header)) return -1;
	const struct fat_header *fh = (const struct fat_header *)buf;
	uint32_t nfat = read_be32(&fh->nfat_arch);
	size_t avail = file_size - sizeof(struct fat_header);
	if (nfat == 0 || nfat > avail / sizeof(struct fat_arch)) return -1;
#if defined(__arm64__)
	const uint32_t want_cpu = (uint32_t)CPU_TYPE_ARM64;
#elif defined(__x86_64__)
	const uint32_t want_cpu = (uint32_t)CPU_TYPE_X86_64;
#else
	return -1;
#endif
	const struct fat_arch *archs = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	for (uint32_t i = 0; i < nfat; i++) {
		uint32_t cputype = read_be32(&archs[i].cputype), off = read_be32(&archs[i].offset), sz = read_be32(&archs[i].size);
		if ((size_t)off > file_size || (size_t)sz > file_size - (size_t)off) return -1;
		if (cputype == want_cpu && sz >= sizeof(struct mach_header_64)) {
			uint32_t smagic = 0; memcpy(&smagic, buf + off, sizeof(smagic));
			if (smagic == MH_MAGIC_64) { *out_base = buf + off; *out_size = (size_t)sz; return 0; }
		}
	}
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

static int find_expected_export(const char *name)
{
	for (size_t i = 0; i < kExpectedExports; i++) if (strcmp(name, kExpectedExportsList[i]) == 0) return (int)i;
	return -1;
}

static int check_exports(const uint8_t *base, size_t slice_size,
                         const struct symtab_command *st, const struct dysymtab_command *dst)
{
	int f = 0;
	if (st->symoff > slice_size || st->nsyms > (slice_size - st->symoff) / sizeof(struct nlist_64) ||
	    st->stroff > slice_size || st->strsize > slice_size - st->stroff) {
		fprintf(stderr, "FAIL exports: symtab/strtab out of bounds\n"); return 1;
	}
	if (dst->nextdefsym != kExpectedExports || dst->iextdefsym > st->nsyms || dst->nextdefsym > st->nsyms - dst->iextdefsym) {
		fprintf(stderr, "FAIL exports: LC_DYSYMTAB nextdefsym=%u\n", dst->nextdefsym); ++f;
	}
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st->symoff);
	const char *strtab = (const char *)(base + st->stroff);
	int seen[35] = {0};
	size_t exp_count = 0;
	for (uint32_t i = 0; i < st->nsyms; i++) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t so = syms[i].n_un.n_strx;
		if (so >= st->strsize || !memchr(strtab + so, '\0', st->strsize - so)) {
			fprintf(stderr, "FAIL exports: bad strx at sym %u\n", i); ++f; continue;
		}
		const char *nm = strtab + so;
		++exp_count;
		if (strncmp(nm, "_OBJC_IVAR_", 11) == 0) { fprintf(stderr, "FAIL exports: leaked ivar %s\n", nm); ++f; continue; }
		int idx = find_expected_export(nm);
		if (idx < 0) { fprintf(stderr, "FAIL exports: unexpected %s\n", nm); ++f; }
		else if (seen[idx]) { fprintf(stderr, "FAIL exports: duplicate %s\n", nm); ++f; }
		else seen[idx] = 1;
	}
	if (exp_count != kExpectedExports) { fprintf(stderr, "FAIL exports: count=%zu expected=%zu\n", exp_count, kExpectedExports); ++f; }
	for (size_t i = 0; i < kExpectedExports; i++)
		if (!seen[i]) { fprintf(stderr, "FAIL exports: missing %s\n", kExpectedExportsList[i]); ++f; }
	return f;
}

static int check_macho_file(const char *path)
{
	int f = 0;
	int fd = open(path, O_RDONLY);
	if (fd < 0) { fprintf(stderr, "FAIL open %s errno=%d\n", path, errno); return 1; }
	struct stat sb;
	if (fstat(fd, &sb) != 0 || sb.st_size <= 0) { close(fd); fprintf(stderr, "FAIL fstat\n"); return 1; }
	size_t file_size = (size_t)sb.st_size;
	uint8_t *buf = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
	close(fd);
	if (buf == MAP_FAILED) { fprintf(stderr, "FAIL mmap errno=%d\n", errno); return 1; }

	const uint8_t *base = NULL;
	size_t slice_size = 0;
	if (select_slice(buf, file_size, &base, &slice_size) != 0 ||
	    slice_size < sizeof(struct mach_header_64)) {
		fprintf(stderr, "FAIL macho: select_slice failed\n");
		munmap(buf, file_size);
		return 1;
	}
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (mh->magic != MH_MAGIC_64 || mh->sizeofcmds > slice_size - sizeof(*mh)) {
		fprintf(stderr, "FAIL macho: bad header/sizeofcmds\n"); munmap(buf, file_size); return 1;
	}
	const uint8_t *cmds = (const uint8_t *)(mh + 1);
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, csig_n = 0, has_sys = 0, has_objc = 0, has_fnd = 0;
	const struct symtab_command *st = NULL; const struct dysymtab_command *dst = NULL;
	for (uint32_t i = 0; i < mh->ncmds; i++) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) {
			fprintf(stderr, "FAIL macho: cmd[%u] truncated header at off=%u\n", i, off);
			++f; break;
		}
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) {
			fprintf(stderr, "FAIL macho: cmd[%u] bad cmdsize=%u at off=%u\n", i, lc->cmdsize, off);
			++f; break;
		}
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *name = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &name) != 0 || !ends_with(name, kImageTail) ||
			    dc->dylib.compatibility_version != kExpectedVersion || dc->dylib.current_version != kExpectedVersion) {
				fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f;
			}
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB ||
			   lc->cmd == LC_REEXPORT_DYLIB || lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *name = NULL;
			if (dylib_name(lc, &name) != 0) {
				fprintf(stderr, "FAIL macho: cmd[%u] malformed dylib name\n", i);
				++f;
			} else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: unexpected cmd=0x%x %s\n", lc->cmd, name); ++extra_n; }
			else {
				++load_n;
				if (strstr(name, "CBORLibrary") || strstr(name, "CoreFoundation") ||
				    strstr(name, "Security") || strstr(name, "libMobileGestalt")) {
					fprintf(stderr, "FAIL macho: forbidden dep %s\n", name); ++f;
				}
				if (ends_with(name, "/libSystem.B.dylib")) ++has_sys;
				else if (ends_with(name, "/libobjc.A.dylib")) ++has_objc;
				else if (strstr(name, "/Foundation.framework/") && ends_with(name, "/Foundation")) ++has_fnd;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", name); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(struct symtab_command)) st = (const struct symtab_command *)lc;
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) dst = (const struct dysymtab_command *)lc;
		else if (lc->cmd == LC_CODE_SIGNATURE && lc->cmdsize >= sizeof(struct linkedit_data_command) &&
			 ((const struct linkedit_data_command *)lc)->datasize > 0) ++csig_n;
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 3 ||
	    has_sys != 1 || has_objc != 1 || has_fnd != 1 || !st || !dst || csig_n < 1) {
		fprintf(stderr, "FAIL macho: summary off=%u/%u id=%u load=%u(%u,%u,%u) extra=%u csig=%u\n",
			off, mh->sizeofcmds, id_n, load_n, has_sys, has_objc, has_fnd, extra_n, csig_n);
		++f;
	}
	if (st && dst) f += check_exports(base, slice_size, st, dst);
	munmap(buf, file_size);
	return f;
}

static int check_classes_and_forwarding(void)
{
	int f = 0;
	SEL csel = sel_registerName("stsxpcProbeClassUnknown");
	SEL isel = sel_registerName("stsxpcProbeInstUnknown");
	for (size_t i = 0; i < sizeof(kClasses) / sizeof(kClasses[0]); i++) {
		NSString *nsname = [NSString stringWithUTF8String:kClasses[i].name];
		Class cls = NSClassFromString(nsname);
		Class by_c = objc_getClass(kClasses[i].name);
		Class want_sup = objc_getClass(kClasses[i].super_name);
		if (!cls || cls != by_c || !want_sup || class_getSuperclass(cls) != want_sup) {
			fprintf(stderr, "FAIL class %s hierarchy\n", kClasses[i].name);
			++f; continue;
		}
		unsigned int ivc = 0;
		Ivar *ivars = class_copyIvarList(cls, &ivc);
		free(ivars);
		if (ivc != 0) { fprintf(stderr, "FAIL class %s ivars=%u\n", kClasses[i].name, ivc); ++f; }

		id inst = [[cls alloc] init];
		NSMethodSignature *csig = [cls methodSignatureForSelector:csel];
		NSMethodSignature *isig = [inst methodSignatureForSelector:isel];
		NSInvocation *cinv = csig ? [NSInvocation invocationWithMethodSignature:csig] : nil;
		NSInvocation *iinv = isig ? [NSInvocation invocationWithMethodSignature:isig] : nil;
		if (!cinv || !iinv) {
			fprintf(stderr, "FAIL class %s invocation build\n", kClasses[i].name);
			[inst release]; ++f; continue;
		}
		[cinv setSelector:csel]; [cinv setTarget:cls];
		[iinv setSelector:isel]; [iinv setTarget:inst];

		fflush(stderr);
		int saved_fd = dup(STDERR_FILENO);
		int got_c = -1, got_i = -1, got_cd = -1, got_id = -1, exc = 0;
		const char *step = "setup";
		id cr = nil, ir = nil;
		if (saved_fd < 0) { [inst release]; fprintf(stderr, "FAIL dup\n"); return f + 1; }
		close(STDERR_FILENO);
		@try {
			step = "class-direct";
			errno = EDOM; [cls forwardInvocation:cinv]; got_c = errno;
			step = "inst-direct";
			errno = EINVAL; [inst forwardInvocation:iinv]; got_i = errno;
			step = "class-dispatch";
			errno = EIO; cr = [cls performSelector:csel]; got_cd = errno;
			step = "inst-dispatch";
			errno = EXDEV; ir = [inst performSelector:isel]; got_id = errno;
		} @catch (NSException *e) { (void)e; exc = 1; }
		clearerr(stderr);
		int rrc = dup2_eintr(saved_fd, STDERR_FILENO);
		if (rrc < 0) {
			dprintf(saved_fd, "FAIL class %s dup2 restore failed\n", kClasses[i].name);
			close(saved_fd);
			[inst release];
			return f + 1;
		}
		close(saved_fd);
		[inst release];
		/* Runtime forwarding may change errno outside forwardInvocation:; check errno directly only. */
		if (exc || got_c != EDOM || got_i != EINVAL || cr != nil || ir != nil) {
			fprintf(stderr, "FAIL class %s last_step=%s exc=%d ec=%d ei=%d ecd=%d eid=%d cr=%p ir=%p\n",
				kClasses[i].name, step, exc, got_c, got_i, got_cd, got_id, cr, ir);
			++f;
		}
	}
	return f;
}

int main(void)
{
	@autoreleasepool {
		int f = 0;
		const char *img = find_loaded_image();
		if (!img) { fprintf(stderr, "FAIL: STSXPCHelperClient image not loaded\n"); return 1; }
		f += check_macho_file(img);

		(void)dlerror();
		void *h = dlopen(img, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror() != NULL) { fprintf(stderr, "FAIL: dlopen NOLOAD\n"); return 1; }

		for (size_t i = 0; i < sizeof(kStrings) / sizeof(kStrings[0]); i++) {
			NSString * const *p = (NSString * const *)dlsym(h, kStrings[i].sym);
			Dl_info di;
			memset(&di, 0, sizeof(di));
			if (!p || !*p || ![*p isKindOfClass:[NSString class]] ||
			    ![*p isEqualToString:kStrings[i].expected] ||
			    dladdr(p, &di) == 0 || !ends_with(di.dli_fname, kImageTail)) {
				fprintf(stderr, "FAIL string %s\n", kStrings[i].sym); ++f;
			}
		}

		for (size_t i = 0; i < sizeof(kErrorGlobals) / sizeof(kErrorGlobals[0]); i++) {
			void *sym = dlsym(h, kErrorGlobals[i]); Dl_info di; memset(&di, 0, sizeof(di));
			if (!sym || dladdr(sym, &di) == 0 || !ends_with(di.dli_fname, kImageTail)) {
				fprintf(stderr, "FAIL global %s\n", kErrorGlobals[i]); ++f; continue;
			}
			void *(*fn)(void) = (void *(*)(void))sym; errno = EDOM; void *ret = fn();
			if (ret != NULL || errno != EDOM) { fprintf(stderr, "FAIL global %s ret=%p errno=%d\n", kErrorGlobals[i], ret, errno); ++f; }
		}

		f += check_classes_and_forwarding();
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL: stsxpchelperclient_test (%d failures)\n", f); return 1; }
		printf("PASS: stsxpchelperclient_test\n");
		return 0;
	}
}
