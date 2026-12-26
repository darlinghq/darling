// CFLAGS: -Isrc/private-frameworks/PDS/include -framework Foundation -F/System/Library/PrivateFrameworks -framework PDS -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for PDS.framework (LP64, MRC, Rung 6,
   NOT macOS PDS registration or XPC semantics). */

#if !defined(__LP64__)
#error "pds.m requires LP64 (64-bit architecture)"
#endif

#import <PDS/PDS.h>
#include <dlfcn.h>
#include <errno.h>
#include <mach-o/loader.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef void *(*pds_stub_fn_t)(void);

static int dup2_eintr(int oldfd, int newfd)
{
	int rc;
	do { rc = dup2(oldfd, newfd); } while (rc < 0 && errno == EINTR);
	return rc;
}

static int ends_with(const char *s, const char *suffix)
{
	if (s == NULL || suffix == NULL) return 0;
	size_t slen = strlen(s), xlen = strlen(suffix);
	return slen >= xlen && strcmp(s + (slen - xlen), suffix) == 0;
}

static int capture_begin(int *saved_fd, int pfd[2])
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

static int capture_end(int saved_fd, int pfd[2], char *buf, size_t buf_sz)
{
	size_t used = 0;
	int rc = 0;
	fflush(stderr);
	if (dup2_eintr(saved_fd, STDERR_FILENO) < 0) rc = -1;
	close(saved_fd);
	if (pfd[1] >= 0) { close(pfd[1]); pfd[1] = -1; }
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

static int close_stderr_begin(int *saved_fd)
{
	if (fflush(stderr) != 0) return -1;
	*saved_fd = dup(STDERR_FILENO);
	if (*saved_fd < 0) return -1;
	close(STDERR_FILENO);
	return 0;
}

static int close_stderr_end(int saved_fd)
{
	clearerr(stderr);
	int rc = dup2_eintr(saved_fd, STDERR_FILENO) < 0 ? -1 : 0;
	close(saved_fd);
	return rc;
}

static int check_dladdr_sym(const void *addr, const void *fw_base, const char *sym)
{
	Dl_info di = { 0 };
	if (addr == NULL || dladdr(addr, &di) == 0 || di.dli_fbase != fw_base) {
		fprintf(stderr, "FAIL dladdr image %s\n", sym); return 1;
	}
	if (di.dli_sname == NULL || strcmp(di.dli_sname, sym) != 0) {
		fprintf(stderr, "FAIL dladdr sname %s (got %s)\n", sym, di.dli_sname ? di.dli_sname : "NULL"); return 1;
	}
	return 0;
}

static int read_dylib_name(const struct load_command *lc, const char **out_name)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t name_off = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (name_off < sizeof(struct dylib_command) || name_off >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + name_off;
	if (memchr(name, '\0', lc->cmdsize - name_off) == NULL) return -1;
	*out_name = name;
	return 0;
}

static int check_macho_header(const void *fw_base)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)fw_base;
	if (mh == NULL || mh->magic != MH_MAGIC_64) {
		fprintf(stderr, "FAIL mach_header_64 magic mismatch\n");
		return 1;
	}
	const uint8_t *cmds = (const uint8_t *)(mh + 1);
	uint32_t off = 0;
	int f = 0, id_n = 0, ds_n = 0, sig_n = 0, load_n = 0;
	int got_sys = 0, got_objc = 0, got_fnd = 0, got_cf = 0, bad_dylib = 0;

	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (off > mh->sizeofcmds || mh->sizeofcmds - off < sizeof(struct load_command)) {
			fprintf(stderr, "FAIL truncated load command at cmd %u off %u\n", i, off);
			return f + 1;
		}
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) {
			fprintf(stderr, "FAIL invalid cmdsize %u at cmd %u off %u\n", lc->cmdsize, i, off);
			return f + 1;
		}
		const char *name = NULL;
		switch (lc->cmd) {
		case LC_ID_DYLIB: {
			if (read_dylib_name(lc, &name) != 0) { fprintf(stderr, "FAIL bad LC_ID_DYLIB\n"); ++f; break; }
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			++id_n;
			if (dc->dylib.compatibility_version != 0x00010000 || dc->dylib.current_version != 0x00010000) {
				fprintf(stderr, "FAIL LC_ID_DYLIB compat=0x%x cur=0x%x\n", dc->dylib.compatibility_version, dc->dylib.current_version); ++f;
			}
			if (!ends_with(name, "/PDS.framework/Versions/A/PDS")) { fprintf(stderr, "FAIL LC_ID_DYLIB name '%s'\n", name); ++f; }
			break;
		}
		case LC_LOAD_DYLIB:
			if (read_dylib_name(lc, &name) != 0) { fprintf(stderr, "FAIL bad LC_LOAD_DYLIB\n"); ++f; break; }
			++load_n;
			if (strstr(name, "IMFoundation") != NULL || strstr(name, "libsystem_trace") != NULL) {
				fprintf(stderr, "FAIL forbidden LC_LOAD_DYLIB '%s'\n", name); ++f;
			} else if (ends_with(name, "/libSystem.B.dylib")) ++got_sys;
			else if (ends_with(name, "/libobjc.A.dylib")) ++got_objc;
			else if (strstr(name, "/Foundation.framework/") != NULL) ++got_fnd;
			else if (strstr(name, "/CoreFoundation.framework/") != NULL) ++got_cf;
			else { fprintf(stderr, "FAIL unexpected LC_LOAD_DYLIB '%s'\n", name); ++f; }
			break;
		case LC_LOAD_WEAK_DYLIB:
		case LC_REEXPORT_DYLIB:
		case LC_LOAD_UPWARD_DYLIB:
		case LC_LAZY_LOAD_DYLIB:
			fprintf(stderr, "FAIL forbidden dylib load cmd 0x%x\n", lc->cmd);
			++bad_dylib;
			break;
		case LC_DYSYMTAB:
			if (lc->cmdsize < sizeof(struct dysymtab_command)) { fprintf(stderr, "FAIL bad LC_DYSYMTAB\n"); ++f; break; }
			++ds_n;
			if (((const struct dysymtab_command *)lc)->nextdefsym != 29) {
				fprintf(stderr, "FAIL LC_DYSYMTAB nextdefsym=%u exp=29\n",
					((const struct dysymtab_command *)lc)->nextdefsym);
				++f;
			}
			break;
		case LC_CODE_SIGNATURE:
			if (lc->cmdsize < sizeof(struct linkedit_data_command)) { fprintf(stderr, "FAIL bad LC_CODE_SIGNATURE\n"); ++f; break; }
			++sig_n;
			break;
		default:
			break;
		}
		off += lc->cmdsize;
	}
	if (id_n != 1 || ds_n != 1 || sig_n < 1 || bad_dylib != 0 ||
	    load_n != 4 || got_sys != 1 || got_objc != 1 || got_fnd != 1 || got_cf != 1) {
		fprintf(stderr, "FAIL load cmds id=%d ds=%d sig=%d bad=%d load=%d (sys=%d objc=%d fnd=%d cf=%d)\n",
			id_n, ds_n, sig_n, bad_dylib, load_n, got_sys, got_objc, got_fnd, got_cf);
		++f;
	}
	return f;
}

