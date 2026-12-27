#include <stdio.h>
#include <zlib.h>
int main(void) {
	z_stream s = {0};
	int r = inflateInit2(&s, -MAX_WBITS);
	printf("unexpected: returned %d\n", r);
	return 0;
}
