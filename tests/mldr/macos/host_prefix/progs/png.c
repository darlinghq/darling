#include <stdio.h>
#include <png.h>
int main(void) {
	png_structp p = png_create_read_struct(PNG_LIBPNG_VER_STRING, 0, 0, 0);
	puts(p ? "unexpected" : "unexpected: returned");
	return 0;
}
