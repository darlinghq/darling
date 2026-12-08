/* SPDX-License-Identifier: GPL-3.0-only */
/* Does the dlsym of Darling's ppc dyld search the images a handle depends on, and the ones its umbrella re-exports?
   Darwin documents both (dlsym(3), "dlopen(3)"): dlsym(handle, name) looks in the image and in the images it links
   against. The library table of LaunchCFMApp (cfm_libmap.c) lists leaf frameworks and walks them in order whatever
   the answer; if the answers below are all yes, a group could shrink to its umbrella (Carbon, one image) or to its
   first image, and the walk order would stop mattering (plan pef-tier2-carbon, section 4.1, task B3).

   Built for the ppc guest with the toolchain of tools/ppc-toolchain (powerpc-apple-darwin8-gcc, linked with -ldl or
   without it) and run under darling shell with a DARLING_PPC build installed. Not built by cmake or run by ctest.
   Prints one line per question and exits 0 if every answer is the one expected. Not yet run: the answers are
   unverified. */
#include <dlfcn.h>
#include <stdio.h>

#define FRAMEWORKS "/System/Library/Frameworks/"
#define NESTED(umbrella, name) FRAMEWORKS umbrella ".framework/Versions/A/Frameworks/" name ".framework/Versions/A/" name

struct question {
	const char *image;
	const char *symbol;
	int expected;  /* 1 found, 0 not found */
	const char *why;
};

static const struct question questions[] = {
	{ NESTED("Carbon", "HIToolbox"), "NewWindow", 1, "defined in HIToolbox itself" },
	{ NESTED("Carbon", "HIToolbox"), "GetPort", 1, "defined in QD, which HIToolbox links: a dependent" },
	{ NESTED("ApplicationServices", "QD"), "GetPort", 1, "defined in QD itself" },
	{ NESTED("ApplicationServices", "QD"), "NewWindow", 0, "HIToolbox is not a dependent of QD" },
	{ FRAMEWORKS "Carbon.framework/Versions/A/Carbon", "NewWindow", 1, "the Carbon umbrella re-exports HIToolbox" },
	{ FRAMEWORKS "Carbon.framework/Versions/A/Carbon", "GetPort", 1, "and, through ApplicationServices, QD" },
	{ FRAMEWORKS "Carbon.framework/Versions/A/Carbon", "Gestalt", 1, "and, through CoreServices, CarbonCore" },
};

int main(void)
{
	unsigned i, wrong = 0;

	for (i = 0; i < sizeof questions / sizeof questions[0]; i++) {
		const struct question *q = &questions[i];
		void *h = dlopen(q->image, RTLD_LAZY | RTLD_LOCAL);
		int found;

		if (h == NULL) {
			printf("FAIL %s: dlopen: %s\n", q->image, dlerror());
			wrong++;
			continue;
		}
		found = dlsym(h, q->symbol) != NULL;
		printf("%s dlsym(%s, \"%s\") %s: %s\n", found == q->expected ? "ok  " : "FAIL", q->image, q->symbol,
			found ? "found" : "not found", q->why);
		wrong += found != q->expected;
	}
	return wrong != 0;
}
