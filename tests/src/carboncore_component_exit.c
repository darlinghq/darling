// The Component Manager stays usable for the whole of exit(): an atexit() handler registered before the first call to it
// runs after whatever that call set up to be torn down.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void ask_again(void)
{
	ComponentDescription any = {0};
	CountComponents(&any);
	puts("PASS: the Component Manager answered during exit");
	fflush(stdout);
}

int main(void)
{
	ComponentDescription any = {0};
	atexit(ask_again);
	CountComponents(&any);
	return 0;
}
