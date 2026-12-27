#include <stdio.h>
#include <jpeglib.h>
int main(void) {
	struct jpeg_error_mgr err;
	jpeg_std_error(&err);
	puts("unexpected: returned");
	return 0;
}
