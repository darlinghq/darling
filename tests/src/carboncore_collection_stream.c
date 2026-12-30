// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

struct stream {
	unsigned char bytes[4096];
	Size length, offset;
};

static OSErr write_stream(SInt32 size, void* data, void* context)
{
	struct stream* stream = context;
	if (size < 0 || size > (Size) sizeof(stream->bytes) - stream->length)
		return paramErr;
	if (size)
		memcpy(stream->bytes + stream->length, data, size);
	stream->length += size;
	return noErr;
}

static OSErr read_stream(SInt32 size, void* data, void* context)
{
	struct stream* stream = context;
	if (size < 0 || size > stream->length - stream->offset)
		return eofErr;
	if (size)
		memcpy(data, stream->bytes + stream->offset, size);
	stream->offset += size;
	return noErr;
}

int main(void)
{
	Collection source = NewCollection(), target = NewCollection();
	Handle bytes = NewHandle(0);
	CHECK(source && target && bytes);
	CHECK(AddCollectionItem(source, 0x74657374, 1, 3, "abc") == noErr);
	CHECK(AddCollectionItem(source, 0x74657374, 2, 0, "") == noErr);
	CHECK(SetCollectionItemInfo(source, 0x74657374, 1, 1, 1) == noErr);
	CollectionFlattenUPP writer = NewCollectionFlattenUPP(write_stream);
	CollectionFlattenUPP reader = NewCollectionFlattenUPP(read_stream);
	struct stream stream = {{0}, 0, 0};
	CHECK(FlattenCollection(source, writer, &stream) == noErr && stream.length > 3);
	CHECK(UnflattenCollection(target, reader, &stream) == noErr && CountCollectionItems(target) == 2);
	char result[3];
	SInt32 size = sizeof(result);
	CHECK(GetCollectionItem(target, 0x74657374, 1, &size, result) == noErr && memcmp(result, "abc", 3) == 0);
	EmptyCollection(target);
	stream.length = stream.offset = 0;
	CHECK(FlattenPartialCollection(source, writer, &stream, 1, 1) == noErr);
	CHECK(UnflattenCollection(target, reader, &stream) == noErr && CountCollectionItems(target) == 1);
	EmptyCollection(target);
	CHECK(FlattenCollectionToHdl(source, bytes) == noErr && GetHandleSize(bytes) > 0);
	CHECK(UnflattenCollectionFromHdl(target, bytes) == noErr && CountCollectionItems(target) == 2);
	CHECK(UnflattenCollectionFromHdl(target, NULL) != noErr);

	// The flattened bytes, as Mac OS X 10.14 writes them for the same items
	static const unsigned char expected[] = {
		0, 1, 0, 0, 0x40, 0, 0, 0, 0, 0, 0, 2,
		'o', 't', 'h', 'r', 0xff, 0xff, 0xff, 0xfe, 0x40, 0, 0, 0, 0, 0, 0, 12,
		't', 'e', 's', 't', 0, 0, 0, 7, 0x40, 0, 0, 0, 0, 0, 0, 4,
		0, 0, 0, 16, 0, 0, 0, 3, 'a', 'b', 'c', 0, 0, 0, 0, 4, 'w', 'x', 'y', 'z'};
	Collection measured = NewCollection();
	CHECK(AddCollectionItem(measured, 'test', 7, 3, "abc") == noErr);
	CHECK(AddCollectionItem(measured, 'othr', -2, 4, "wxyz") == noErr);
	CHECK(FlattenCollectionToHdl(measured, bytes) == noErr && GetHandleSize(bytes) == sizeof(expected));
	CHECK(memcmp(*bytes, expected, sizeof(expected)) == 0);
	// The stream replaces what the collection holds
	CHECK(AddCollectionItem(target, 'gone', 1, 1, "g") == noErr);
	CHECK(UnflattenCollectionFromHdl(target, bytes) == noErr && CountCollectionItems(target) == 2);
	(*bytes)[1] = 2;
	CHECK(UnflattenCollectionFromHdl(target, bytes) == collectionVersionErr && CountCollectionItems(target) == 0);
	DisposeCollection(measured);
	CHECK(GetNewCollection(29999) == NULL);
	DisposeCollectionFlattenUPP(reader);
	DisposeCollectionFlattenUPP(writer);
	DisposeHandle(bytes);
	DisposeCollection(target);
	DisposeCollection(source);
	return 0;
}