static int check_str(void *h, const void *fw_base, const char *sym, NSString * const *addr, NSString *exp)
{
	NSString * const *p = (NSString * const *)dlsym(h, sym);
	if (addr == NULL || *addr == nil || ![*addr isEqualToString:exp] || p != addr || *p != *addr) {
		fprintf(stderr, "FAIL string %s\n", sym); return 1;
	}
	return check_dladdr_sym(p, fw_base, sym);
}

static int check_stub_fn(void *h, const void *fw_base, const char *sym, pds_stub_fn_t direct_fn)
{
	void *p = dlsym(h, sym), *direct_addr = NULL;
	memcpy(&direct_addr, &direct_fn, sizeof(direct_addr));
	if (p == NULL || p != direct_addr) { fprintf(stderr, "FAIL stub fn %s lookup/identity\n", sym); return 1; }
	int f = check_dladdr_sym(p, fw_base, sym);
	pds_stub_fn_t fn = NULL;
	memcpy(&fn, &p, sizeof(fn));

	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[512];
	if (capture_begin(&sfd, pfd) != 0) { fprintf(stderr, "FAIL stub fn %s capture\n", sym); return f + 1; }
	errno = EIO;
	void *ret = fn();
	int err1 = errno;
	if (capture_end(sfd, pfd, buf, sizeof(buf)) != 0 || ret != NULL || err1 != EIO || strstr(buf, sym) == NULL) {
		fprintf(stderr, "FAIL stub fn %s ret=%p errno=%d stderr='%s'\n", sym, ret, err1, buf); ++f;
	}
	if (close_stderr_begin(&sfd) != 0) { fprintf(stderr, "FAIL stub fn %s close stderr\n", sym); return f + 1; }
	errno = EINVAL;
	void *ret2 = fn();
	int err2 = errno;
	if (close_stderr_end(sfd) != 0) { fprintf(stderr, "FAIL stub fn %s restore stderr\n", sym); return f + 1; }
	if (ret2 != NULL || err2 != EINVAL) { fprintf(stderr, "FAIL stub fn %s closed stderr ret=%p errno=%d\n", sym, ret2, err2); ++f; }
	return f;
}

