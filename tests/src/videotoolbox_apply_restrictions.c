// Copyright (C) 2026 Darling Developers
//
// VideoToolbox exports the private VTApplyRestrictions(int), and calling it
// with 1 (decode in process) returns. Prints LOADED, then PASS or FAIL.
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	setbuf(stdout, NULL);
	void *videoToolbox = dlopen("/System/Library/Frameworks/VideoToolbox.framework/VideoToolbox", RTLD_NOW);
	if (videoToolbox == NULL) {
		printf("FAIL: videotoolbox-apply-restrictions: %s\n", dlerror());
		return 1;
	}
	Dl_info info;
	void *known = dlsym(videoToolbox, "VTDecompressionSessionCreate");
	if (known != NULL && dladdr(known, &info))
		printf("LOADED: videotoolbox-apply-restrictions: %s\n", info.dli_fname);
	void (*applyRestrictions)(int) = (void (*)(int))dlsym(videoToolbox, "VTApplyRestrictions");
	if (applyRestrictions == NULL) {
		printf("FAIL: videotoolbox-apply-restrictions: VTApplyRestrictions is not exported\n");
		return 1;
	}
	applyRestrictions(1);
	printf("PASS: videotoolbox-apply-restrictions\n");
	return 0;
}
