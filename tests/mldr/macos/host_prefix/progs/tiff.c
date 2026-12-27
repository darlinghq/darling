#include <stdio.h>
#include <tiffio.h>
int main(void) {
	TIFFSetWarningHandler(NULL);
	puts("unexpected: returned");
	return 0;
}
