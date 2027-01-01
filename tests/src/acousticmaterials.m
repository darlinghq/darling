// CFLAGS: -Isrc/private-frameworks/AcousticMaterials/include -framework Foundation -F/System/Library/PrivateFrameworks -framework AcousticMaterials -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for AcousticMaterials.framework (MRC, Rung 6,
   NOT macOS acoustic material lookup or database I/O semantics). */

#import <AcousticMaterials/AcousticMaterials.h>
#include <dlfcn.h>
#include <errno.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef void *(*am_stub_fn_t)(void);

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

static int check_dladdr_sym(const void *addr, const void *fw_base, const char *sym)
{
	Dl_info di;
	memset(&di, 0, sizeof(di));
	if (addr == NULL || dladdr(addr, &di) == 0 || di.dli_fbase != fw_base) {
		printf("FAIL dladdr image %s\n", sym);
		return 1;
	}
	if (di.dli_sname == NULL || strcmp(di.dli_sname, sym) != 0) {
		printf("FAIL dladdr sname %s (got %s)\n", sym, di.dli_sname ? di.dli_sname : "NULL");
		return 1;
	}
	return 0;
}

static int check_str(void *h, const void *fw_base, const char *sym,
		     NSString * const *addr, NSString *exp)
{
	NSString * const *p = (NSString * const *)dlsym(h, sym);
	if (addr == NULL || *addr == nil || ![*addr isEqualToString:exp] ||
	    p != addr || *p != *addr) {
		printf("FAIL string %s\n", sym);
		return 1;
	}
	return check_dladdr_sym(p, fw_base, sym);
}

static int check_stub_fn(void *h, const void *fw_base, const char *sym,
			 const void *direct_addr)
{
	int f = 0;
	const void *p = dlsym(h, sym);
	if (p == NULL || p != direct_addr) {
		printf("FAIL stub fn %s lookup/identity\n", sym);
		return 1;
	}
	f += check_dladdr_sym(p, fw_base, sym);

	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[512];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL stub fn %s stderr capture setup\n", sym);
		return f + 1;
	}
	am_stub_fn_t fn = (am_stub_fn_t)p;
	errno = EIO;
	void *ret = fn();
	int after_errno = errno;
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0) {
		printf("FAIL stub fn %s stderr capture end\n", sym);
		return f + 1;
	}
	if (ret != NULL) {
		printf("FAIL stub fn %s returned non-NULL %p\n", sym, ret);
		++f;
	}
	if (after_errno != EIO) {
		printf("FAIL stub fn %s clobbered errno (%d != %d)\n", sym, after_errno, EIO);
		++f;
	}
	if (strstr(buf, sym) == NULL) {
		printf("FAIL stub fn %s missing stderr diagnostic\n", sym);
		++f;
	}
	return f;
}

static int check_global_ptr(void *h, const void *fw_base, const char *sym,
			    void * const *direct_addr)
{
	void * const *p = (void * const *)dlsym(h, sym);
	if (p == NULL || p != direct_addr) {
		printf("FAIL global %s lookup/identity\n", sym);
		return 1;
	}
	if (*p != NULL) {
		printf("FAIL global %s not zero-initialized (%p)\n", sym, *p);
		return 1;
	}
	return check_dladdr_sym(p, fw_base, sym);
}

static int sig_eq(NSMethodSignature *a, NSMethodSignature *b)
{
	if (a == nil || b == nil) return 0;
	if ([a numberOfArguments] != [b numberOfArguments]) return 0;
	if (strcmp([a methodReturnType], [b methodReturnType]) != 0) return 0;
	for (NSUInteger i = 0; i < [a numberOfArguments]; ++i) {
		if (strcmp([a getArgumentTypeAtIndex:i], [b getArgumentTypeAtIndex:i]) != 0)
			return 0;
	}
	return 1;
}

