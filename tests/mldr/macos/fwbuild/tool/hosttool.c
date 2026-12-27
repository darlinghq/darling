#include <stdio.h>
int main(void) {
#if defined(__x86_64__)
	puts("x86_64");
#else
	puts("arm64");
#endif
	return 0;
}
