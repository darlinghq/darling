// Copyright (C) 2026 Lubos Dolezel
//
// EnterMovies initializes the Movie Toolbox for the calling program and returns noErr; programs of Mac OS X 10.2 and
// later call it first and call it again on each thread that uses movies. The program is linked against QuickTime only.
// ExitMovies, the matching call, needs no earlier EnterMovies to fail, and the Movie Toolbox can be entered again.
#include <stdio.h>

typedef short OSErr;
extern OSErr EnterMovies(void);
extern OSErr GetMoviesError(void);
extern void ExitMovies(void);

static int failures;

static void expect(const char *what, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

int main(void)
{
	expect("EnterMovies returns noErr", EnterMovies() == 0);
	expect("a second EnterMovies returns noErr", EnterMovies() == 0);
	expect("GetMoviesError is noErr after it", GetMoviesError() == 0);
	ExitMovies();
	expect("the Movie Toolbox can be entered again", EnterMovies() == 0);
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
