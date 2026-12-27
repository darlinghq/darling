#include <stdio.h>
#include <fontconfig/fontconfig.h>
/* the failure answers of a start without fonts: no config, no match, and the result code that fontconfig sets */
int main(void) {
	FcConfig *config = FcInitLoadConfig();
	FcResult result = FcResultMatch;
	FcPattern *match = FcFontMatch(NULL, NULL, &result);
	FcPattern *pattern = FcPatternCreate();
	printf("config=%d match=%d result=%d pattern=%d\n", config != NULL, match != NULL, (int) result, pattern != NULL);
	return 0;
}
