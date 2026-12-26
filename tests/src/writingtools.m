// CFLAGS: -Isrc/private-frameworks/WritingTools/include -framework Foundation -F/System/Library/PrivateFrameworks -framework WritingTools -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for WritingTools.framework
   (MRC, link/load and forwarding behavior, not macOS semantics). */

#if !defined(__LP64__)
#error "writingtools.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <WritingTools/WritingTools.h>
#include <dlfcn.h>
#include <errno.h>
#include <mach-o/loader.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "writingtools.m must be compiled with MRC (-fno-objc-arc)"
#endif

#define WT_EXPECTED_EXPORTS 18U
#define WT_EXPECTED_VERSION 0x00010000U /* 1.0.0 */

static int ends_with(const char *s, const char *suf)
{
	if (!s || !suf) return 0;
	size_t n = strlen(s), m = strlen(suf);
	return n >= m && strcmp(s + (n - m), suf) == 0;
}

static int dup2_eintr(int a, int b)
{
	int rc;
	do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR);
	return rc;
}

static int cap_begin(int *saved_fd, int pfd[2])
{
	if (fflush(stderr) != 0 || (*saved_fd = dup(STDERR_FILENO)) < 0) return -1;
	if (pipe(pfd) != 0) { close(*saved_fd); *saved_fd = -1; return -1; }
	if (dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		close(pfd[0]); close(pfd[1]); close(*saved_fd);
		pfd[0] = pfd[1] = *saved_fd = -1;
		return -1;
	}
	close(pfd[1]); pfd[1] = -1;
	return 0;
}

static int cap_end(int saved_fd, int pfd[2], char *buf, size_t sz)
{
	size_t used = 0;
	int rc = 0;
	fflush(stderr);
	if (dup2_eintr(saved_fd, STDERR_FILENO) < 0) rc = -1;
	close(saved_fd);
	if (pfd[1] >= 0) { close(pfd[1]); pfd[1] = -1; }
	while (rc == 0 && used + 1 < sz) {
		ssize_t n = read(pfd[0], buf + used, sz - 1 - used);
		if (n < 0 && errno == EINTR) continue;
		if (n < 0) { rc = -1; break; }
		if (n == 0) break;
		used += (size_t)n;
	}
	buf[used] = '\0';
	close(pfd[0]); pfd[0] = -1;
	return rc;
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

static int check_macho(const void *fbase)
{
	int f = 0;
	const struct mach_header_64 *mh = (const struct mach_header_64 *)fbase;
	if (!mh || mh->magic != MH_MAGIC_64 || mh->sizeofcmds < sizeof(struct load_command)) {
		fprintf(stderr, "FAIL macho: invalid header\n");
		return 1;
	}

	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, dysym_n = 0, csig_n = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_cf = 0, nextdef = 0;
	const uint8_t *cmds = (const uint8_t *)(mh + 1);

	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) {
			fprintf(stderr, "FAIL macho: truncated load_command %u\n", i);
			return f + 1;
		}
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) {
			fprintf(stderr, "FAIL macho: bad cmdsize %u at %u (rem=%u)\n",
				lc->cmdsize, i, mh->sizeofcmds - off);
			return f + 1;
		}
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n;
			const char *name = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &name) != 0 || !ends_with(name, "/WritingTools") ||
			    dc->dylib.compatibility_version != WT_EXPECTED_VERSION ||
			    dc->dylib.current_version != WT_EXPECTED_VERSION) {
				fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB (%s compat=0x%x cur=0x%x)\n",
					name ? name : "INVALID",
					dc->dylib.compatibility_version, dc->dylib.current_version);
				++f;
			}
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB ||
			   lc->cmd == LC_REEXPORT_DYLIB || lc->cmd == LC_LOAD_UPWARD_DYLIB ||
			   lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *name = NULL;
			if (dylib_name(lc, &name) != 0) {
				fprintf(stderr, "FAIL macho: bad dylib name bounds (cmd=0x%x)\n", lc->cmd); ++f;
			} else {
				if (strstr(name, "BaseBoard") || strstr(name, "TextInput") || strstr(name, "libswift")) {
					fprintf(stderr, "FAIL macho: forbidden dep %s\n", name); ++f;
				}
				if (lc->cmd != LC_LOAD_DYLIB) {
					fprintf(stderr, "FAIL macho: unexpected non-LOAD cmd=0x%x (%s)\n", lc->cmd, name); ++extra_n;
				} else {
					++load_n;
					if (ends_with(name, "/libSystem.B.dylib") || strcmp(name, "libSystem.B.dylib") == 0) ++has_sys;
					else if (ends_with(name, "/libobjc.A.dylib") || strcmp(name, "libobjc.A.dylib") == 0) ++has_objc;
					else if (strstr(name, "/Foundation.framework/") && ends_with(name, "/Foundation")) ++has_fnd;
					else if (strstr(name, "/CoreFoundation.framework/") && ends_with(name, "/CoreFoundation")) ++has_cf;
					else { fprintf(stderr, "FAIL macho: unexpected LC_LOAD_DYLIB %s\n", name); ++f; }
				}
			}
		} else if (lc->cmd == LC_DYSYMTAB) {
			++dysym_n;
			if (lc->cmdsize < sizeof(struct dysymtab_command)) {
				fprintf(stderr, "FAIL macho: truncated LC_DYSYMTAB\n"); ++f;
			} else nextdef = ((const struct dysymtab_command *)lc)->nextdefsym;
		} else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize < sizeof(struct linkedit_data_command) ||
			    ((const struct linkedit_data_command *)lc)->datasize == 0) {
				fprintf(stderr, "FAIL macho: invalid or empty LC_CODE_SIGNATURE\n"); ++f;
			}
		}
		off += lc->cmdsize;
	}

	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 ||
	    load_n != 4 || has_sys != 1 || has_objc != 1 || has_fnd != 1 || has_cf != 1 ||
	    dysym_n != 1 || nextdef != WT_EXPECTED_EXPORTS || csig_n < 1) {
		fprintf(stderr, "FAIL macho: off=%u/%u id=%u load=%u(%u,%u,%u,%u) extra=%u dysym=%u(exp=%u) csig=%u\n",
			off, mh->sizeofcmds, id_n, load_n, has_sys, has_objc, has_fnd, has_cf,
			extra_n, dysym_n, nextdef, csig_n);
		++f;
	}
	return f;
}

