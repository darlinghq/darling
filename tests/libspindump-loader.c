/* Copyright (C) 2026 Lubos Dolezel. */
#include <dlfcn.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
	void* library = dlopen("/usr/lib/libspindump.dylib", RTLD_NOW | RTLD_LOCAL);
	if (!library) {
		fprintf(stderr, "%s\n", dlerror());
		return 1;
	}
	void (*capture)(void) = dlsym(library, "SPGenerateSpindump");
	if (!capture)
		return 2;
	pid_t child = fork();
	if (child < 0)
		return 3;
	if (child == 0) {
		capture();
		_exit(4);
	}
	int status;
	if (waitpid(child, &status, 0) != child || !WIFSIGNALED(status) || WTERMSIG(status) != SIGABRT)
		return 5;
	if (dlclose(library) != 0)
		return 6;
	puts("PASS libspindump eager load, symbol lookup and explicit unsupported capture");
	return 0;
}
