/*
 * Copyright (C) 2027 Lubos Dolezel
 *
 * uuidgen(1) as macOS 26.7.3 behaves, so the test runs there too.
 */

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <uuid/uuid.h>

static int run(const char* command, char* output, size_t size)
{
	FILE* pipe = popen(command, "r");
	assert(pipe);
	size_t used = fread(output, 1, size - 1, pipe);
	output[used] = '\0';
	int status = pclose(pipe);
	assert(WIFEXITED(status));
	return WEXITSTATUS(status);
}

static void check_uuid(const char* text, uuid_t uuid)
{
	uuid_string_t again;
	assert(strlen(text) == 36);
	assert(uuid_parse(text, uuid) == 0);
	uuid_unparse_upper(uuid, again);
	assert(strcmp(text, again) == 0);
}

int main(void)
{
	char first[512], second[512], expected[512];
	uuid_t uuid;

	assert(run("/usr/bin/uuidgen", first, sizeof(first)) == 0);
	assert(strlen(first) == 37 && first[36] == '\n');
	first[36] = '\0';
	check_uuid(first, uuid);
	assert(run("/usr/bin/uuidgen", second, sizeof(second)) == 0);
	second[36] = '\0';
	assert(strcmp(first, second) != 0);

	assert(run("/usr/bin/uuidgen -hdr", first, sizeof(first)) == 0);
	assert(strncmp(first, "// ", 3) == 0 && strlen(first) > 40);
	memcpy(second, first + 3, 36);
	second[36] = '\0';
	check_uuid(second, uuid);
	int used = snprintf(expected, sizeof(expected), "// %s\n"
		"#warning Change the macro name MYUUID below to something useful!\n"
		"#define MYUUID CFUUIDGetConstantUUIDWithBytes(kCFAllocatorSystemDefault", second);
	for (size_t i = 0; i < sizeof(uuid); i++)
		used += snprintf(expected + used, sizeof(expected) - used, ", 0x%02X", uuid[i]);
	snprintf(expected + used, sizeof(expected) - used, ")\n");
	assert(strcmp(first, expected) == 0);

	/* anything else is an error with the usage on standard error */
	const char* const bad[] = {"-x", "word", "-h", "--", "-HDR", "-hdr -hdr", "-hdr word"};
	for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
		char command[128];
		snprintf(command, sizeof(command), "/usr/bin/uuidgen %s 2>/dev/null", bad[i]);
		assert(run(command, first, sizeof(first)) == 1);
		assert(first[0] == '\0');
		snprintf(command, sizeof(command), "/usr/bin/uuidgen %s 2>&1", bad[i]);
		assert(run(command, first, sizeof(first)) == 1);
		assert(strstr(first, "usage: uuidgen [-hdr]\n"));
	}

	puts("PASS: uuidgen");
	return 0;
}
