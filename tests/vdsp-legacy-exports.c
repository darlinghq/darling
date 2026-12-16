// Copyright (C) 2026 Darling Developers
//
// libvDSP must export, in its i386 slice, the 122 legacy (un-prefixed) names that
// Apple's vecLib/vDSP_translate.h turns the vDSP_ names into: for a 32-bit build,
// vDSP.h includes that header, "#define vDSP_fft3_zop fft3_zop" and the like apply,
// and the program ends up importing fft3_zop. macOS exports those names only in the
// i386 slice of libvDSP, so that is what this test requires; on any other
// architecture it checks the vDSP_ names only, as macOS does.
// The list is the i386 export block of libvDSP.tbd (macOS 10.11 SDK) and equals the
// 122 #defines of vecLib/vDSP_translate.h.
//   clang -o /tmp/vdsp-legacy-exports tests/vdsp-legacy-exports.c   (run in Darling; i386 is the arch that matters)
// Exits non-zero on failure.
#include <dlfcn.h>
#include <stdio.h>

#if defined(__i386__)
static const char* const legacy[] = {
	"conv", "convD", "create_fftsetup", "create_fftsetupD", "ctoz", "ctozD",
	"destroy_fftsetup", "destroy_fftsetupD", "dotpr", "dotprD", "f3x3", "f3x3D",
	"f5x5", "f5x5D", "fft2d_zip", "fft2d_zipD", "fft2d_zipt", "fft2d_ziptD",
	"fft2d_zop", "fft2d_zopD", "fft2d_zopt", "fft2d_zoptD", "fft2d_zrip", "fft2d_zripD",
	"fft2d_zript", "fft2d_zriptD", "fft2d_zrop", "fft2d_zropD", "fft2d_zropt", "fft2d_zroptD",
	"fft3_zop", "fft3_zopD", "fft5_zop", "fft5_zopD", "fft_cip", "fft_cipt",
	"fft_cop", "fft_copt", "fft_zip", "fft_zipD", "fft_zipt", "fft_ziptD",
	"fft_zop", "fft_zopD", "fft_zopt", "fft_zoptD", "fft_zrip", "fft_zripD",
	"fft_zript", "fft_zriptD", "fft_zrop", "fft_zropD", "fft_zropt", "fft_zroptD",
	"fftm_zip", "fftm_zipD", "fftm_zipt", "fftm_ziptD", "fftm_zop", "fftm_zopD",
	"fftm_zopt", "fftm_zoptD", "fftm_zrip", "fftm_zripD", "fftm_zript", "fftm_zriptD",
	"fftm_zrop", "fftm_zropD", "fftm_zropt", "fftm_zroptD", "imgfir", "imgfirD",
	"mmul", "mmulD", "mtrans", "mtransD", "vadd", "vaddD",
	"vam", "vamD", "vmul", "vmulD", "vsmul", "vsmulD",
	"vsq", "vsqD", "vssq", "vssqD", "vsub", "vsubD",
	"zconv", "zconvD", "zdotpr", "zdotprD", "zidotpr", "zidotprD",
	"zmma", "zmmaD", "zmms", "zmmsD", "zmmul", "zmmulD",
	"zmsm", "zmsmD", "zrdotpr", "zrdotprD", "zrvadd", "zrvaddD",
	"zrvmul", "zrvmulD", "zrvsub", "zrvsubD", "ztoc", "ztocD",
	"zvadd", "zvaddD", "zvcma", "zvcmaD", "zvmul", "zvmulD",
	"zvsub", "zvsubD"
};
#endif

static const char* const modern[] = {
	"vDSP_fft3_zop", "vDSP_fft3_zopD", "vDSP_ctoz", "vDSP_ztoc", "vDSP_create_fftsetup",
	"vDSP_conv", "vDSP_zvmul", "vDSP_vadd", "vDSP_vsub", "vDSP_dotpr",
};

int main(void)
{
	void* h = dlopen("/usr/lib/libvDSP.dylib", RTLD_NOW);
	unsigned i;
	int fail = 0;
	if (!h) {
		printf("FAIL: dlopen libvDSP: %s\n", dlerror());
		return 1;
	}
	for (i = 0; i < sizeof modern / sizeof *modern; i++) {
		int ok = dlsym(h, modern[i]) != NULL;
		printf("%s: export %s\n", ok ? "PASS" : "FAIL", modern[i]);
		fail |= !ok;
	}
#if defined(__i386__)
	for (i = 0; i < sizeof legacy / sizeof *legacy; i++) {
		int ok = dlsym(h, legacy[i]) != NULL;
		printf("%s: legacy export %s\n", ok ? "PASS" : "FAIL", legacy[i]);
		fail |= !ok;
	}
#else
	printf("SKIP: the 122 legacy names are i386-slice exports, as on macOS\n");
#endif
	return fail;
}
