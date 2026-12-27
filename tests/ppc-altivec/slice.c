// Copyright (C) 2026 Lubos Dolezel
//
// Which slice of a universal file runs: the program prints the processor it was compiled for (SLICE) and the one the
// library of the same kind next to it was compiled for.
#include <stdio.h>

#ifdef LIBRARY
const char* library_slice(void)
{
	return SLICE;
}
#else
extern const char* library_slice(void);

int main(void)
{
	printf("program %s library %s\n", SLICE, library_slice());
	return 0;
}
#endif
