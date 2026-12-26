// CFLAGS: -framework CoreFoundation
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Contract test for AutoLoop.framework: Mach-O checks, 21 constants, 52 stubs. */

#include <CoreFoundation/CoreFoundation.h>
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
#include <sys/stat.h>
#include <unistd.h>

#define EXPECT_VER 0x00010000u
#define EXPECT_EXPORTS 73u

static const char kDefaultPath[] =
	"/System/Library/PrivateFrameworks/AutoLoop.framework/Versions/A/AutoLoop";

struct cfstr_expect { const char *sym, *value; };

static const struct cfstr_expect kConstants[] = {
	{"AUTOLOOP_LAR_KEY_ERROR", "ErrorCode"},
	{"AUTOLOOP_LAR_KEY_FRAMETRANSFORM_GAPBRIDGE", "gapBridge"},
	{"AUTOLOOP_LAR_KEY_FRAMETRANSFORM_HOMOGRAPHY", "homography"},
	{"AUTOLOOP_LAR_KEY_FRAMETRANSFORM_RAWTIME", "rawTime"},
	{"AUTOLOOP_LAR_KEY_MIN_VERSION", "MinVersion"},
	{"AUTOLOOP_LAR_KEY_NORMSTABILIZE", "NormStabilizeInstructions"},
	{"AUTOLOOP_LAR_KEY_NORMSTAB_FRAMEDUR", "outputFrameDur"},
	{"AUTOLOOP_LAR_KEY_NORMSTAB_FRAMEINSTRUCTIONS", "frameInstructions"},
	{"AUTOLOOP_LAR_KEY_NORMSTAB_STABCROP", "stabCropRect"},
	{"AUTOLOOP_LAR_KEY_NORMSTAB_STABRESULT", "stabilizeResult"},
	{"AUTOLOOP_LAR_KEY_PARAMS", "Params"},
	{"AUTOLOOP_LAR_KEY_PARAM_ENERGY", "loopEnergy"},
	{"AUTOLOOP_LAR_KEY_PARAM_FADE", "loopFadeLen"},
	{"AUTOLOOP_LAR_KEY_PARAM_FLAVOR", "loopFlavor"},
	{"AUTOLOOP_LAR_KEY_PARAM_PERIOD", "loopPeriod"},
	{"AUTOLOOP_LAR_KEY_PARAM_START", "loopStart"},
	{"AUTOLOOP_LAR_KEY_VERSION", "Version"},
	{"AUTOLOOP_LA_FLAVOR_AUTOLOOP", "AutoLoop"},
	{"AUTOLOOP_LA_FLAVOR_BOUNCE", "Bounce"},
	{"AUTOLOOP_LA_FLAVOR_LONGEXP", "LongExposure"},
	{"AUTOLOOP_LA_FLAVOR_NORMSTABILIZE", "Stabilize"},
};

static const char *const kStubs[] = {
	"alGatingResultsDestroy", "alGetFadeDuration", "alGetLoopPeriod", "alGetLoopStart",
	"alGetNumerOfFrames", "alInterpolateMetadataForGap", "alLoopRecipeDestroy",
	"alLoopRecipeFromDictionary", "alLoopRecipeToDict", "alRender",
	"alStabilizeParamsDestroy", "alStabilizeParamsFromDictionary", "alStabilizeParamsToDict",
	"autoloopErrorCodeToString", "autoloopSettingsDestroy",
	"autoloopSettingsSetDisableStabilizationGPU", "autoloopSettingsSetGating",
	"autoloopSettingsSetGatingFeaturesProviderCallback", "autoloopSettingsSetLongerBounce",
	"autoloopSettingsSetOptimizeForMemoryUse", "autoloopSettingsSetPointOfInterestAndTrim",
	"autoloopSettingsSetRecipeProviderCallback", "buildLoopRecipeDictFromLiveAnalysisDict",
	"createAutoLoopSettingsForAsset", "createBundleDefaultGatingClassifierURL",
	"createGIFFromVideo", "createGatingDetailString", "create_default_internal_autoloopSettings",
	"extractGatingDecision", "extractGatingResult", "getFlavor",
	"getGatingOptionFlagsForDiagnostics", "getGatingOptionFlagsForSuggestions", "getGatingResult",
	"getMinimumSafeInputDuration", "get_autoloopSettings_forAsset", "get_default_autoloopSettings",
	"liveAnalysisResultCopyRecipe", "liveAnalysisResultDestroy", "liveAnalysisResultFromDictionary",
	"liveAnalysisResultToDictionary", "renderGIF", "renderStabilizedVideo",
	"runAutoLoopPipeline", "runAutoLoopRender", "runAutoLoopStabilize", "runLiveAnalysisPipeline",
	"runPingPongRender", "validateAutoLoopSettings", "validateInputVideoAndGetDuration",
	"validateLiveAnalysisDictionaryFormatAndVersion", "validateLiveAnalysisDictionaryVersion",
};

