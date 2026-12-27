#include <stdio.h>
#include <gif_lib.h>
int main(void) {
	int error = 0;
	GifFileType *f = DGifOpen(NULL, NULL, &error);
	puts(f ? "unexpected" : "unexpected: returned");
	return 0;
}