static int check_cls(void *h, const void *fw_base, Class cls, NSString *name)
{
	int f = 0;
	const char *cn = [name UTF8String];
	char cs[128], ms[128];
	snprintf(cs, sizeof(cs), "OBJC_CLASS_$_%s", cn);
	snprintf(ms, sizeof(ms), "OBJC_METACLASS_$_%s", cn);
	void *cp = dlsym(h, cs);
	void *mp = dlsym(h, ms);
	if (cls == Nil || NSClassFromString(name) != cls ||
	    (Class)cp != cls || (Class)mp != object_getClass(cls) ||
	    class_getSuperclass(cls) != [NSObject class]) {
		printf("FAIL class %s lookup/super\n", cn);
		return 1;
	}
	f += check_dladdr_sym(cp, fw_base, cs);
	f += check_dladdr_sym(mp, fw_base, ms);

	unsigned int ivar_count = 0;
	Ivar *ivars = class_copyIvarList(cls, &ivar_count);
	if (ivars != NULL) free(ivars);
	if (ivar_count != 0) {
		printf("FAIL class %s unexpected ivar_count=%u\n", cn, ivar_count);
		++f;
	}

	id base = [[NSObject alloc] init];
	id inst = [[cls alloc] init];
	if (base == nil || inst == nil) {
		[base release];
		[inst release];
		printf("FAIL class %s alloc/init\n", cn);
		return f + 1;
	}

	int sfd = -1, pfd[2] = { -1, -1 };
	char buf[1024];
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s preserved stderr capture setup\n", cn);
		[base release];
		[inst release];
		return f + 1;
	}
	int preserved_ok =
		sig_eq([cls methodSignatureForSelector:@selector(hash)],
		       [NSObject methodSignatureForSelector:@selector(hash)]) &&
		sig_eq([cls methodSignatureForSelector:@selector(isEqual:)],
		       [NSObject methodSignatureForSelector:@selector(isEqual:)]) &&
		sig_eq([inst methodSignatureForSelector:@selector(hash)],
		       [base methodSignatureForSelector:@selector(hash)]) &&
		sig_eq([inst methodSignatureForSelector:@selector(isEqual:)],
		       [base methodSignatureForSelector:@selector(isEqual:)]) &&
		[inst isEqual:inst] &&
		![inst isEqual:base] &&
		([inst hash] == [inst hash]);
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    !preserved_ok || buf[0] != '\0') {
		printf("FAIL class %s NSObject preserved selectors\n", cn);
		++f;
	}

	NSMethodSignature *csig = [cls methodSignatureForSelector:NSSelectorFromString(@"amProbeUnknownClass")];
	NSMethodSignature *isig = [inst methodSignatureForSelector:NSSelectorFromString(@"amProbeUnknownInst:")];
	if (csig == nil || [csig numberOfArguments] != 2 || strcmp([csig methodReturnType], "@") != 0 ||
	    isig == nil || [isig numberOfArguments] != 3 || strcmp([isig methodReturnType], "@") != 0 ||
	    strcmp([isig getArgumentTypeAtIndex:2], "@") != 0) {
		printf("FAIL class %s stub signature fallback\n", cn);
		++f;
	}

	sfd = -1;
	pfd[0] = pfd[1] = -1;
	if (capture_stderr_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s forwarding stderr capture setup\n", cn);
		[base release];
		[inst release];
		return f + 1;
	}
	id cr = nil, ir = nil;
	@try {
		cr = [cls performSelector:NSSelectorFromString(@"amProbeUnknownClass")];
		ir = [inst performSelector:NSSelectorFromString(@"amProbeUnknownInst")];
	} @catch (NSException *e) {
		(void)capture_stderr_end(sfd, pfd, buf, sizeof(buf));
		printf("FAIL class %s threw %s\n", cn, [[e name] UTF8String]);
		[base release];
		[inst release];
		return f + 1;
	}
	if (capture_stderr_end(sfd, pfd, buf, sizeof(buf)) != 0 ||
	    cr != nil || ir != nil ||
	    strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, "amProbeUnknownClass") == NULL ||
	    strstr(buf, "amProbeUnknownInst") == NULL) {
		printf("FAIL class %s forwarding\n", cn);
		++f;
	}
	[base release];
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		int f = 0;
		Dl_info fw;
		memset(&fw, 0, sizeof(fw));
		if (dladdr((const void *)[AMDatabase class], &fw) == 0 || fw.dli_fname == NULL) {
			printf("FAIL dladdr AMDatabase\n");
			return 1;
		}
		(void)dlerror();
		void *h = dlopen(fw.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (h == NULL || dlerror() != NULL) {
			printf("FAIL dlopen AcousticMaterials.framework\n");
			return 1;
		}

		f += check_str(h, fw.dli_fbase, "AMAcousticParameterTypeAbsorption",
			       &AMAcousticParameterTypeAbsorption, @"acoustic absorption");
		f += check_str(h, fw.dli_fbase, "AMAcousticParameterTypeScattering",
			       &AMAcousticParameterTypeScattering, @"acoustic scattering");
		f += check_str(h, fw.dli_fbase, "AMAcousticParameterTypeSoundReductionIndex",
			       &AMAcousticParameterTypeSoundReductionIndex, @"acoustic sound reduction index");
		f += check_str(h, fw.dli_fbase, "AMErrorDomain",
			       &AMErrorDomain, @"com.apple.acousticmaterials.ErrorDomain");
		f += check_str(h, fw.dli_fbase, "AMSemanticTypeGeoLocation",
			       &AMSemanticTypeGeoLocation, @"geo location");
		f += check_str(h, fw.dli_fbase, "AMSemanticTypeObject",
			       &AMSemanticTypeObject, @"object");
		f += check_str(h, fw.dli_fbase, "AMSemanticTypeObjectARMeshClassificationID",
			       &AMSemanticTypeObjectARMeshClassificationID, @"ARMeshClassification");
		f += check_str(h, fw.dli_fbase, "AMSemanticTypeObjectAttribute",
			       &AMSemanticTypeObjectAttribute, @"object attribute");
		f += check_str(h, fw.dli_fbase, "AMSemanticTypeScene",
			       &AMSemanticTypeScene, @"scene");
		f += check_str(h, fw.dli_fbase, "AMSemanticTypeVisualMaterial",
			       &AMSemanticTypeVisualMaterial, @"visual material");
		f += check_str(h, fw.dli_fbase, "AMSemanticTypeVisualMaterialARMeshMaterialID",
			       &AMSemanticTypeVisualMaterialARMeshMaterialID, @"ARMeshMaterial");
		f += check_str(h, fw.dli_fbase, "DBIOErrorDomain",
			       &DBIOErrorDomain, @"com.apple.databaseIO.ErrorDomain");

		const double *vnum = (const double *)dlsym(h, "AcousticMaterialsVersionNumber");
		const unsigned char *vstr = (const unsigned char *)dlsym(h, "AcousticMaterialsVersionString");
		if (vnum == NULL || vnum != &AcousticMaterialsVersionNumber) {
			printf("FAIL AcousticMaterialsVersionNumber lookup/identity\n");
			++f;
		} else {
			volatile double v = *vnum;
			(void)v;
			f += check_dladdr_sym(vnum, fw.dli_fbase, "AcousticMaterialsVersionNumber");
		}
		if (vstr == NULL || vstr != AcousticMaterialsVersionString) {
			printf("FAIL AcousticMaterialsVersionString lookup/identity\n");
			++f;
		} else {
			volatile unsigned char c = vstr[0];
			(void)c;
			f += check_dladdr_sym(vstr, fw.dli_fbase, "AcousticMaterialsVersionString");
		}

		f += check_stub_fn(h, fw.dli_fbase, "DBIOCloseDatabase", (const void *)&DBIOCloseDatabase);
		f += check_stub_fn(h, fw.dli_fbase, "DBIODatabaseValidatedWithoutError", (const void *)&DBIODatabaseValidatedWithoutError);
		f += check_stub_fn(h, fw.dli_fbase, "DBIOFetchDatabaseResults", (const void *)&DBIOFetchDatabaseResults);
		f += check_stub_fn(h, fw.dli_fbase, "DBIOFetchDatabaseResultsExt", (const void *)&DBIOFetchDatabaseResultsExt);
		f += check_stub_fn(h, fw.dli_fbase, "DBIOOpenDatabaseFromURL", (const void *)&DBIOOpenDatabaseFromURL);
		f += check_stub_fn(h, fw.dli_fbase, "clampArrayValues", (const void *)&clampArrayValues);
		f += check_stub_fn(h, fw.dli_fbase, "decimalValuesFromCSV", (const void *)&decimalValuesFromCSV);
		f += check_stub_fn(h, fw.dli_fbase, "integerValuesFromCSV", (const void *)&integerValuesFromCSV);
		f += check_stub_fn(h, fw.dli_fbase, "valueIsBetween", (const void *)&valueIsBetween);
		f += check_stub_fn(h, fw.dli_fbase, "_ZeqRK13semantic_pairS1_", (const void *)&am_stub_semantic_pair_eq);

		f += check_global_ptr(h, fw.dli_fbase, "SemanticsTableCached", &SemanticsTableCached);
		f += check_global_ptr(h, fw.dli_fbase, "_dbPtr", &_dbPtr);
		f += check_global_ptr(h, fw.dli_fbase, "_defaultMaterial", &_defaultMaterial);
		f += check_global_ptr(h, fw.dli_fbase, "_parameterFilter", &_parameterFilter);

		f += check_cls(h, fw.dli_fbase, [AMAbsorption class], @"AMAbsorption");
		f += check_cls(h, fw.dli_fbase, [AMDatabase class], @"AMDatabase");
		f += check_cls(h, fw.dli_fbase, [AMScattering class], @"AMScattering");
		f += check_cls(h, fw.dli_fbase, [AMSoundReductionIndex class], @"AMSoundReductionIndex");
		f += check_cls(h, fw.dli_fbase, [SemanticsTable class], @"SemanticsTable");

		dlclose(h);
		if (f != 0) {
			printf("FAIL AcousticMaterials: %d failure(s)\n", f);
			return 1;
		}
		printf("PASS AcousticMaterials: Darling stub contract ok (Rung 6, NOT macOS semantics)\n");
		return 0;
	}
}