static uint32_t read_be32(const void *p)
{
	const unsigned char *b = (const unsigned char *)p;
	return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
	       ((uint32_t)b[2] << 8) | (uint32_t)b[3];
}

static int pread_exact(int fd, void *buf, size_t len, uint64_t off)
{
	unsigned char *dst = (unsigned char *)buf;
	size_t done = 0;

	if (off > (uint64_t)INT64_MAX) { errno = EINVAL; return -1; }
	while (done < len) {
		ssize_t n = pread(fd, dst + done, len - done, (off_t)(off + done));
		if (n <= 0) {
			if (n < 0 && errno == EINTR) continue;
			if (n == 0) errno = EIO;
			return -1;
		}
		done += (size_t)n;
	}
	return 0;
}

static int has_suffix(const char *s, const char *suf)
{
	size_t sl = strlen(s), fl = strlen(suf);
	return sl >= fl && strcmp(s + sl - fl, suf) == 0;
}

static int select_slice(int fd, uint64_t fsz, cpu_type_t want_cpu,
                        cpu_subtype_t want_sub, uint64_t *out_base, uint64_t *out_size)
{
	uint32_t magic = 0;
	if (fsz < sizeof(magic) || pread_exact(fd, &magic, sizeof(magic), 0) != 0)
		return -1;
	if (magic == MH_MAGIC_64) {
		struct mach_header_64 hdr;
		if (fsz < sizeof(hdr) || pread_exact(fd, &hdr, sizeof(hdr), 0) != 0 ||
		    hdr.cputype != want_cpu ||
		    (hdr.cpusubtype & ~CPU_SUBTYPE_MASK) != (want_sub & ~CPU_SUBTYPE_MASK))
			return -1;
		*out_base = 0; *out_size = fsz; return 0;
	}
	if (magic != FAT_CIGAM || fsz < sizeof(struct fat_header)) return -1;
	struct fat_header fh;
	if (pread_exact(fd, &fh, sizeof(fh), 0) != 0) return -1;
	uint32_t nfat = read_be32(&fh.nfat_arch);
	if (nfat == 0 || nfat > (fsz - sizeof(fh)) / sizeof(struct fat_arch)) return -1;
	for (uint32_t i = 0; i < nfat; i++) {
		struct fat_arch fa;
		if (pread_exact(fd, &fa, sizeof(fa), sizeof(fh) + (uint64_t)i * sizeof(fa)) != 0)
			return -1;
		cpu_type_t cpu = (cpu_type_t)read_be32(&fa.cputype);
		cpu_subtype_t sub = (cpu_subtype_t)read_be32(&fa.cpusubtype);
		uint32_t off = read_be32(&fa.offset), sz = read_be32(&fa.size);
		if (off > fsz || sz > fsz - off || sz < sizeof(struct mach_header_64)) return -1;
		if (cpu == want_cpu && (sub & ~CPU_SUBTYPE_MASK) == (want_sub & ~CPU_SUBTYPE_MASK)) {
			*out_base = off; *out_size = sz; return 0;
		}
	}
	return -1;
}