static int sig_eq(NSMethodSignature *a, NSMethodSignature *b)
{
	if (a == nil || b == nil || [a numberOfArguments] != [b numberOfArguments] ||
	    strcmp([a methodReturnType], [b methodReturnType]) != 0) return 0;
	for (NSUInteger i = 0; i < [a numberOfArguments]; ++i)
		if (strcmp([a getArgumentTypeAtIndex:i], [b getArgumentTypeAtIndex:i]) != 0) return 0;
	return 1;
}

static int check_cls(void *h, const void *fw_base, Class cls, NSString *name)
{
	const char *cn = [name UTF8String];
	char cs[128], ms[128], buf[1024];
	snprintf(cs, sizeof(cs), "OBJC_CLASS_$_%s", cn);
	snprintf(ms, sizeof(ms), "OBJC_METACLASS_$_%s", cn);
	void *cp = dlsym(h, cs), *mp = dlsym(h, ms);
	if (cls == Nil || NSClassFromString(name) != cls || objc_getClass(cn) != cls ||
	    (Class)cp != cls || (Class)mp != object_getClass(cls) ||
	    class_getSuperclass(cls) != [NSObject class]) {
		fprintf(stderr, "FAIL class %s lookup/super\n", cn);
		return 1;
	}
	int f = check_dladdr_sym(cp, fw_base, cs) + check_dladdr_sym(mp, fw_base, ms), sfd = -1, pfd[2] = { -1, -1 };
	unsigned int ivar_count = 0;
	free(class_copyIvarList(cls, &ivar_count));
	if (ivar_count != 0) { fprintf(stderr, "FAIL class %s ivar_count=%u\n", cn, ivar_count); ++f; }

	id base = [[NSObject alloc] init], inst = [[cls alloc] init];
	if (base == nil || inst == nil) {
		[base release]; [inst release]; fprintf(stderr, "FAIL class %s alloc/init\n", cn); return f + 1;
	}
	if (capture_begin(&sfd, pfd) != 0) {
		[base release]; [inst release]; fprintf(stderr, "FAIL class %s preserved capture\n", cn); return f + 1;
	}
	int ok = sig_eq([cls methodSignatureForSelector:@selector(hash)], [NSObject methodSignatureForSelector:@selector(hash)]) &&
		sig_eq([cls methodSignatureForSelector:@selector(isEqual:)], [NSObject methodSignatureForSelector:@selector(isEqual:)]) &&
		sig_eq([inst methodSignatureForSelector:@selector(hash)], [base methodSignatureForSelector:@selector(hash)]) &&
		sig_eq([inst methodSignatureForSelector:@selector(isEqual:)], [base methodSignatureForSelector:@selector(isEqual:)]) &&
		[inst isEqual:inst] && ![inst isEqual:base] && ([inst hash] == [inst hash]);
	if (capture_end(sfd, pfd, buf, sizeof(buf)) != 0 || !ok || buf[0] != '\0') {
		fprintf(stderr, "FAIL class %s NSObject preserved selectors (stderr='%s')\n", cn, buf); ++f;
	}
	NSMethodSignature *csig = [cls methodSignatureForSelector:NSSelectorFromString(@"pdsProbeUnknownClass")];
	NSMethodSignature *isig = [inst methodSignatureForSelector:NSSelectorFromString(@"pdsProbeUnknownInst:")];
	if (csig == nil || [csig numberOfArguments] != 2 || strcmp([csig methodReturnType], "@") != 0 ||
	    isig == nil || [isig numberOfArguments] != 3 || strcmp([isig methodReturnType], "@") != 0 ||
	    strcmp([isig getArgumentTypeAtIndex:2], "@") != 0) {
		fprintf(stderr, "FAIL class %s stub signature fallback\n", cn); ++f;
	}
	if (capture_begin(&sfd, pfd) != 0) {
		[base release]; [inst release]; fprintf(stderr, "FAIL class %s fwd capture\n", cn); return f + 1;
	}
	id cr = nil, ir = nil, cr2 = nil, ir2 = nil;
	int c_errno = 0, i_errno = 0;
	const char *caught = NULL;
	@try {
		cr = [cls performSelector:NSSelectorFromString(@"pdsProbeUnknownClass")];
		ir = [inst performSelector:NSSelectorFromString(@"pdsProbeUnknownInst")];
	} @catch (NSException *e) {
		(void)capture_end(sfd, pfd, buf, sizeof(buf));
		fprintf(stderr, "FAIL class %s fwd threw %s: %s\n", cn, [[e name] UTF8String], [[e reason] UTF8String]);
		[base release]; [inst release]; return f + 1;
	}
	if (capture_end(sfd, pfd, buf, sizeof(buf)) != 0 || cr != nil || ir != nil ||
	    strstr(buf, "Stub called:") == NULL || strstr(buf, "pdsProbeUnknownClass") == NULL || strstr(buf, "pdsProbeUnknownInst") == NULL) {
		fprintf(stderr, "FAIL class %s fwd cr=%p ir=%p stderr='%s'\n", cn, cr, ir, buf); ++f;
	}
	/* Pre-build SEL/NSInvocation before closing stderr: ___forwarding___/NSSelectorFromString
	   can set errno = EINVAL before forwardInvocation: runs. */
	SEL csel = NSSelectorFromString(@"pdsProbeUnknownClass");
	SEL isel = NSSelectorFromString(@"pdsProbeUnknownInst");
	NSMethodSignature *csig_p = [cls methodSignatureForSelector:csel];
	NSMethodSignature *isig_p = [inst methodSignatureForSelector:isel];
	NSInvocation *cinv = csig_p ? [NSInvocation invocationWithMethodSignature:csig_p] : nil;
	NSInvocation *iinv = isig_p ? [NSInvocation invocationWithMethodSignature:isig_p] : nil;
	if (cinv) { [cinv setSelector:csel]; [cinv setTarget:cls]; }
	if (iinv) { [iinv setSelector:isel]; [iinv setTarget:inst]; }
	if (close_stderr_begin(&sfd) != 0) {
		[base release]; [inst release]; fprintf(stderr, "FAIL class %s close stderr\n", cn); return f + 1;
	}
	@try {
		if (cinv && iinv) {
			errno = EDOM; [cls forwardInvocation:cinv]; c_errno = errno;
			errno = ERANGE; [inst forwardInvocation:iinv]; i_errno = errno;
		} else {
			c_errno = -1; i_errno = -1;
		}
		cr2 = [cls performSelector:csel];
		ir2 = [inst performSelector:isel];
	} @catch (NSException *e) { caught = [[e name] UTF8String]; }
	if (close_stderr_end(sfd) != 0) {
		[base release]; [inst release]; fprintf(stderr, "FAIL class %s restore stderr\n", cn); return f + 1;
	}
	if (caught != NULL || cr2 != nil || ir2 != nil || c_errno != EDOM || i_errno != ERANGE) {
		fprintf(stderr, "FAIL class %s closed stderr threw=%s c=%d i=%d cr=%p ir=%p\n",
			cn, caught ? caught : "none", c_errno, i_errno, cr2, ir2); ++f;
	}
	[base release]; [inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		Dl_info fw;
		memset(&fw, 0, sizeof(fw));
		if (dladdr((const void *)[PDSRegistrar class], &fw) == 0 ||
		    fw.dli_fname == NULL || !ends_with(fw.dli_fname, "/PDS")) {
			fprintf(stderr, "FAIL dladdr PDSRegistrar fname='%s'\n", fw.dli_fname ? fw.dli_fname : "NULL");
			return 1;
		}
		(void)dlerror();
		void *h = dlopen(fw.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (h == NULL || dlerror() != NULL) { fprintf(stderr, "FAIL dlopen PDS.framework\n"); return 1; }

		int f = check_macho_header(fw.dli_fbase);
		struct { const char *sym; NSString * const *addr; NSString *exp; } strs[] = {
			{ "PDSCDCacheErrorDomain", &PDSCDCacheErrorDomain, @"com.apple.pds.error.cd" },
			{ "PDSInternalClientIDEntitlementKey", &PDSInternalClientIDEntitlementKey, @"com.apple.pds.clientid" },
			{ "PDSInternalDaemonMachServiceName", &PDSInternalDaemonMachServiceName, @"com.apple.identityservicesd.pds" },
			{ "PDSInternalToolEntitlementKey", &PDSInternalToolEntitlementKey, @"com.apple.pds.testtool" },
			{ "PDSInternalWildcardClientID", &PDSInternalWildcardClientID, @"com.apple.pds.wildcardtopic" },
			{ "PDSRegistrarErrorDomain", &PDSRegistrarErrorDomain, @"com.apple.pds.error.registrar" },
			{ "PDSUserErrorDomain", &PDSUserErrorDomain, @"com.apple.pds.error.user" },
			{ "PDSXPCErrorDomain", &PDSXPCErrorDomain, @"com.apple.pds.error.xpc" },
		};
		for (size_t i = 0; i < sizeof(strs) / sizeof(strs[0]); ++i)
			f += check_str(h, fw.dli_fbase, strs[i].sym, strs[i].addr, strs[i].exp);

		const char * const *hb = (const char * const *)dlsym(h, "PDSHeartbeatMaintenanceXPCActivityIdentifier");
		if (hb == NULL || hb != &PDSHeartbeatMaintenanceXPCActivityIdentifier || *hb == NULL ||
		    strcmp(*hb, "com.apple.ids.pds.maintenanceCheck") != 0) {
			fprintf(stderr, "FAIL PDSHeartbeatMaintenanceXPCActivityIdentifier lookup/value\n");
			++f;
		} else {
			f += check_dladdr_sym(hb, fw.dli_fbase, "PDSHeartbeatMaintenanceXPCActivityIdentifier");
		}
		struct { const char *sym; pds_stub_fn_t fn; } fns[] = {
			{ "PDSStringForEntryState", PDSStringForEntryState },
			{ "pds_defaultLog", pds_defaultLog },
			{ "pds_oversizedLog", pds_oversizedLog },
			{ "pds_serverBagLog", pds_serverBagLog },
		};
		for (size_t i = 0; i < sizeof(fns) / sizeof(fns[0]); ++i)
			f += check_stub_fn(h, fw.dli_fbase, fns[i].sym, fns[i].fn);
		struct { Class cls; NSString *name; } clss[] = {
			{ [PDSEntry class], @"PDSEntry" }, { [PDSRegistrar class], @"PDSRegistrar" },
			{ [PDSRegistration class], @"PDSRegistration" }, { [PDSRemoteRegistry class], @"PDSRemoteRegistry" },
			{ [PDSUser class], @"PDSUser" }, { [PDSXPCAdapter class], @"PDSXPCAdapter" },
			{ [PDSXPCConnector class], @"PDSXPCConnector" }, { [PDSXPCInterface class], @"PDSXPCInterface" },
		};
		for (size_t i = 0; i < sizeof(clss) / sizeof(clss[0]); ++i)
			f += check_cls(h, fw.dli_fbase, clss[i].cls, clss[i].name);

		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL PDS: %d failure(s)\n", f); return 1; }
		printf("PASS PDS: Darling stub contract ok (Rung 6, NOT macOS semantics)\n");
		return 0;
	}
}
