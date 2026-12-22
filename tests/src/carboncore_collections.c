// The Collection Manager of CarbonCore: items by tag and ID, by index and by position among the items of a tag, the
// attribute bits (lock, persistence), the retain count and copying. Apple's libraries call these by name.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#define collectionItemLockedErr (-5750)
#define collectionItemNotFoundErr (-5751)
#define collectionIndexRangeErr (-5752)

int main(void)
{
	Collection c = NewCollection();
	CHECK(c != NULL);
	CHECK(CountCollectionItems(c) == 0);
	CHECK(GetCollectionDefaultAttributes(c) == 0x40000000);

	CHECK(AddCollectionItem(c, 'abcd', 1, 5, "one") == noErr);
	CHECK(AddCollectionItem(c, 'abcd', 2, 4, "two") == noErr);
	CHECK(AddCollectionItem(c, 'wxyz', 1, 6, "three") == noErr);
	CHECK(CountCollectionItems(c) == 3);
	CHECK(CountCollectionTags(c) == 2);
	CHECK(CountTaggedCollectionItems(c, 'abcd') == 2);
	CHECK(CountTaggedCollectionItems(c, 'none') == 0);

	char buf[16];
	SInt32 size = 0;
	CHECK(GetCollectionItem(c, 'abcd', 2, &size, buf) == noErr && size == 4 && memcmp(buf, "two", 4) == 0);
	CHECK(GetCollectionItem(c, 'abcd', 9, &size, buf) == collectionItemNotFoundErr);

	// the same tag and ID replaces the data and keeps the count
	CHECK(AddCollectionItem(c, 'abcd', 2, 7, "twelve") == noErr);
	CHECK(CountCollectionItems(c) == 3);
	CHECK(GetCollectionItem(c, 'abcd', 2, &size, buf) == noErr && size == 7);

	SInt32 index = 0, attrs = 0, id = 0;
	CollectionTag tag = 0;
	CHECK(GetCollectionItemInfo(c, 'wxyz', 1, &index, &size, &attrs) == noErr && index == 3 && size == 6 && attrs == 0x40000000);
	CHECK(GetIndexedCollectionItemInfo(c, 1, &tag, &id, &size, &attrs) == noErr && tag == 'abcd' && id == 1 && size == 5);
	CHECK(GetIndexedCollectionItemInfo(c, 4, &tag, &id, &size, &attrs) == collectionIndexRangeErr);
	CHECK(GetIndexedCollectionTag(c, 2, &tag) == noErr && tag == 'wxyz');
	CHECK(GetTaggedCollectionItemInfo(c, 'abcd', 2, &id, &index, &size, &attrs) == noErr && id == 2 && index == 2);
	CHECK(GetTaggedCollectionItem(c, 'abcd', 1, &size, buf) == noErr && size == 5 && memcmp(buf, "one", 4) == 0);
	CHECK(GetIndexedCollectionItem(c, 3, &size, buf) == noErr && size == 6);

	// a locked item can be neither replaced nor removed; clearing the bit allows it again
	CHECK(SetCollectionItemInfo(c, 'abcd', 1, 0x80000000, 0x80000000) == noErr);
	CHECK(AddCollectionItem(c, 'abcd', 1, 1, "x") == collectionItemLockedErr);
	CHECK(RemoveCollectionItem(c, 'abcd', 1) == collectionItemLockedErr);
	CHECK(SetCollectionItemInfo(c, 'abcd', 1, 0x80000000, 0) == noErr);

	Collection copy = CopyCollection(c, NULL);
	CHECK(copy != NULL && copy != c && CountCollectionItems(copy) == 3);
	CHECK(RemoveCollectionItem(c, 'abcd', 1) == noErr && CountCollectionItems(c) == 2 && CountCollectionItems(copy) == 3);
	CHECK(RemoveIndexedCollectionItem(c, 1) == noErr && CountCollectionItems(c) == 1);

	PurgeCollectionTag(copy, 'abcd');
	CHECK(CountCollectionItems(copy) == 1 && CountTaggedCollectionItems(copy, 'wxyz') == 1);
	EmptyCollection(copy);
	CHECK(CountCollectionItems(copy) == 0);

	CHECK(RetainCollection(c) == noErr && GetCollectionRetainCount(c) == 2);
	CHECK(ReleaseCollection(c) == noErr && GetCollectionRetainCount(c) == 1);
	CHECK(ReleaseCollection(c) == noErr);
	DisposeCollection(copy);

	if (g_failures)
		return 1;
	printf("OK\n");
	return 0;
}