static int parse_dylib_cmd(const unsigned char *buf, uint32_t cmdsize,
                           const char **name, uint32_t *compat, uint32_t *curr)
{
	int ok = (cmdsize >= sizeof(struct dylib_command));
	if (!ok) return -1;
	const struct dylib_command *dc = (const struct dylib_command *)buf;
	uint32_t noff = dc->dylib.name.offset;
	ok = (noff >= sizeof(struct dylib_command) && noff < cmdsize &&
	      memchr(buf + noff, '\0', cmdsize - noff) != NULL);
	if (!ok) return -1;
	*name = (const char *)(buf + noff);
	*compat = dc->dylib.compatibility_version;
	*curr = dc->dylib.current_version;
	return 0;
}

static int match_export(const char *macho_name)
{
	const size_t nc = sizeof(kConstants) / sizeof(kConstants[0]);
	const size_t ns = sizeof(kStubs) / sizeof(kStubs[0]);
	if (macho_name[0] != '_') return -1;
	for (size_t i = 0; i < nc; i++)
		if (strcmp(macho_name + 1, kConstants[i].sym) == 0) return (int)i;
	for (size_t i = 0; i < ns; i++)
		if (strcmp(macho_name + 1, kStubs[i]) == 0) return (int)(nc + i);
	return -1;
}

static int check_exports(int fd, uint64_t base, uint64_t ssz,
                         uint32_t symoff, uint32_t nsyms, uint32_t stroff,
                         uint32_t strsize, uint32_t iext, uint32_t next)
{
	if (next != EXPECT_EXPORTS) {
		fprintf(stderr, "FAIL: nextdefsym=%u expected=%u\n", next, EXPECT_EXPORTS);
		return -1;
	}
	if (iext > nsyms || next > nsyms - iext || strsize == 0 ||
	    nsyms > ssz / sizeof(struct nlist_64) || symoff > ssz ||
	    (uint64_t)nsyms * sizeof(struct nlist_64) > ssz - symoff ||
	    stroff > ssz || strsize > ssz - stroff) {
		fprintf(stderr, "FAIL: symtab/strtab bounds invalid\n");
		return -1;
	}
	struct nlist_64 *syms = malloc((size_t)next * sizeof(*syms));
	char *strtab = malloc(strsize);
	int rc = -1;
	if (!syms || !strtab) goto out;
	if (pread_exact(fd, syms, (size_t)next * sizeof(*syms),
	                base + symoff + (uint64_t)iext * sizeof(*syms)) != 0 ||
	    pread_exact(fd, strtab, strsize, base + stroff) != 0) {
		fprintf(stderr, "FAIL: cannot read symtab/strtab\n");
		goto out;
	}
	unsigned char seen[EXPECT_EXPORTS];
	memset(seen, 0, sizeof(seen));
	for (uint32_t i = 0; i < next; i++) {
		uint32_t strx = syms[i].n_un.n_strx;
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT) ||
		    strx >= strsize || memchr(strtab + strx, '\0', strsize - strx) == NULL) {
			fprintf(stderr, "FAIL: export[%u] bad n_type=0x%02x strx=%u\n",
			        i, syms[i].n_type, strx);
			goto out;
		}
		int idx = match_export(strtab + strx);
		if (idx < 0 || seen[idx]) {
			fprintf(stderr, "FAIL: bad/dup export %s\n", strtab + strx);
			goto out;
		}
		seen[idx] = 1;
	}
	for (size_t i = 0; i < EXPECT_EXPORTS; i++)
		if (!seen[i]) { fprintf(stderr, "FAIL: missing export #%zu\n", i); goto out; }
	rc = 0;
out:
	free(syms);
	free(strtab);
	return rc;
}

