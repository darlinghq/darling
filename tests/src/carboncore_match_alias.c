// CFLAGS: -framework CoreServices
// FSMatchAliasBulk (Aliases.h) on temporary files: the match, the maximum count, needsUpdate, the filter and the
// search rules. The expectations are those of macOS 10.14.4 (26.7.3 differs in needsUpdate only).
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
	CHECK(count == 1 && !update && state.calls == 0);
	CHECK(count == 1 && FSCompareFSRefs(&list[0], &target) == noErr);

	count = 1;
	CHECK(match(alias, kARMSearch | kARMMountVol | kARMNoUI | kARMSearchMore, &count, list, &update, NULL) == noErr);
	CHECK(count == 1);

	// The filter is not asked about the item at the recorded path
	state.discard = true;
	count = 4;
	CHECK(match(alias, kARMSearch, &count, list, &update, &state) == noErr);
	CHECK(count == 1 && state.calls == 0);

	count = 0;
	CHECK(match(alias, kARMSearch, &count, list, &update, NULL) == paramErr && count == 0);
	count = 4;
	CHECK(match(NULL, kARMSearch, &count, list, &update, NULL) == paramErr && count == 4);
	CHECK(match(alias, kARMSearch, &count, list, NULL, NULL) == noErr && count == 1);
	count = 4;
	CHECK(match(alias, kARMSearchMore, &count, list, &update, NULL) == noErr && count == 1 && !update);
	count = 4;
	CHECK(match(alias, kARMSearch | kARMSearchRelFirst, &count, list, &update, NULL) == noErr && count == 1 && !update);
	count = 4;
	CHECK(match(minimal, kARMSearch, &count, list, &update, NULL) == noErr && count == 1 && !update);

	// Refused rules write nothing
	const unsigned long refused[] = { 0, kARMSearchRelFirst, kARMMountVol | kARMNoUI, kARMMultVols };
	for (int i = 0; i < 4; i++)
	{
		count = 4;
		update = true;
		CHECK(match(alias, refused[i], &count, list, &update, NULL) == paramErr && count == 4 && update);
	}

	// A file where the folder was: still found by its path
	CHECK(rmdir(path) == 0);
	writeFile(path);
	count = 4;
	CHECK(match(alias, kARMSearch, &count, list, &update, NULL) == noErr);
	CHECK(count == 1 && !update);

	CHECK(unlink(path) == 0);
	count = 4;
	CHECK(match(alias, kARMSearch, &count, list, &update, NULL) == fnfErr);
	CHECK(count == 0 && !update);

	DisposeHandle((Handle) alias);
	DisposeHandle((Handle) minimal);
	rmdir(dir);
	printf("%s carboncore_match_alias: %d failures\n", g_failures ? "FAILED" : "PASSED", g_failures);
	return g_failures != 0;
}
