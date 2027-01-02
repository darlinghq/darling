/*
 * Copyright (C) 2027 Lubos Dolezel
 *
 * uuidgen(1): print a new UUID, or with -hdr a CoreFoundation definition of one.
 */

#include <stdio.h>
#include <string.h>
#include <uuid/uuid.h>

int main(int argc, char* argv[])
{
	int header = argc == 2 && strcmp(argv[1], "-hdr") == 0;
	if (argc > 1 && !header) {
		fputs("usage: uuidgen [-hdr]\n"
			"\t-hdr\temit result in form suitable for copying into a header\n", stderr);
		return 1;
	}

	uuid_t uuid;
	uuid_string_t text;
	uuid_generate_random(uuid);
	uuid_unparse_upper(uuid, text);

	if (!header) {
		puts(text);
		return 0;
	}

	printf("// %s\n", text);
	puts("#warning Change the macro name MYUUID below to something useful!");
	fputs("#define MYUUID CFUUIDGetConstantUUIDWithBytes(kCFAllocatorSystemDefault", stdout);
	for (size_t i = 0; i < sizeof(uuid); i++)
		printf(", 0x%02X", uuid[i]);
	puts(")");
	return 0;
}
