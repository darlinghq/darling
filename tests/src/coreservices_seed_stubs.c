// The seed names TV and Music import are stubs: no seed, and no success.
#include <stddef.h>
#include <stdio.h>

extern void* _CSCreateSeed(void);
extern void _CSDestroySeed(void);
extern int _CSReadSeed(void);
extern int _CSWriteSeed(void);

int main(void)
{
	if (_CSCreateSeed() != NULL || _CSReadSeed() == 0 || _CSWriteSeed() == 0)
	{
		printf("FAIL\n");
		return 1;
	}
	_CSDestroySeed();
	printf("PASS\n");
	return 0;
}
