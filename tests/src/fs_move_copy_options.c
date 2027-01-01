// FSMoveObjectSync, FSCopyObjectSync and their FSPath variants: HFS new names,
// kFSFileOperationOverwrite and an item onto itself (as on macOS 26.7.3), and that
// nothing is lost when a call refuses or fails. These checks differ from macOS on purpose: a folder into itself or
// over its own parent, a link over the item it leads to, and the FIFO inside a folder, which macOS skips.
#include <CoreServices/CoreServices.h>
#include <dirent.h>
#include <limits.h>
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

// kind 0: a file holding text; 1: an empty folder; 2: a folder holding one such file, named after the text
static void item(const char* path, int kind, const char* text)
{
	char inner[64];
	snprintf(inner, sizeof(inner), "%s/%s", path, text);
	if (kind)
		mkdir(path, 0755);
	if (kind != 1)
		put(kind ? inner : path, text);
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

// The path calls: the status, what is there afterwards and the returned path
static void paths(int copy, const char* name, OSStatus expected, const char* after, const char* made)
{
	char* target = NULL;
	CFStringRef newName = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
	fresh();
	put("S/item", "src");
	OSStatus err = copy ? FSPathCopyObjectSync("S/item", "D", newName, &target, 0)
		: FSPathMoveObjectSync("S/item", "D", newName, &target, 0);
	names[0] = 0;
	list(".");
	// the path comes back resolved
	char folder[PATH_MAX], full[PATH_MAX + 16];
	if (made && realpath("D", folder))
	{
		snprintf(full, sizeof(full), "%s%s", folder, strchr(made, '/'));
		made = full;
	}
	if (err != expected || strcmp(names, after) != 0 || (made ? !target || strcmp(target, made) != 0 : target != NULL))
	{
		printf("FAIL path %s %s: status %d, tree %s, path %s\n", copy ? "copy" : "move", name, (int) err, names,
			target ? target : "NULL");
		failures++;
	}
	free(target);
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
		// existing targets: a file, an empty folder, a full folder; the source is a file or a folder
		for (int folder = 0; folder < 2; folder++)
			for (int target = 0; target < 3; target++)
			{
				fresh();
				item("S/item", folder * 2, "new");
				item("D/item", target, "old");
				expect(__LINE__, copy, "S/item", "D", NULL, 0, dupFNErr, NULL);
				snprintf(tree, sizeof(tree), "D/ %s S/ %s", folder ? "D/item/ D/item/new=new" : "D/item=new",
					!copy ? "" : folder ? "S/item/ S/item/new=new " : "S/item=new ");
				expect(__LINE__, copy, "S/item", "D", NULL, kFSFileOperationOverwrite, noErr, tree);
			}
		// onto itself, into itself, and a target that contains the source
		fresh();
		mkdir("S/item", 0755);
		mkdir("S/item/item", 0755);
		expect(__LINE__, copy, "S/item", "S", NULL, kFSFileOperationOverwrite, copy ? dupFNErr : noErr, NULL);
		expect(__LINE__, copy, "S/item", "S/item", NULL, kFSFileOperationOverwrite, paramErr, NULL);
		expect(__LINE__, copy, "S/item", "S/item/item", NULL, kFSFileOperationOverwrite, paramErr, NULL);
		expect(__LINE__, copy, "S/item/item", "S", NULL, kFSFileOperationOverwrite, paramErr, NULL);
		// another hard link of the source is an existing target like any other
		fresh();
		put("S/item", "x");
		link("S/item", "D/item");
		expect(__LINE__, copy, "S/item", "D", NULL, 0, dupFNErr, NULL);
		expect(__LINE__, copy, "S/item", "D", NULL, kFSFileOperationOverwrite, noErr,
			copy ? "D/ D/item=x S/ S/item=x " : "D/ D/item=x S/ ");
		// links are replaced or removed, never followed
		const char* replaced = copy ? "D/ D/item=src S/ S/item=src outside/ outside/keep=k "
			: "D/ D/item=src S/ outside/ outside/keep=k ";
		fresh();
		item("outside", 1, "");
		put("outside/keep", "k");
		put("S/item", "src");
		symlink("../outside", "D/item");
		expect(__LINE__, copy, "S/item", "D", NULL, kFSFileOperationOverwrite, noErr, replaced);
		unlink("D/item");
		mkdir("D/item", 0755);
		symlink("../../outside", "D/item/link");
		put("S/item", "src");
		expect(__LINE__, copy, "S/item", "D", NULL, kFSFileOperationOverwrite, noErr, replaced);
		symlink("../D/item", "S/link");
		expect(__LINE__, copy, "S/link", "D", "item", kFSFileOperationOverwrite, paramErr, NULL);
		// a copy that fails halfway (a FIFO cannot be copied) leaves the old target and nothing else
		if (copy)
		{
			fresh();
			item("S/item", 2, "a");
			mkfifo("S/item/b", 0644);
			put("D/item", "old");
			expect(__LINE__, copy, "S/item", "D", NULL, kFSFileOperationOverwrite, ioErr, NULL);
		}
	}
	paths(0, "a/b", noErr, "D/ D/a:b=src S/ ", "D/a:b");
	paths(1, "a/b", noErr, "D/ D/a:b=src S/ S/item=src ", "D/a:b");
	paths(0, "a:b", bdNamErr, "D/ S/ S/item=src ", NULL);
	paths(1, "a:b", bdNamErr, "D/ S/ S/item=src ", NULL);
	fresh();
	put("S/item", "src");
	if (FSPathMoveObjectSync("S/item", "D", NULL, NULL, 0) != noErr || access("D/item", F_OK) != 0)
		failures++, puts("FAIL path move with no name and no returned path");
	printf("%s\n", failures ? "FAILED" : "PASS");
	return failures != 0;
}
