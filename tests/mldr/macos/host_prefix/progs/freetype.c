#include <stdio.h>
#include <ft2build.h>
#include FT_FREETYPE_H
int main(void) {
	FT_Library lib;
	int e = FT_Init_FreeType(&lib);
	printf("unexpected: returned %d\n", e);
	return 0;
}
