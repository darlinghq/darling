// Copyright (C) 2026 Lubos Dolezel
//
// How the Resource Manager compares resource names, for GetNamedResource and Get1NamedResource.
// In Mac OS X the comparison is exact: the documentation of GetNamedResource says that the names are case-sensitive (Resource
// Manager Reference, GetNamedResource). Black-box observation, macOS 10.14.4 and macOS 26.7.3 (tier 2): the exact name finds the
// resource, the same name in another case or without its accent gives NULL and resNotFound.
// The Resource Manager of the classic system ignored case and kept the diacritical marks apart (Inside Macintosh: More
// Macintosh Toolbox, "Resource Manager": "When comparing resource names, the Resource Manager ignores case (but does not
// ignore diacritical marks)"). The launcher of classic programs turns that on with __ResourceManagerUseClassicNames; the exact
// name is still the first choice then.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

extern void __ResourceManagerUseClassicNames(Boolean on);

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// A Pascal string of a C string, kept for a few calls
static ConstStr255Param P(const char *s)
{
	static Str255 ring[8];
	static int next;
	Str255 *p = &ring[next++ & 7];
	size_t n = strlen(s);

	(*p)[0] = (unsigned char) n;
	memcpy(&(*p)[1], s, n);
	return *p;
}

static ResID id_of(Handle h)
{
	ResID id = 0;
	ResType type;
	Str255 name;

	if (!h)
		return -1;
	GetResInfo(h, &id, &type, name);
	return id;
}

