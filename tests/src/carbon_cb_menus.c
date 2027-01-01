// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

static void menuDefinition(short message, MenuRef menu, Rect* bounds, Point where, short* item)
{
	if (message == kMenuSizeMsg)
	{
		SetMenuWidth(menu, 30);
		SetMenuHeight(menu, 20);
	}
}

struct TestPlugin {
	ContextualMenuInterfaceStruct* interface;
	SInt32 selection;
	Boolean cleaned;
};

static OSStatus examine(void* instance, const AEDesc* context, AEDescList* commands)
{
	return AECreateList(NULL, 0, false, commands);
}

static OSStatus selectCommand(void* instance, AEDesc* context, SInt32 command)
{
	((struct TestPlugin*) instance)->selection = command;
	return noErr;
}

static void cleanUp(void* instance)
{
	((struct TestPlugin*) instance)->cleaned = true;
}

static void test_menu_data(MenuRef menu)
{
	MenuItemDataRec values = { .whichData = kMenuItemDataCFString | kMenuItemDataIndent | kMenuItemDataRefcon,
		.cfText = CFSTR("Updated"), .indent = 3, .refcon = 0x5678 };
	MenuItemDataRec copied = { .whichData = values.whichData };
	CHECK(SetMenuItemData(menu, 1, false, &values) == noErr);
	CHECK(CopyMenuItemData(menu, 1, false, &copied) == noErr);
	CHECK(copied.cfText && CFEqual(copied.cfText, values.cfText) && copied.indent == 3 && copied.refcon == 0x5678);
	CHECK(copied.whichData & kMenuItemDataIndent);
	if (copied.cfText)
		CFRelease(copied.cfText);
	CHECK(CopyMenuItemData(menu, 1000, false, &copied) != noErr);
	CHECK(SetMenuItemData(menu, 1, false, NULL) != noErr);

	CGColorSpaceRef colors = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = colors ? CGBitmapContextCreate(NULL, 16, 16, 8, 64, colors, (CGBitmapInfo) kCGImageAlphaPremultipliedLast) : NULL;
	if (context)
	{
		Rect area = { 0, 0, 16, 16 };
		CGContextSetRGBFillColor(context, 1, 0, 0, 1);
		CGContextFillRect(context, CGRectMake(0, 0, 2, 16));
		CHECK(ScrollMenuImage(menu, &area, 4, 0, context) == noErr);
		const UInt8* pixels = CGBitmapContextGetData(context);
		CHECK(pixels && pixels[4 * 4] > 200 && pixels[4 * 4 + 3] > 200);
		CGContextRelease(context);
	}
	if (colors)
		CGColorSpaceRelease(colors);
	CHECK(ScrollMenuImage(menu, NULL, 0, 0, NULL) != noErr);
	SetMenuFlashCount(0);
	SetMenuFlashCount(3);

	ContextualMenuInterfaceStruct interface = { .ExamineContext = examine, .HandleSelection = selectCommand, .PostMenuCleanup = cleanUp };
	struct TestPlugin plugin = { &interface, 0, false };
	AEDesc contextDesc = { typeNull, NULL };
	AEDescList commands = { typeNull, NULL };
	long count = -1;
	CHECK(CMPluginExamineContext(&plugin, &contextDesc, &commands) == noErr);
	CHECK(AECountItems(&commands, &count) == noErr && count == 0);
	CHECK(CMPluginHandleSelection(&plugin, &contextDesc, 99) == noErr && plugin.selection == 99);
	CMPluginPostMenuCleanup(&plugin);
	CHECK(plugin.cleaned);
	AEDisposeDesc(&commands);
}

