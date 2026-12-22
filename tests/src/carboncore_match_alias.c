// CFLAGS: -framework CoreServices
// FSMatchAliasBulk (Aliases.h) on temporary files: the match, the maximum count, needsUpdate and the filter.
// Every search rule finds an item that is at its recorded path. Not run on macOS.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

struct filterState { int calls; Boolean discard; };

static Boolean filter(const FSRef* ref, Boolean* quitFlag, Ptr data)
{
	struct filterState* state = (struct filterState*) data;
	(void) ref;
	(void) quitFlag;
	state->calls++;
	return state->discard;
}

static void writeFile(const char* path)
{
	FILE* f = fopen(path, "w");
	CHECK(f != NULL);
	if (f)
		fclose(f);
}

static OSStatus match(AliasHandle alias, unsigned long rules, short* count, FSRef* list, Boolean* update,
	struct filterState* state)
{
	return FSMatchAliasBulk(NULL, rules, alias, count, list, update, state ? filter : NULL, state);
}

int main(void)
{
	char dir[] = "/tmp/matchaliasXXXXXX";
	char path[128];
	FSRef target, list[4];
	AliasHandle alias = NULL, minimal = NULL;
	Boolean update = true;
	short count = 4;
	struct filterState state = { 0, false };

	if (mkdtemp(dir) == NULL)
		return 1;
	snprintf(path, sizeof path, "%s/item", dir);
	CHECK(mkdir(path, 0700) == 0);
	CHECK(FSPathMakeRef((const UInt8*) path, &target, NULL) == noErr);
	CHECK(FSNewAlias(NULL, &target, &alias) == noErr);
	CHECK(FSNewAliasMinimal(&target, &minimal) == noErr);
	if (g_failures)
	{
		rmdir(path);
		rmdir(dir);
		return 1;
	}

	CHECK(match(alias, kARMSearch, &count, list, &update, &state) == noErr);
	CHECK(count == 1 && !update && state.calls == 1);
	CHECK(count == 1 && FSCompareFSRefs(&list[0], &target) == noErr);

	count = 1;
	CHECK(match(alias, kARMSearch | kARMMountVol | kARMNoUI | kARMSearchMore, &count, list, &update, NULL) == noErr);
	CHECK(count == 1);

	state.calls = 0;
	state.discard = true;
	count = 4;
	CHECK(match(alias, kARMSearch, &count, list, &update, &state) == fnfErr);
	CHECK(count == 0 && state.calls == 1);

	count = 0;
	CHECK(match(alias, kARMSearch, &count, list, &update, NULL) == paramErr);
	count = 4;
	CHECK(match(NULL, kARMSearch, &count, list, &update, NULL) == paramErr);
	CHECK(match(alias, kARMSearch, NULL, list, &update, NULL) == paramErr);
	CHECK(match(alias, kARMSearch, &count, NULL, &update, NULL) == paramErr);
	CHECK(match(alias, kARMSearch, &count, list, NULL, NULL) == paramErr);
	count = 4;
	CHECK(match(alias, kARMSearch, &count, list, &update, NULL) == noErr && count == 1 && !update);
	count = 4;
	CHECK(match(alias, kARMSearchMore, &count, list, &update, NULL) == noErr && count == 1 && !update);
	count = 4;
	CHECK(match(alias, kARMSearchRelFirst, &count, list, &update, NULL) == noErr && count == 1 && update);
	count = 4;
	CHECK(match(minimal, kARMSearchRelFirst, &count, list, &update, NULL) == noErr && count == 1 && !update);
	count = 4;
	CHECK(match(alias, 0, &count, list, &update, NULL) == paramErr && count == 0);
	count = 4;
	CHECK(match(alias, kARMMountVol | kARMNoUI, &count, list, &update, NULL) == paramErr && count == 0);

	// A file where the folder was: still found by its path, and the record is out of date
	CHECK(rmdir(path) == 0);
	writeFile(path);
	count = 4;
	CHECK(match(alias, kARMSearch, &count, list, &update, NULL) == noErr);
	CHECK(count == 1 && update);
	count = 4;
	CHECK(match(minimal, kARMSearch, &count, list, &update, NULL) == noErr);
	CHECK(count == 1 && !update);

	CHECK(unlink(path) == 0);
	state.calls = 0;
	count = 4;
	CHECK(match(alias, kARMSearch, &count, list, &update, &state) == fnfErr);
	CHECK(count == 0 && !update && state.calls == 0);

	DisposeHandle((Handle) alias);
	DisposeHandle((Handle) minimal);
	rmdir(dir);
	printf("%s carboncore_match_alias: %d failures\n", g_failures ? "FAILED" : "PASSED", g_failures);
	return g_failures != 0;
}
