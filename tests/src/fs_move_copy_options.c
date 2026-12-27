// FSMoveObjectSync and FSCopyObjectSync take an HFS name for the new item (as on macOS 26.7.3).
#include <CoreServices/CoreServices.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
static char top[] = "/tmp/fs_move_copy.XXXXXX", names[8192], long256[257];

static void list(const char* dir)
{
	struct dirent** entries;
	for (int i = 0, count = scandir(dir, &entries, NULL, alphasort); i < count; i++)
	{
		char path[1024], text[16] = "";
		struct stat st;
		snprintf(path, sizeof(path), "%s/%s", dir, entries[i]->d_name);
		if (strcmp(entries[i]->d_name, ".") == 0 || strcmp(entries[i]->d_name, "..") == 0 || lstat(path, &st) != 0)
			continue;
		if (S_ISREG(st.st_mode))
		{
			FILE* f = fopen(path, "r");
			text[fread(text, 1, sizeof(text) - 1, f)] = 0;
			fclose(f);
		}
		sprintf(names + strlen(names), "%s%s%s ", path + 2, S_ISDIR(st.st_mode) ? "/" : S_ISLNK(st.st_mode) ? "@" : "=", text);
		if (S_ISDIR(st.st_mode))
			list(path);
	}
}

static void put(const char* path, const char* text)
{
	FILE* f = fopen(path, "w");
	fputs(text, f);
	fclose(f);
}

// A new folder holding S (the source's parent) and D (the destination), made the current one
static void fresh(void)
{
	static int number;
	char dir[64];
	snprintf(dir, sizeof(dir), "%s/%d", top, ++number);
	mkdir(dir, 0755);
	chdir(dir);
	mkdir("S", 0755);
	mkdir("D", 0755);
}

// Moves or copies source into dir and checks the status and what is there afterwards (NULL: nothing changed)
static void expect(int line, int copy, const char* source, const char* dir, const char* name, OptionBits options,
	OSStatus expected, const char* after)
{
	static char before[8192];
	FSRef from, to, made;
	CFStringRef newName = name ? CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8) : NULL;
	names[0] = 0;
	list(".");
	strcpy(before, names);
	OSStatus err = FSPathMakeRefWithOptions((const UInt8*) source, kFSPathMakeRefDoNotFollowLeafSymlink, &from, NULL);
	if (err == noErr)
		err = FSPathMakeRef((const UInt8*) dir, &to, NULL);
	if (err == noErr)
		err = copy ? FSCopyObjectSync(&from, &to, newName, &made, options) : FSMoveObjectSync(&from, &to, newName, &made, options);
	names[0] = 0;
	list(".");
	UInt8 path[1024];
	if (err != expected || strcmp(names, after ? after : before) != 0
			|| (err == noErr && FSRefMakePath(&made, path, sizeof(path)) != noErr))
	{
		printf("FAIL line %d %s: status %d, tree %s\n", line, copy ? "copy" : "move", (int) err, names);
		failures++;
	}
}

int main(void)
{
	static const struct { const char* name; OSStatus move, copy; const char* made; } cases[] = {
		{ "a/b", 0, 0, "a:b" }, { "/lead", 0, 0, ":lead" }, { "a:b", bdNamErr, bdNamErr }, { ".", dupFNErr, dupFNErr },
		{ "..", dupFNErr, dupFNErr }, { "", ioErr, dupFNErr }, { long256, errFSNameTooLong, errFSNameTooLong } };
	char tree[256];
	memset(long256, 'y', 256);
	if (!mkdtemp(top))
		return 1;
	for (int copy = 0; copy < 2; copy++)
	{
		for (int i = 0; i < (int) (sizeof(cases) / sizeof(cases[0])); i++)
		{
			fresh();
			put("S/item", "src");
			snprintf(tree, sizeof(tree), "D/ D/%s=src S/ %s", cases[i].made, copy ? "S/item=src " : "");
			expect(__LINE__, copy, "S/item", "D", cases[i].name, 0, copy ? cases[i].copy : cases[i].move,
				cases[i].made ? tree : NULL);
		}
	}
	printf("%s\n", failures ? "FAILED" : "PASS");
	return failures != 0;
}
