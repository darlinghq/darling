// Copyright (C) 2026 Lubos Dolezel
// A message to an object whose root class implements neither -methodSignatureForSelector: nor
// -doesNotRecognizeSelector: must log the two NSForwarding warnings and end the process with a fatal signal other
// than SIGSEGV, not forward those two sends back into ___forwarding___ until the stack overflows (SIGSEGV).
// The wording of the warnings and the signal are macOS's (observed on macOS 10.14.4: the process ends with SIGILL; Darling
// aborts with SIGABRT), and the test runs unchanged on macOS.
// Run in a Darling guest: clang -framework Foundation objc_forwarding_no_msfs.m -o t && ./t
#import <Foundation/Foundation.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void noopInitialize(id self, SEL _cmd)
{
}

static void child(void)
{
	alarm(10);
	Class root = objc_allocateClassPair(Nil, "ForwardingRootNoMSFS", 0);
	// A root class has no +initialize; without one the implicit +initialize send would be
	// the message that gets forwarded, not someUnknownSelector.
	class_addMethod(object_getClass(root), sel_registerName("initialize"), (IMP)noopInitialize, "v@:");
	objc_registerClassPair(root);
	id obj = class_createInstance(root, 0);
	((void (*)(id, SEL))objc_msgSend)(obj, sel_registerName("someUnknownSelector"));
	_exit(0);
}

int main(void)
{
	int fds[2];
	if (pipe(fds) != 0)
		return 2;

	pid_t pid = fork();
	if (pid == 0)
	{
		dup2(fds[1], 2);
		close(fds[0]);
		close(fds[1]);
		child();
	}
	close(fds[1]);

	alarm(30);
	char buf[4096];
	size_t len = 0;
	ssize_t n;
	while (len < sizeof(buf) - 1 && (n = read(fds[0], buf + len, sizeof(buf) - 1 - len)) > 0)
		len += n;
	buf[len] = 0;

	int status;
	waitpid(pid, &status, 0);

	int failures = 0;
	if (!WIFSIGNALED(status) || WTERMSIG(status) == SIGSEGV || WTERMSIG(status) == SIGBUS || WTERMSIG(status) == SIGALRM)
	{
		printf("FAIL: child did not end with a diagnosed fatal signal (status 0x%x)\n", status);
		failures++;
	}
	if (!strstr(buf, "does not implement methodSignatureForSelector: -- did you forget to declare the superclass of"))
	{
		printf("FAIL: missing methodSignatureForSelector warning; stderr was:\n%s\n", buf);
		failures++;
	}
	if (!strstr(buf, "does not implement doesNotRecognizeSelector: -- abort"))
	{
		printf("FAIL: missing doesNotRecognizeSelector warning; stderr was:\n%s\n", buf);
		failures++;
	}
	if (!failures)
		printf("PASS\n");
	return failures ? 1 : 0;
}