int main(void)
{
	MenuRef menu = NULL, copy = NULL, custom = NULL;
	MenuDefUPP definition = NewMenuDefUPP(menuDefinition);
	MenuDefSpec spec = { kMenuDefProcPtr, { definition } };
	const MenuCommand command = 'test';
	const OSType creator = 'tst1', tag = 'attr';
	UInt32 attributes = 0;
	UniChar mark = 0;
	MenuBarHandle bar = NULL, other = NULL;
	UInt32 iconType = kMenuNoIcon;
	void* icon = NULL;

	CHECK(!IsValidMenu(NULL));
	CHECK(CreateCustomMenu(&spec, 311, 0, &custom) == noErr && IsValidMenu(custom));
	if (custom)
	{
		CHECK(InvalidateMenuSize(custom) == noErr && IsMenuSizeInvalid(custom));
		CalcMenuSize(custom);
		CHECK(!IsMenuSizeInvalid(custom) && GetMenuWidth(custom) == 30);
		ReleaseMenu(custom);
	}
	DisposeMenuDefUPP(definition);

	CHECK(CreateNewMenu(312, 0, &menu) == noErr);
	if (!menu)
		return 1;
	CHECK(SetMenuExcludesMarkColumn(menu, true) == noErr && GetMenuExcludesMarkColumn(menu));
	CHECK(SetMenuExcludesMarkColumn(menu, false) == noErr && !GetMenuExcludesMarkColumn(menu));
	CHECK(SetMenuTitleIcon(menu, kMenuNoIcon, NULL) == noErr && GetMenuTitleIcon(menu, &iconType, &icon) == noErr);
	CHECK(iconType == kMenuNoIcon && icon == NULL);

	MacAppendMenu(menu, (ConstStr255Param) "\003One");
	MacInsertMenuItem(menu, (ConstStr255Param) "\003Two", 1);
	CHECK(CountMenuItems(menu) == 2);
	CHECK(SetMenuItemCommandID(menu, 1, command) == noErr);
	MacCheckMenuItem(menu, 1, true);
	CHECK(SetMenuCommandMark(menu, command, 0x221a) == noErr);
	CHECK(GetMenuCommandMark(menu, command, &mark) == noErr && mark == 0x221a);
	DisableAllMenuItems(menu);
	CHECK(!IsMenuItemEnabled(menu, 1) && !IsMenuItemEnabled(menu, 2));
	MacEnableMenuItem(menu, 1);
	CHECK(IsMenuItemEnabled(menu, 1) && !IsMenuItemEnabled(menu, 2));
	EnableAllMenuItems(menu);
	CHECK(IsMenuItemEnabled(menu, 2));

	DisableMenuItemIcon(menu, 1);
	CHECK(!IsMenuItemIconEnabled(menu, 1));
	EnableMenuItemIcon(menu, 1);
	CHECK(IsMenuItemIconEnabled(menu, 1));

	attributes = 0x55;
	CHECK(GetMenuItemPropertyAttributes(menu, 1, creator, tag, &attributes) == menuPropertyNotFoundErr && attributes == 0x55);
	CHECK(SetMenuItemProperty(menu, 1, creator, tag, 0, NULL) == noErr);
	CHECK(GetMenuItemPropertyAttributes(menu, 1, creator, tag, &attributes) == noErr && attributes == 1);

	MenuItemDataRec record = { .whichData = kMenuItemDataProperties | kMenuItemDataIndent };
	CHECK(CopyMenuItemData(menu, 1, false, &record) == noErr && record.properties);
	CHECK(!(record.whichData & kMenuItemDataIndent));
	if (record.properties)
	{
		SInt32 index = 0, size = -1, flags = 0;
		CHECK(GetCollectionItemInfo(record.properties, creator, tag, &index, &size, &flags) == noErr);
		CHECK(size == 0 && flags == kCollectionPersistenceMask);
		DisposeCollection(record.properties);
	}
	CalcMenuSize(menu);
	CHECK(!IsMenuSizeInvalid(menu));
	CHECK(AppendMenuItemTextWithCFString(menu, CFSTR("Three"), 0, 0, NULL) == noErr && IsMenuSizeInvalid(menu));
	DeleteMenuItem(menu, 3);
	CHECK(ChangeMenuItemPropertyAttributes(menu, 1, creator, tag, 1, 0) == noErr);
	CHECK(GetMenuItemPropertyAttributes(menu, 1, creator, tag, &attributes) == noErr && (attributes & 1));
	UInt32 data = 123, read = 0;
	ByteCount size = 0;
	const OSType commandTag = 'cmnd';

	CHECK(SetMenuCommandProperty(menu, command, creator, commandTag, sizeof(data), &data) == noErr);
	CHECK(GetMenuItemProperty(menu, 1, creator, commandTag, sizeof(read), &size, &read) == noErr && read == data);
	CHECK(GetMenuCommandPropertySize(menu, command, creator, commandTag, &size) == noErr && size == sizeof(data));
	read = 0;
	CHECK(GetMenuCommandProperty(menu, command, creator, commandTag, sizeof(read), &size, &read) == noErr && read == data);
	CHECK(RemoveMenuCommandProperty(menu, command, creator, commandTag) == noErr);
	CHECK(GetMenuCommandPropertySize(menu, command, creator, commandTag, &size) == menuPropertyNotFoundErr);

	EventRef event = NULL;
	EventMouseButton button = kEventMouseButtonSecondary;

	CHECK(CreateEvent(NULL, kEventClassMouse, kEventMouseDown, GetCurrentEventTime(), 0, &event) == noErr);
	if (event)
	{
		CHECK(SetEventParameter(event, kEventParamMouseButton, typeMouseButton, sizeof(button), &button) == noErr);
		CHECK(IsShowContextualMenuEvent(event));
		ReleaseEvent(event);
	}
	CHECK(EraseMenuBackground(menu, NULL, NULL) != noErr);

	CHECK(InvalidateMenuItems(menu, 0, 1) != noErr);
	CHECK(InvalidateMenuItems(menu, 1, 1) == noErr && IsMenuItemInvalid(menu, 1));
	CHECK(UpdateInvalidMenuItems(menu) == noErr);
	CHECK(InvalidateMenuEnabling(menu) == noErr);

	CHECK(DuplicateMenu(menu, &copy) == noErr && copy && copy != menu);
	if (copy)
	{
		CHECK(CountMenuItems(copy) == 2 && GetMenuID(copy) == GetMenuID(menu));
		CHECK(CopyMenuItems(menu, 2, 2, copy, 1) != noErr);
		CHECK(CopyMenuItems(copy, 1, 2, copy, 1) == noErr && CountMenuItems(copy) == 4);
		CHECK(CountMenuItems(menu) == 2);
		ReleaseMenu(copy);
	}

	MacInsertMenu(menu, 0);
	CHECK(GetMenuHandle(312) == menu);
	InvalMenuBar();
	CHECK(IsMenuBarInvalid(NULL));
	MacDrawMenuBar();
	CHECK(!IsMenuBarInvalid(NULL));
	bar = GetMenuBar();
	CHECK(bar && DuplicateMenuBar(bar, &other) == noErr && other && other != bar);
	if (bar)
		CHECK(DisposeMenuBar(bar) == noErr);
	if (other)
		CHECK(DisposeMenuBar(other) == noErr);
	MacDeleteMenu(312);
	CHECK(GetMenuHandle(312) == NULL);
	CHECK(MacGetMenu(30000) == NULL);
	test_menu_data(menu);
	ReleaseMenu(menu);

	if (!failures)
		puts("PASS carbon_cb_menus");
	return failures != 0;
}