static int check_sym(const void *addr, const void *base, const char *sym)
{
	Dl_info di;
	memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != base ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) {
		fprintf(stderr, "FAIL dladdr %s (got %s)\n", sym, di.dli_sname ? di.dli_sname : "NULL");
		return 1;
	}
	return 0;
}

static int sig_eq(NSMethodSignature *a, NSMethodSignature *b)
{
	if (!a || !b || [a numberOfArguments] != [b numberOfArguments] ||
	    strcmp([a methodReturnType], [b methodReturnType]) != 0)
		return 0;
	for (NSUInteger i = 0; i < [a numberOfArguments]; ++i)
		if (strcmp([a getArgumentTypeAtIndex:i], [b getArgumentTypeAtIndex:i]) != 0) return 0;
	return 1;
}

static int check_cls(void *h, const void *base, Class cls, NSString *name)
{
	int f = 0;
	const char *cn = [name UTF8String];
	char cs[128], ms[128], buf[1024];
	snprintf(cs, sizeof(cs), "OBJC_CLASS_$_%s", cn);
	snprintf(ms, sizeof(ms), "OBJC_METACLASS_$_%s", cn);
	void *cp = dlsym(h, cs), *mp = dlsym(h, ms);
	Class meta = cls ? object_getClass(cls) : Nil;
	if (!cls || NSClassFromString(name) != cls || (Class)cp != cls ||
	    !meta || !class_isMetaClass(meta) || (Class)mp != meta ||
	    class_getSuperclass(cls) != [NSObject class]) {
		fprintf(stderr, "FAIL class %s lookup/meta/super\n", cn);
		return 1;
	}
	f += check_sym(cp, base, cs) + check_sym(mp, base, ms);

	unsigned int ivc = 0;
	Ivar *ivars = class_copyIvarList(cls, &ivc);
	if (ivars) free(ivars);
	if (ivc != 0) { fprintf(stderr, "FAIL class %s ivar_count=%u\n", cn, ivc); ++f; }

	id nsobj = nil, inst = nil;
	int sfd = -1, pfd[2] = { -1, -1 }, ok = 0, erc;
	NSString *err = nil;
	@try {
		nsobj = [[NSObject alloc] init];
		inst = [[cls alloc] init];
	} @catch (NSException *e) {
		fprintf(stderr, "FAIL class %s alloc/init threw %s: %s\n",
			cn, [[e name] UTF8String], [e reason] ? [[e reason] UTF8String] : "");
		[nsobj release]; [inst release];
		return f + 1;
	}
	if (!nsobj || !inst) {
		fprintf(stderr, "FAIL class %s alloc/init nil\n", cn);
		[nsobj release]; [inst release];
		return f + 1;
	}

	if (cap_begin(&sfd, pfd) != 0) {
		fprintf(stderr, "FAIL class %s cap_begin preserved\n", cn);
		[nsobj release]; [inst release];
		return f + 1;
	}
	@try {
		ok = sig_eq([cls methodSignatureForSelector:@selector(hash)],
			    [NSObject methodSignatureForSelector:@selector(hash)]) &&
		     sig_eq([cls methodSignatureForSelector:@selector(isEqual:)],
			    [NSObject methodSignatureForSelector:@selector(isEqual:)]) &&
		     sig_eq([inst methodSignatureForSelector:@selector(hash)],
			    [nsobj methodSignatureForSelector:@selector(hash)]) &&
		     sig_eq([inst methodSignatureForSelector:@selector(isEqual:)],
			    [nsobj methodSignatureForSelector:@selector(isEqual:)]) &&
		     [inst isEqual:inst] && ![inst isEqual:nsobj] && ([inst hash] == [inst hash]);
	} @catch (NSException *e) {
		err = [[NSString stringWithFormat:@"%@: %@", [e name], [e reason] ?: @""] retain];
	}
	erc = cap_end(sfd, pfd, buf, sizeof(buf));
	if (err || erc != 0 || !ok || buf[0] != '\0') {
		fprintf(stderr, "FAIL class %s preserved (erc=%d ok=%d err=%s stderr=%s)\n",
			cn, erc, ok, err ? [err UTF8String] : "none", buf);
		[err release]; err = nil; ++f;
	}

	@try {
		NSMethodSignature *csig = [cls methodSignatureForSelector:NSSelectorFromString(@"wtProbeUnknownClass")];
		NSMethodSignature *isig = [inst methodSignatureForSelector:NSSelectorFromString(@"wtProbeUnknownInst:")];
		if (!csig || [csig numberOfArguments] != 2 || strcmp([csig methodReturnType], "@") != 0 ||
		    !isig || [isig numberOfArguments] != 3 || strcmp([isig methodReturnType], "@") != 0 ||
		    strcmp([isig getArgumentTypeAtIndex:2], "@") != 0) {
			fprintf(stderr, "FAIL class %s stub signature fallback\n", cn); ++f;
		}
	} @catch (NSException *e) {
		fprintf(stderr, "FAIL class %s sig threw %s: %s\n",
			cn, [[e name] UTF8String], [e reason] ? [[e reason] UTF8String] : "");
		++f;
	}

	sfd = -1; pfd[0] = pfd[1] = -1;
	if (cap_begin(&sfd, pfd) != 0) {
		fprintf(stderr, "FAIL class %s cap_begin forward\n", cn);
		[nsobj release]; [inst release];
		return f + 1;
	}
	id cr = nil, ir = nil;
	@try {
		cr = [cls performSelector:NSSelectorFromString(@"wtProbeUnknownClass")];
		ir = [inst performSelector:NSSelectorFromString(@"wtProbeUnknownInst")];
	} @catch (NSException *e) {
		err = [[NSString stringWithFormat:@"%@: %@", [e name], [e reason] ?: @""] retain];
	}
	erc = cap_end(sfd, pfd, buf, sizeof(buf));
	if (err || erc != 0 || cr != nil || ir != nil ||
	    !strstr(buf, "Stub called:") || !strstr(buf, "wtProbeUnknownClass") ||
	    !strstr(buf, "wtProbeUnknownInst")) {
		fprintf(stderr, "FAIL class %s forward (erc=%d err=%s stderr=%s)\n",
			cn, erc, err ? [err UTF8String] : "none", buf);
		[err release]; err = nil; ++f;
	}
	[nsobj release]; [inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		int f = 0;
		Dl_info fw;
		memset(&fw, 0, sizeof(fw));
		if (dladdr((const void *)&BaseResponseKey, &fw) == 0 ||
		    !fw.dli_fname || !ends_with(fw.dli_fname, "/WritingTools") || !fw.dli_fbase) {
			fprintf(stderr, "FAIL dladdr BaseResponseKey (fname=%s)\n",
				fw.dli_fname ? fw.dli_fname : "NULL");
			return 1;
		}
		f += check_macho(fw.dli_fbase);

		(void)dlerror();
		void *h = dlopen(fw.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		const char *dlerr = dlerror();
		if (!h || dlerr) {
			fprintf(stderr, "FAIL dlopen WritingTools: %s\n", dlerr ? dlerr : "NULL");
			return 1;
		}

		const struct { const char *sym; NSString * const *addr; NSString *exp; } kStrings[] = {
			{ "BaseResponseKey", &BaseResponseKey, @"BaseResponseKey" },
			{ "InputContextHistoryKey", &InputContextHistoryKey, @"InputContextHistoryKey" },
			{ "SelectedEntryKey", &SelectedEntryKey, @"SelectedEntryKey" },
			{ "WTWritingToolsPreservedAttributeName", &WTWritingToolsPreservedAttributeName, @"WTWritingToolsPreserved" },
		};
		for (size_t i = 0; i < sizeof(kStrings) / sizeof(kStrings[0]); ++i) {
			@try {
				NSString * const *p = (NSString * const *)dlsym(h, kStrings[i].sym);
				if (!kStrings[i].addr || !*kStrings[i].addr ||
				    ![*kStrings[i].addr isKindOfClass:[NSString class]] ||
				    ![*kStrings[i].addr isEqualToString:kStrings[i].exp] ||
				    p != kStrings[i].addr || *p != *kStrings[i].addr) {
					fprintf(stderr, "FAIL string %s\n", kStrings[i].sym); ++f;
				} else f += check_sym(p, fw.dli_fbase, kStrings[i].sym);
			} @catch (NSException *e) {
				fprintf(stderr, "FAIL string %s threw %s: %s\n", kStrings[i].sym,
					[[e name] UTF8String], [e reason] ? [[e reason] UTF8String] : "");
				++f;
			}
		}

		/* GUESS: assert placeholder stub version values (exact reference values unrecorded). */
		const double *vnum = (const double *)dlsym(h, "WritingToolsVersionNumber");
		const unsigned char *vstr = (const unsigned char *)dlsym(h, "WritingToolsVersionString");
		if (!vnum || vnum != &WritingToolsVersionNumber || *vnum != 1.0) {
			fprintf(stderr, "FAIL WritingToolsVersionNumber\n"); ++f;
		} else f += check_sym(vnum, fw.dli_fbase, "WritingToolsVersionNumber");
		if (!vstr || vstr != WritingToolsVersionString || strcmp((const char *)vstr, "1.0.0") != 0) {
			fprintf(stderr, "FAIL WritingToolsVersionString\n"); ++f;
		} else f += check_sym(vstr, fw.dli_fbase, "WritingToolsVersionString");

		const struct { Class cls; NSString *name; } kClasses[] = {
			{ [WTAvailability class], @"WTAvailability" },
			{ [WTBSCompatibleAttributedString class], @"WTBSCompatibleAttributedString" },
			{ [WTContext class], @"WTContext" },
			{ [WTSession class], @"WTSession" },
			{ [WTSmartReplyConfiguration class], @"WTSmartReplyConfiguration" },
			{ [WTTextSuggestion class], @"WTTextSuggestion" },
		};
		for (size_t i = 0; i < sizeof(kClasses) / sizeof(kClasses[0]); ++i)
			f += check_cls(h, fw.dli_fbase, kClasses[i].cls, kClasses[i].name);

		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL WritingTools: %d failure(s)\n", f); return 1; }
		printf("PASS WritingTools: Darling stub contract ok\n");
		return 0;
	}
}