static int check_macho(int fd, uint64_t base, uint64_t ssz)
{
	struct mach_header_64 hdr;
	if (ssz < sizeof(hdr) || pread_exact(fd, &hdr, sizeof(hdr), base) != 0 ||
	    hdr.magic != MH_MAGIC_64 || hdr.filetype != MH_DYLIB ||
	    hdr.sizeofcmds == 0 || hdr.sizeofcmds > ssz - sizeof(hdr)) {
		fprintf(stderr, "FAIL: invalid mach_header_64 (ssz=%llu)\n", (unsigned long long)ssz);
		return -1;
	}
	unsigned char *cmds = malloc(hdr.sizeofcmds);
	if (!cmds) return -1;
	if (pread_exact(fd, cmds, hdr.sizeofcmds, base + sizeof(hdr)) != 0) { free(cmds); return -1; }
	uint32_t off = 0, symoff = 0, nsyms = 0, stroff = 0, strsize = 0, iext = 0, next = 0;
	int id_c = 0, load_c = 0, cf_c = 0, sys_c = 0, dy_c = 0, st_c = 0, sig_c = 0, rc = -1;
	for (uint32_t i = 0; i < hdr.ncmds; i++) {
		if (hdr.sizeofcmds - off < sizeof(struct load_command)) {
			fprintf(stderr, "FAIL: load cmd #%u truncated at off=%u/%u\n", i, off, hdr.sizeofcmds);
			goto out;
		}
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) ||
		    (lc->cmdsize & 7u) != 0 || lc->cmdsize > hdr.sizeofcmds - off) {
			fprintf(stderr, "FAIL: load cmd #%u (0x%x) bad cmdsize=%u\n", i, lc->cmd, lc->cmdsize);
			goto out;
		}
		const char *name = NULL;
		uint32_t compat = 0, curr = 0;
		switch (lc->cmd) {
		case LC_ID_DYLIB:
			if (parse_dylib_cmd(cmds + off, lc->cmdsize, &name, &compat, &curr) != 0 ||
			    id_c != 0 || compat != EXPECT_VER || curr != EXPECT_VER ||
			    !has_suffix(name, "/AutoLoop")) goto bad_cmd;
			id_c++; break;
		case LC_LOAD_DYLIB:
			if (parse_dylib_cmd(cmds + off, lc->cmdsize, &name, &compat, &curr) != 0) goto bad_cmd;
			load_c++;
			if (strstr(name, "/CoreFoundation.framework/") != NULL) cf_c++;
			else if (strcmp(name, "libSystem.B.dylib") == 0 ||
			         has_suffix(name, "/libSystem.B.dylib")) sys_c++;
			else goto bad_cmd;
			break;
		case LC_LOAD_WEAK_DYLIB: case LC_REEXPORT_DYLIB:
		case LC_LOAD_UPWARD_DYLIB: case LC_LAZY_LOAD_DYLIB:
			goto bad_cmd;
		case LC_DYSYMTAB:
			if (lc->cmdsize < sizeof(struct dysymtab_command) || dy_c != 0) goto bad_cmd;
			iext = ((const struct dysymtab_command *)lc)->iextdefsym;
			next = ((const struct dysymtab_command *)lc)->nextdefsym;
			dy_c++; break;
		case LC_SYMTAB:
			if (lc->cmdsize < sizeof(struct symtab_command) || st_c != 0) goto bad_cmd;
			symoff = ((const struct symtab_command *)lc)->symoff;
			nsyms = ((const struct symtab_command *)lc)->nsyms;
			stroff = ((const struct symtab_command *)lc)->stroff;
			strsize = ((const struct symtab_command *)lc)->strsize;
			st_c++; break;
		case LC_CODE_SIGNATURE: {
			if (lc->cmdsize < sizeof(struct linkedit_data_command)) goto bad_cmd;
			const struct linkedit_data_command *ld = (const struct linkedit_data_command *)lc;
			if (ld->dataoff > ssz || ld->datasize > ssz - ld->dataoff || ld->datasize == 0) goto bad_cmd;
			sig_c++; break;
		}
		default: break;
		}
		off += lc->cmdsize;
		continue;
	bad_cmd:
		fprintf(stderr, "FAIL: load cmd #%u (0x%x) rejected\n", i, lc->cmd);
		goto out;
	}
	if (off != hdr.sizeofcmds || id_c != 1 || load_c != 2 || cf_c != 1 || sys_c != 1 ||
	    dy_c != 1 || st_c != 1 || sig_c < 1) {
		fprintf(stderr, "FAIL: Mach-O counts off=%u/%u id=%d load=%d cf=%d sys=%d dy=%d st=%d sig=%d\n",
		        off, hdr.sizeofcmds, id_c, load_c, cf_c, sys_c, dy_c, st_c, sig_c);
		goto out;
	}
	if (check_exports(fd, base, ssz, symoff, nsyms, stroff, strsize, iext, next) == 0)
		rc = 0;
