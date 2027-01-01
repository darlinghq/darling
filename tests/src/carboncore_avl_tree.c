// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static unsigned disposed;

static SInt32 compare(AVLTreePtr tree, const void* first, const void* second, AVLNodeType type)
{
	int a = *(const int*) first, b = *(const int*) second;
	return (a > b) - (a < b);
}

static UInt32 item_size(AVLTreePtr tree, const void* data)
{
	return sizeof(int);
}

static void dispose_item(AVLTreePtr tree, const void* data)
{
	++disposed;
}

static OSErr walk(AVLTreePtr tree, const void* data, AVLVisitStage stage, AVLNodeType type,
	UInt32 level, SInt32 balance, void* context)
{
	if (stage == kAVLInOrder)
		++*(unsigned*) context;
	return balance >= -1 && balance <= 1 ? noErr : paramErr;
}

int main(void)
{
	AVLCompareItemsUPP comparator = NewAVLCompareItemsUPP(compare);
	AVLItemSizeUPP size_callback = NewAVLItemSizeUPP(item_size);
	AVLDisposeItemUPP cleanup = NewAVLDisposeItemUPP(dispose_item);
	AVLWalkUPP visitor = NewAVLWalkUPP(walk);
	AVLTreePtr tree = NULL;
	int first = 1, second = 2, third = 3, found = 0;
	UInt32 count = 0, size = 0;
	unsigned visited = 0;
	void* context = NULL;
	CHECK(AVLInit(0, comparator, size_callback, cleanup, &count, &tree) == noErr);
	CHECK(AVLGetRefcon(tree, &context) == noErr && context == &count);
	CHECK(InvokeAVLCompareItemsUPP(tree, &first, &second, kAVLIsTree, comparator) < 0);
	CHECK(InvokeAVLItemSizeUPP(tree, &first, size_callback) == sizeof(first));
	InvokeAVLDisposeItemUPP(tree, &found, cleanup);
	CHECK(disposed == 1);
	CHECK(InvokeAVLWalkUPP(tree, &first, kAVLInOrder, kAVLIsLeaf, 0, 0, &visited, visitor) == noErr && visited == 1);
	CHECK(AVLCount(tree, &count) == noErr && count == 0);
	CHECK(AVLInsert(tree, &third) == noErr && AVLInsert(tree, &first) == noErr && AVLInsert(tree, &second) == noErr);
	CHECK(AVLInsert(tree, &first) == errItemAlreadyInTree);
	CHECK(AVLCount(tree, &count) == noErr && count == 3);
	CHECK(AVLGetIndItem(tree, 2, &found, &size) == noErr && found == second && size == sizeof(second));
	CHECK(AVLFind(tree, &third, &found, &size) == noErr && found == third);
	CHECK(AVLWalk(tree, visitor, kLeftToRight, &visited) == noErr && visited == 4);
	CHECK(AVLRemove(tree, &first, &found, &size) == noErr && found == first);
	CHECK(AVLFind(tree, &first, &found, &size) == errItemNotFoundInTree);
	CHECK(AVLDispose(&tree, kLeftToRight) == noErr);
	DisposeAVLWalkUPP(visitor);
	DisposeAVLDisposeItemUPP(cleanup);
	DisposeAVLItemSizeUPP(size_callback);
	DisposeAVLCompareItemsUPP(comparator);
	return 0;
}
