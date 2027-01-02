// _AcquireMatchingCGEvent, which TV and Music import, is a stub that finds no event.
#include <stddef.h>
#include <stdio.h>

extern void* _AcquireMatchingCGEvent(void);

int main(void)
{
	if (_AcquireMatchingCGEvent() != NULL)
	{
		printf("FAIL\n");
		return 1;
	}
	printf("PASS\n");
	return 0;
}
