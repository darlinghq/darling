#include <stddef.h>
#include <stdio.h>
#include <fontconfig/fontconfig.h>
_Static_assert(sizeof(FcFontSet) == 16, "gen_stubs.py emptyset/freeset assumes 16-byte LP64 FcFontSet");
_Static_assert(offsetof(FcFontSet, nfont) == 0 && offsetof(FcFontSet, sfont) == 4 && offsetof(FcFontSet, fonts) == 8,
               "gen_stubs.py freeset assumes nfont@0, sfont@4, fonts@8");
/* The answers of a start without fonts: no config, no match and the result code fontconfig sets; and the empty FcFontSet that a
   list or a sort gives (fontconfig does not answer NULL), walked the way cocotron walks a set, then destroyed. With an argument it
   makes and destroys the set many times, so that a destroy that frees nothing shows as memory. */
static void walk(const char *what, FcFontSet *set, FcResult result) {
	int seen = 0;
	if (set == NULL) { printf("%s=NULL ", what); return; }
	for (int i = 0; i < set->nfont; i++) seen += set->fonts != NULL && set->fonts[i] != NULL;
	printf("%s: nfont=%d sfont=%d fonts=%d seen=%d result=%d ", what, set->nfont, set->sfont, set->fonts != NULL, seen, (int) result);
}
int main(int argc, char **argv) {
	FcConfig *config = FcInitLoadConfig();
	FcResult result = FcResultMatch;
	FcPattern *match = FcFontMatch(NULL, NULL, &result);
	FcPattern *pattern = FcPatternCreate();
	printf("config=%d match=%d result=%d pattern=%d ", config != NULL, match != NULL, (int) result, pattern != NULL);
	FcFontSet *list = FcFontList(NULL, NULL, NULL);
	walk("list", list, FcResultNoMatch);
	FcFontSetDestroy(list);
	FcResult sorted = FcResultMatch;
	FcFontSet *sort = FcFontSort(NULL, NULL, FcFalse, NULL, &sorted);
	walk("sort", sort, sorted);
	FcFontSetDestroy(sort);
	FcFontSetDestroy(NULL);
	printf("destroyed\n");
	if (argc > 1)
		for (long i = 0; i < 5000000; i++) FcFontSetDestroy(FcFontList(NULL, NULL, NULL));
	return 0;
}