static void put32(unsigned char *p, unsigned v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void put16(unsigned char *p, unsigned v) { p[0] = v >> 8; p[1] = v; }

struct res { ResID id; const char *name; };

// A resource file of the 'TEST' resources in the list, each with four bytes of data: the header, 240 reserved bytes, the data,
// then the map with its type list, reference lists and the list of names.
static size_t resource_file(unsigned char *out, const struct res *list, int count)
{
	size_t dataLen = (size_t) count * 8, mapOff = 256 + dataLen;
	size_t typeList = 28, refList = 2 + 8, names = typeList + refList + (size_t) count * 12;
	size_t namesLen = 0, mapLen;

	for (int i = 0; i < count; i++)
		namesLen += 1 + strlen(list[i].name);
	mapLen = names + namesLen;
	memset(out, 0, mapOff + mapLen);
	put32(out, 256); put32(out + 4, (unsigned) mapOff); put32(out + 8, (unsigned) dataLen); put32(out + 12, (unsigned) mapLen);
	for (int i = 0; i < count; i++)
		put32(out + 256 + i * 8, 4);
	unsigned char *m = out + mapOff;
	memcpy(m, out, 16);
	put16(m + 24, (unsigned) typeList); put16(m + 26, (unsigned) names);
	put16(m + 28, 0);
	memcpy(m + 30, "TEST", 4); put16(m + 34, (unsigned) count - 1); put16(m + 36, 2 + 8);
	size_t nameAt = 0;
	for (int i = 0; i < count; i++)
	{
		unsigned char *e = m + typeList + 2 + 8 + i * 12;
		put16(e, (unsigned) list[i].id); put16(e + 2, (unsigned) nameAt);
		e[4] = 0; e[5] = 0; e[6] = (unsigned char) (i * 8 >> 8); e[7] = (unsigned char) (i * 8);
		m[names + nameAt] = (unsigned char) strlen(list[i].name);
		memcpy(m + names + nameAt + 1, list[i].name, strlen(list[i].name));
		nameAt += 1 + strlen(list[i].name);
	}
	return mapOff + mapLen;
}

static void test_names(const char *label)
{
	
	// Mac Roman: 0x8E is e with an acute accent, 0x83 the same capital
	CHECK(id_of(GetNamedResource('TEST', P("TIM.PAL"))) == 128);
	CHECK(id_of(Get1NamedResource('TEST', P("TIM.PAL"))) == 128);
	CHECK(id_of(GetNamedResource('TEST', P("Caf\x8E"))) == 129);
	CHECK(GetNamedResource('TEST', P("Nothing")) == NULL && ResError() == resNotFound);
	CHECK(Get1NamedResource('TEST', P("Nothing")) == NULL && ResError() == resNotFound);
	// The accent is a difference in every system
	CHECK(GetNamedResource('TEST', P("Cafe")) == NULL);
	CHECK(Get1NamedResource('TEST', P("Cafe")) == NULL);
	// A name of the same letters whose case is not the one of two names of one resource each: the exact one is found
	CHECK(id_of(GetNamedResource('TEST', P("Twin"))) == 130);
	CHECK(id_of(GetNamedResource('TEST', P("TWIN"))) == 131);
	CHECK(id_of(Get1NamedResource('TEST', P("Twin"))) == 130);
	CHECK(id_of(Get1NamedResource('TEST', P("TWIN"))) == 131);
}

int main(void)
{
	char dir[] = "/tmp/rmcaseXXXXXX";
	char path[64];
	FSRef file;
	HFSUniStr255 fork;
	ResFileRefNum ref = kResFileNotOpened;
	// Mac Roman: 0x8E is e with an acute accent
	static const struct res list[] = { { 128, "TIM.PAL" }, { 129, "Caf\x8E" }, { 130, "Twin" }, { 131, "TWIN" } };
	unsigned char bytes[1024];

	if (!mkdtemp(dir))
		return 2;
	snprintf(path, sizeof path, "%s/rn.rsrc", dir);
	{
		FILE *f = fopen(path, "wb");
		size_t len = resource_file(bytes, list, 4);
		fwrite(bytes, 1, len, f);
		fclose(f);
	}
	CHECK(FSPathMakeRef((const UInt8 *) path, &file, NULL) == noErr);
	FSGetDataForkName(&fork);
	CHECK(FSOpenResourceFile(&file, fork.length, fork.unicode, fsRdPerm, &ref) == noErr);
	UseResFile(ref);

	// As Mac OS X has it: exact
	test_names("default");
	CHECK(GetNamedResource('TEST', P("tim.pal")) == NULL && ResError() == resNotFound);
	CHECK(GetNamedResource('TEST', P("Tim.Pal")) == NULL);
	CHECK(Get1NamedResource('TEST', P("tim.pal")) == NULL && ResError() == resNotFound);
	CHECK(GetNamedResource('TEST', P("CAF\x8E")) == NULL);
	CHECK(GetNamedResource('TEST', P("twin")) == NULL);

	// As a classic program has it: the case does not matter, the accents do
	__ResourceManagerUseClassicNames(true);
	test_names("classic");
	CHECK(id_of(GetNamedResource('TEST', P("tim.pal"))) == 128);
	CHECK(id_of(GetNamedResource('TEST', P("Tim.Pal"))) == 128);
	CHECK(id_of(Get1NamedResource('TEST', P("tim.pal"))) == 128);
	CHECK(id_of(GetNamedResource('TEST', P("CAF\x83"))) == 129);
	CHECK(id_of(GetNamedResource('TEST', P("caf\x8E"))) == 129);
	CHECK(id_of(GetNamedResource('TEST', P("CAF\x8E"))) == 129);
	CHECK(GetNamedResource('TEST', P("cafe")) == NULL && ResError() == resNotFound);
	CHECK(GetNamedResource('TEST', P("tim.pal2")) == NULL);
	CHECK(GetNamedResource('TEST', P("tim.pa")) == NULL);
	CHECK(GetNamedResource('TEST', P("")) == NULL);
	// a type that has no resources is not found in either way
	CHECK(GetNamedResource('NONE', P("tim.pal")) == NULL);

	// and the setting can be taken back
	__ResourceManagerUseClassicNames(false);
	CHECK(GetNamedResource('TEST', P("tim.pal")) == NULL && ResError() == resNotFound);
	test_names("default again");

	CloseResFile(ref);
	unlink(path);
	rmdir(dir);
	if (g_failures == 0)
		printf("PASS carboncore_named_resource_case\n");
	return g_failures != 0;
}
