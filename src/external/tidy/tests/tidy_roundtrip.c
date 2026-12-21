// Parse, clean and print a small document through the public API.
// Build: cc -I<tidy>/include tidy_roundtrip.c -ltidy.A   (exit status 0 means pass)
#include <stdio.h>
#include <string.h>
#include <tidy.h>
#include <tidybuffio.h>

#define CHECK_TRUE(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(void) {
	const char *version = tidyLibraryVersion();
	CHECK_TRUE(version != NULL && version[0] != '\0');
	CHECK_TRUE(tidyReleaseDate() != NULL);
	printf("tidy %s %s\n", version, tidyReleaseDate());

	TidyDoc doc = tidyCreate();
	CHECK_TRUE(doc != NULL);
	CHECK_TRUE(tidyOptSetBool(doc, TidyXhtmlOut, yes));
	CHECK_TRUE(tidyOptSetInt(doc, TidyWrapLen, 0));

	TidyBuffer err = {0};
	CHECK_TRUE(tidySetErrorBuffer(doc, &err) == 0);
	CHECK_TRUE(tidyParseString(doc, "<title>t</title><p>a<br>b") >= 0);
	CHECK_TRUE(tidyCleanAndRepair(doc) >= 0);
	CHECK_TRUE(tidyRunDiagnostics(doc) >= 0);

	TidyBuffer out = {0};
	CHECK_TRUE(tidySaveBuffer(doc, &out) == 0);
	CHECK_TRUE(out.bp != NULL && strstr((char *)out.bp, "<br />") != NULL);
	CHECK_TRUE(strstr((char *)out.bp, "<html") != NULL);
	CHECK_TRUE(tidyErrorCount(doc) == 0);

	tidyBufFree(&out);
	tidyBufFree(&err);
	tidyRelease(doc);
	puts("tidy roundtrip ok");
	return 0;
}