out:
	free(cmds);
	return rc;
}

static const struct mach_header_64 *find_loaded_image(const char *path)
{
	for (uint32_t i = 0; i < _dyld_image_count(); i++) {
		const char *name = _dyld_get_image_name(i);
		if (name && strcmp(name, path) == 0)
			return (const struct mach_header_64 *)_dyld_get_image_header(i);
	}
	return NULL;
}

static void *lookup_sym(void *handle, const char *name, int *failures)
{
	(void)dlerror();
	void *sym = dlsym(handle, name);
	const char *err = dlerror();
	if (err != NULL || sym == NULL) {
		fprintf(stderr, "FAIL: dlsym(%s): %s\n", name, err ? err : "NULL");
		(*failures)++;
		return NULL;
	}
	return sym;
}

int main(int argc, char **argv)
{
	const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : kDefaultPath;
	int failures = 0;

	(void)dlerror();
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (!handle) {
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, dlerror());
		return 1;
	}
	const struct mach_header_64 *loaded = find_loaded_image(path);
	if (!loaded) {
		fprintf(stderr, "FAIL: image not found in dyld list: %s\n", path);
		dlclose(handle);
		return 1;
	}
	int fd = open(path, O_RDONLY);
	if (fd < 0) {
		int saved = errno;
		fprintf(stderr, "FAIL: cannot open %s: %s\n", path, strerror(saved));
		dlclose(handle);
		return 1;
	}
	struct stat st;
	if (fstat(fd, &st) != 0 || st.st_size < 0) {
		int saved = errno;
		close(fd);
		fprintf(stderr, "FAIL: fstat(%s): %s\n", path, strerror(saved));
		dlclose(handle);
		return 1;
	}
	uint64_t base = 0, ssz = 0;
	errno = 0;
	if (select_slice(fd, (uint64_t)st.st_size, loaded->cputype, loaded->cpusubtype,
	                 &base, &ssz) != 0 || check_macho(fd, base, ssz) != 0) {
		int saved = errno;
		close(fd);
		fprintf(stderr, "FAIL: Mach-O checks failed for %s%s%s\n", path,
		        saved ? ": " : "", saved ? strerror(saved) : "");
		dlclose(handle);
		return 1;
	}
	close(fd);

	for (size_t i = 0; i < sizeof(kConstants) / sizeof(kConstants[0]); i++) {
		void *sym = lookup_sym(handle, kConstants[i].sym, &failures);
		if (!sym) continue;
		CFStringRef val = NULL;
		memcpy(&val, sym, sizeof(val));
		char buf[64];
		size_t wlen = strlen(kConstants[i].value);
		if (!val || wlen + 1 > sizeof(buf) || CFStringGetLength(val) != (CFIndex)wlen ||
		    !CFStringGetCString(val, buf, (CFIndex)sizeof(buf), kCFStringEncodingUTF8) ||
		    strlen(buf) != wlen || memcmp(buf, kConstants[i].value, wlen) != 0) {
			fprintf(stderr, "FAIL: %s value mismatch\n", kConstants[i].sym);
			failures++;
		}
	}
	for (size_t i = 0; i < sizeof(kStubs) / sizeof(kStubs[0]); i++) {
		void *sym = lookup_sym(handle, kStubs[i], &failures);
		if (!sym) continue;
		intptr_t (*fn)(void) = NULL;
		memcpy(&fn, &sym, sizeof(fn));
		if (fn() != 0) {
			fprintf(stderr, "FAIL: %s() returned non-zero\n", kStubs[i]);
			failures++;
		}
	}
	if (dlclose(handle) != 0) {
		fprintf(stderr, "FAIL: dlclose(%s)\n", path);
		failures++;
	}
	if (failures != 0) return 1;
	printf("PASS: autoloop_test\n");
	return 0;
}
