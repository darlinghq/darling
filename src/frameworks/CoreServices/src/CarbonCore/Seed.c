// Private names that TV and Music import. Nothing says what a seed is or how
// these are declared, so they are stubs: every signature and result is a guess.
// No seed is ever created, and reading or writing one fails.
#include <CarbonCore/MacErrors.h>
#include <stdio.h>

static void logOnce(void)
{
	static int logged;
	if (!__sync_lock_test_and_set(&logged, 1))
		fprintf(stderr, "CoreServices STUB: _CS*Seed is not implemented\n");
}

void* _CSCreateSeed(void)
{
	logOnce();
	return NULL;
}

void _CSDestroySeed(void)
{
	logOnce();
}

OSStatus _CSReadSeed(void)
{
	logOnce();
	return unimpErr;
}

OSStatus _CSWriteSeed(void)
{
	logOnce();
	return unimpErr;
}
