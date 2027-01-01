// The Standard Additions dialogs and the application references a script needs around them: "display dialog" (answered
// by "giving up after", so nobody has to click), its errors, "tell application ... to try", and compiling "choose folder".
// The program passes unchanged on macOS 26.7.3 (x86_64). It needs a display.
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;
static int failures;

// What /usr/bin/osascript prints for the script (a process of its own that may show dialogs), or "error <number>"
static const char* run(const char* source)
{
	static char buf[2048];
	int fds[2];
	buf[0] = '\0';
	if (pipe(fds) != 0)
		return "pipe failed";
	posix_spawn_file_actions_t actions;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, fds[1], 1);
	posix_spawn_file_actions_adddup2(&actions, fds[1], 2);
	posix_spawn_file_actions_addclose(&actions, fds[0]);
	posix_spawn_file_actions_addclose(&actions, fds[1]);
	char* argv[] = { "osascript", "-e", (char*) source, NULL };
	pid_t pid;
	int err = posix_spawn(&pid, "/usr/bin/osascript", &actions, NULL, argv, environ);
	posix_spawn_file_actions_destroy(&actions);
	close(fds[1]);
	size_t n = 0;
	ssize_t got;
	while (err == 0 && n < sizeof(buf) - 1 && (got = read(fds[0], buf + n, sizeof(buf) - 1 - n)) > 0)
		n += got;
	close(fds[0]);
	if (err != 0)
		return "spawn failed";
	waitpid(pid, NULL, 0);
	while (n > 0 && buf[n - 1] == '\n')
		n--;
	buf[n] = '\0';
	// "... execution error: <message> (<number>)"
	const char* paren = strstr(buf, "execution error") ? strrchr(buf, '(') : NULL;
	if (paren != NULL) {
		static char error[32];
		snprintf(error, sizeof(error), "error %d", atoi(paren + 1));
		return error;
	}
	// the result is the last line: the display system may have written warnings before it
	const char* last = strrchr(buf, '\n');
	return last != NULL ? last + 1 : buf;
}

#define CHECK(source, expected) do { \
	const char* got = run(source); \
	if (strcmp(got, expected) != 0) { printf("FAIL %d: got [%s], expected [%s]\n", __LINE__, got, expected); failures++; } \
} while (0)

int main(void)
{
	CHECK("set r to display dialog \"x\" giving up after 1\nreturn (button returned of r) & \",\" & (gave up of r as text)", ",true");
	CHECK("set r to display dialog \"x\" buttons {\"Yes\", \"No\"} default button 2 giving up after 1\n"
	      "return gave up of r", "true");
	CHECK("set r to display dialog \"x\" default answer \"abc\" with title \"t\" with icon caution giving up after 1\n"
	      "return text returned of r", "abc");
	CHECK("display dialog 5 buttons \"OK\" giving up after 1", "button returned:, gave up:true");

	CHECK("display dialog \"x\" buttons {\"1\", \"2\", \"3\", \"4\"} giving up after 1", "error -50");
	CHECK("display dialog \"x\" buttons {\"a\"} default button 2 giving up after 1", "error -50");
	CHECK("display dialog \"x\" buttons {\"a\"} default button \"z\" giving up after 1", "error -50");
	CHECK("display dialog", "error -1700");

	// the compound statement after "tell ... to"
	CHECK("tell application \"Finder\" to try\nreturn 1\non error m\nreturn m\nend try", "1");
	CHECK("tell application \"Finder\" to try\nerror \"boom\"\non error m\nreturn m\nend try", "boom");

	// choosing a folder waits for the user, so it is only compiled
	CHECK("if false then\ntell application \"Finder\" to try\nreturn POSIX path of (choose folder with prompt \"p\")\n"
	      "on error m\nreturn m\nend try\nend if\nreturn 1", "1");

	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
