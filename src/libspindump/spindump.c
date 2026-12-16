/* Copyright (C) 2026 Lubos Dolezel. */
#include <stdlib.h>
#include <unistd.h>

/*
 * Xcode binds this symbol when loading XCTAutomationSupport. The SDK
 * publishes its name but does not publish an argument or result contract.
 * An invocation is unsupported until that contract is established.
 */
__attribute__((noreturn, visibility("default")))
void SPGenerateSpindump(void)
{
	static const char message[] = "libspindump: diagnostic capture is unavailable\n";
	(void)write(STDERR_FILENO, message, sizeof(message) - 1);
	abort();
}
