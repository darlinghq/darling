// Copyright (C) 2026 Lubos Dolezel
//
// The classic Menu Manager (32-bit): RegisterMenuDefinition binds the ID of an 'MDEF' resource to a menu definition function; GetMenu
// then gives a menu made from a 'MENU' resource naming that ID that definition, and a definition registered as NULL is gone again.
// Contract: the Menu Manager Reference (RegisterMenuDefinition, GetMenuDefinition, CalcMenuSize).
// Build: guest-cc.sh -a i386 -t 10.9 -o t classic_register_menu_definition.c -framework Carbon -Wl,-sdk_version,10.5
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

#ifdef __LP64__
int main(void) { printf("PASS classic_register_menu_definition (no 64-bit API)\n"); return 0; }
#else

static int g_sizeCalls;

static void definition(SInt16 message, MenuRef menu, Rect *menuRect, Point hitPt, SInt16 *whichItem)
{
	(void) menu; (void) menuRect; (void) hitPt; (void) whichItem;
	if (message == kMenuSizeMsg)
		g_sizeCalls++;
}

// a 'MENU' resource of id 500 whose definition procedure is the MDEF 600, titled "T" with one item "Go"
static const UInt8 menuData[] = {
	0x01, 0xF4, 0x00, 0x00, 0x00, 0x00, 0x02, 0x58, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF,
	1, 'T', 2, 'G', 'o', 0, 0, 0, 0, 0
};

int main(void)
{
	char dir[] = "/tmp/register_menu_definition_XXXXXX";
	FSRef fileRef;
	FSSpec spec;
	SInt16 refNum = -1;
	char path[256];

	CHECK(mkdtemp(dir) != NULL);
	snprintf(path, sizeof path, "%s/m.rsrc", dir);
	fclose(fopen(path, "w"));
	CHECK(FSPathMakeRef((const UInt8 *) path, &fileRef, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&fileRef, 0, NULL, NULL, &spec, NULL) == noErr);
	FSpCreateResFile(&spec, 'TEST', 'rsrc', 0);
	CHECK(ResError() == noErr);
	refNum = FSpOpenResFile(&spec, fsRdWrPerm);
	CHECK(refNum != -1);
	UseResFile(refNum);
	Handle resource = NewHandle(sizeof menuData);
	CHECK(resource != NULL);
	memcpy(*resource, menuData, sizeof menuData);
	AddResource(resource, 'MENU', 500, "\p");
	CHECK(ResError() == noErr);

	MenuDefSpec registered = { kMenuDefProcPtr, { NewMenuDefUPP(definition) } }, got;
	MenuRef menu = GetMenu(500);
	CHECK(menu != NULL);
	CHECK(GetMenuDefinition(menu, &got) == noErr && got.u.defProc == NULL);
	DisposeMenu(menu);

	CHECK(RegisterMenuDefinition(600, &registered) == noErr);
	menu = GetMenu(500);
	CHECK(menu != NULL);
	CHECK(GetMenuDefinition(menu, &got) == noErr && got.defType == kMenuDefProcPtr && got.u.defProc == registered.u.defProc);
	CalcMenuSize(menu);
	CHECK(g_sizeCalls == 1);
	DisposeMenu(menu);

	MenuDefSpec classSpec = { kMenuDefClassID, { NULL } };
	CHECK(RegisterMenuDefinition(601, &classSpec) == unimpErr);

	CHECK(RegisterMenuDefinition(600, NULL) == noErr);
	menu = GetMenu(500);
	CHECK(menu != NULL && GetMenuDefinition(menu, &got) == noErr && got.u.defProc == NULL);
	DisposeMenu(menu);

	CloseResFile(refNum);
	unlink(path);
	rmdir(dir);
	if (failures)
		return 1;
	printf("PASS classic_register_menu_definition\n");
	return 0;
}

#endif
