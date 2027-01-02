/* SPDX-License-Identifier: GPL-3.0-only */
/* The handles that classic_menus.c reads and makes, on the real zone heap (toolbox_mocks.h) and mocks of Darling's Menu Manager: a MenuHandle, the menu
   color table of MenuCInfo, the menu list of GetMenuBar, SetMenuBar and GetNewMBar (menus with items, and a submenu), and the definition function of a
   menu. A handle of the program holds a 4-byte master pointer that is a guest address; Darling's Resource Manager gives handles of the host's size, but
   for code (the 'MDEF', purgeable) a 4-byte one. Every case runs in a process of its own, with 32-bit addressing and with 24-bit addressing (the flags
   of a master pointer in its top byte, a mask on every address read from a handle), so that one that reads through a wrong pointer fails alone. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "classic_be.h"
#include "classic_glue.h"
#include "classic_grafport.h"
#include "classic_mem.h"
#include "classic_menus.h"
#include "classic_menus_record.h"
#include "classic_reshandle.h"
#include "classic_test.h"
#include "classic_zone.h"
#include "toolbox_mocks.h"

#define TYPE(a, b, c, d) CLASSIC_FOURCC(a, b, c, d)

/* ---- Darling's Menu Manager, as much as these cases use ---- */
struct mmenu {
	int16_t id;
	uint8_t title[32];
};
static struct mmenu pool[8];
static void *bar_menus[4];
static unsigned npool, nbar;

static void *mock_NewMenu(int16_t id, const uint8_t *title)
{
	struct mmenu *m = &pool[npool++];

	m->id = id;
	memcpy(m->title, title, 1u + title[0]);
	return m;
}
static void *mock_GetMenu(int16_t id)
{
	unsigned i;

	for (i = 0; i < npool; i++)
		if (pool[i].id == id)
			return &pool[i];
	return mock_NewMenu(id, (const uint8_t *)"\4Menu");
}
static int32_t mock_RetainMenu(void *m) { (void)m; return 0; }
static int32_t mock_ReleaseMenu(void *m) { (void)m; return 0; }
static void mock_DisposeMenu(void *m) { (void)m; }
static uint16_t mock_CountMenuItems(void *m) { (void)m; return 2; }
static void mock_GetMenuItemText(void *m, uint16_t item, uint8_t *text) { (void)m; memcpy(text, item == 1 ? "\4Open" : "\5Close", item == 1 ? 5 : 6); }
static void mock_GetItemCmd(void *m, uint16_t item, int16_t *cmd) { (void)m; *cmd = item == 1 ? 'O' : 0; }
static void mock_GetItemMark(void *m, uint16_t i, int16_t *mark) { (void)m; (void)i; *mark = 0; }
static void mock_GetItemStyle(void *m, uint16_t i, uint8_t *style) { (void)m; (void)i; *style = 0; }
static int32_t mock_GetMenuItemProperty(void *m, uint16_t i, uint32_t c, uint32_t t, uint32_t n, uint32_t *actual, void *d)
{ (void)m; (void)i; (void)c; (void)t; (void)n; (void)d; *actual = 0; return -1; }  /* no icon */
static void *inserted;
static void mock_InsertMenu(void *m, int16_t before) { (void)before; inserted = m; }
static int getid_calls;
static int16_t mock_GetMenuID(void *m) { getid_calls++; return ((struct mmenu *)m)->id; }
static uint16_t mock_GetMenuWidth(void *m) { (void)m; return 64; }
static uint16_t mock_GetMenuHeight(void *m) { (void)m; return 16; }
static uint8_t mock_IsMenuItemEnabled(void *m, uint16_t item) { (void)m; (void)item; return 1; }
static void mock_GetMenuTitle(void *m, uint8_t *title) { memcpy(title, ((struct mmenu *)m)->title, 1u + ((struct mmenu *)m)->title[0]); }
static void mock_CalcMenuSize(void *m) { (void)m; }
static void *definition_proc;
static int32_t mock_SetMenuDefinition(void *m, const void *spec)
{
	(void)m;
	definition_proc = ((const struct { uint32_t type; void *proc; void *init; } *)spec)->proc;
	return 0;
}
static void mock_SetClassicAppleMenu(uint8_t on) { (void)on; }
static void mock_SetClassicProgram(uint8_t on) { (void)on; }  /* classic_menus_bind tells the Dialog Manager */
static int32_t mock_MenuChoice(void) { return 0; }
static void mock_CFRelease(const void *o) { (void)o; }
static unsigned long mock_CopyBarMenus(void ***menus)
{
	*menus = malloc(sizeof bar_menus);
	memcpy(*menus, bar_menus, sizeof bar_menus);
	return nbar;
}
static void *hier_menu;
static unsigned long mock_CopyHierarchicalMenus(void ***menus)
{
	*menus = malloc(sizeof bar_menus);
	(*menus)[0] = hier_menu;
	return hier_menu != NULL;
}
static void *seen_list_menu; static unsigned long seen_list_count;  /* what the list of Darling was made of */
static void *mock_NewMenuListHandle(void **menus, unsigned long count)
{
	static uint8_t carbon_list[16];

	seen_list_menu = count > 0 ? menus[0] : NULL;
	seen_list_count = count;
	return carbon_list;
}
static void mock_SetMenuBar(void *list) { (void)list; }
static void mock_DisposeHandle(void *h) { (void)h; }
static void mock_ResetMenuColors(void) {}

/* the menu color table of Darling: two entries of 15 words, the last with menu ID -99 */
static uint16_t colors[30] = { 7, 1, 0x1111, 0x1112, 0x1113, 0x1114, 0x1115, 0x1116, 0, 0, 0, 0, 0, 0, 0, 0xFF9D, 0, 0x2221 };
static uint32_t color_seed = 1;
static size_t replaced;
static uint16_t replaced_words[30];
static uint32_t mock_ColorsSeed(void) { return color_seed; }
static size_t mock_ColorsCopy(void *entries, size_t capacity)
{
	if (entries != NULL)
		memcpy(entries, colors, capacity * 30);
	return 2;
}
static void mock_ColorsReplace(const void *entries, size_t count)
{
	replaced = count;
	memcpy(replaced_words, entries, sizeof replaced_words);
}

void (*classic_glue_import(const char *name))(void)
{
	static const struct { const char *n; void (*f)(void); } t[] = {
#define E(n, f) { n, (void (*)(void))f }
		E("NewMenu", mock_NewMenu), E("GetMenu", mock_GetMenu), E("RetainMenu", mock_RetainMenu), E("ReleaseMenu", mock_ReleaseMenu),
		E("DisposeMenu", mock_DisposeMenu), E("CountMenuItems", mock_CountMenuItems), E("GetMenuID", mock_GetMenuID),
		E("GetMenuWidth", mock_GetMenuWidth), E("GetMenuHeight", mock_GetMenuHeight), E("IsMenuItemEnabled", mock_IsMenuItemEnabled),
		E("GetMenuTitle", mock_GetMenuTitle), E("CalcMenuSize", mock_CalcMenuSize), E("SetMenuDefinition", mock_SetMenuDefinition),
		E("_HIMenuSetClassicAppleMenu", mock_SetClassicAppleMenu), E("_HIDialogsSetClassicProgram", mock_SetClassicProgram), E("MenuChoice", mock_MenuChoice), E("CFRelease", mock_CFRelease),
		E("_HICopyMenuBarMenus", mock_CopyBarMenus), E("_HICopyHierarchicalMenus", mock_CopyHierarchicalMenus),
		E("_HINewMenuListHandle", mock_NewMenuListHandle), E("SetMenuBar", mock_SetMenuBar), E("DisposeHandle", mock_DisposeHandle),
		E("_HIResetMenuColors", mock_ResetMenuColors), E("_HIMenuColorsSeed", mock_ColorsSeed), E("_HIMenuColorsCopy", mock_ColorsCopy),
		E("_HIMenuColorsReplace", mock_ColorsReplace),
		E("GetMenuItemText", mock_GetMenuItemText), E("GetItemCmd", mock_GetItemCmd), E("GetItemMark", mock_GetItemMark),
		E("GetItemStyle", mock_GetItemStyle), E("GetMenuItemProperty", mock_GetMenuItemProperty), E("InsertMenu", mock_InsertMenu) };
#undef E
	void (*f)(void) = tb_import(name);
	size_t i;

	for (i = 0; f == NULL && i < sizeof t / sizeof t[0]; i++)
		if (!strcmp(t[i].n, name))
			f = t[i].f;
	if (f == NULL)
		fprintf(stderr, "check_menus_handles: the import %s is not mocked\n", name);
	return f != NULL ? f : (void (*)(void))abort;
}
void *classic_glue_import_data(const char *name) { return (void *)(uintptr_t)classic_glue_import(name); }

static uint32_t ran_at;
static const char *mock_call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result)
{
	(void)ctx; (void)proc_info; (void)args; (void)bufs; (void)nbufs;
	ran_at = proc;
	*result = 0;
	return NULL;
}

/* ---- the cases: each starts on fresh guest memory in a process of its own ---- */
struct point { int16_t v, h; };
static const uint8_t mdef_code[8] = { 0x4E, 0x56, 0x33, 0x33, 0x4E, 0x5E, 0x4E, 0x75 };
static uint8_t *zone_low, *zone_high;

static void setup(void)
{
	static struct classic_glue_env e;
	static struct classic_grafport port_manager;

	tb_add_resource(TYPE('M', 'D', 'E', 'F'), 0, mdef_code, sizeof mdef_code);
	tb_add_resource(TYPE('M', 'D', 'E', 'F'), 5, mdef_code, sizeof mdef_code);
	e = tb.env;
	e.call68k = mock_call68k;
	classic_grafport_install(&port_manager);
	classic_menus_bind(&e, tb.mem + TB_LOWMEM);
	zone_low = tb.mem + TB_ZONE;
	zone_high = zone_low + TB_ZONE_SIZE;
}

static uint32_t address_mask(void) { return tb.env.addr_mask != 0 ? tb.env.addr_mask : 0xFFFFFFFFu; }
/* With 24-bit addressing a locked handle has its flag in the top byte of its master pointer once the zone is published again (the launch does it
   before 68k code runs): the program's handles that a call reads are flagged this way */
static void flag(void *h)
{
	if (tb.addr24) {
		classic24_HLock(h);
		classic_zone_publish(tb.heap.zone);
	}
}
static int in_zone(const void *p) { return (const uint8_t *)p >= zone_low && (const uint8_t *)p < zone_high; }
/* the block that the master pointer of a handle names */
static uint8_t *block_of(const void *handle) { return tb_host(classic_get32(handle) & address_mask()); }
static uint32_t zone_code(uint32_t type, int16_t id)
{
	void *zh = classic24_GetResource((int32_t)type, id);

	return zh != NULL ? classic_get32(zh) & address_mask() : 0;
}

static int case_new_menu(void)
{
	void *h = classic_menu_NewMenu(200, (const uint8_t *)"\4File");
	uint8_t *rec;

	if (h == NULL || !in_zone(h))
		return 1;
	rec = block_of(h);
	return !(in_zone(rec) && classic_get16(rec + CLASSIC_MENUINFO_ID) == 200 && !memcmp(rec + CLASSIC_MENUINFO_DATA, "\4File", 5)
		&& classic_get32(rec + CLASSIC_MENUINFO_PROC) == tb_guest(classic24_GetResource((int32_t)TYPE('M', 'D', 'E', 'F'), 0)));
}

static int case_mc_entry(void)
{
	uint8_t *p = classic_menu_GetMCEntry(7, 1);

	return !(p != NULL && in_zone(p) && classic_get16(p) == 7 && classic_get16(p + 2) == 1 && classic_get16(p + 4) == 0x1111);
}

static int case_mc_get(void)
{
	void *h = classic_menu_GetMCInfo();
	uint8_t *d;

	if (h == NULL)
		return 1;
	d = block_of(h);
	return !(in_zone(d) && classic_get16(d) == 7 && classic_get16(d + 4) == 0x1111 && (int16_t)classic_get16(d + 30) == -99);
}

static int case_mc_set(void)
{
	uint8_t **h = classic_NewHandleClear(60), *d;

	if (h == NULL)
		return 1;
	d = block_of(h);
	classic_put16(d, 9);
	classic_put16(d + 2, 2);
	classic_put16(d + 4, 0x2222);
	classic_put16(d + 30, 0xFF9D);
	flag(h);
	classic_menu_SetMCInfo(h);
	return !(replaced == 1 && replaced_words[0] == 9 && replaced_words[1] == 2 && replaced_words[2] == 0x2222);
}

static int case_mc_push(void)
{
	uint8_t *p = classic_menu_GetMCEntry(7, 1);

	if (p == NULL || !in_zone(p))
		return 1;
	classic_put16(p + 4, 0xABCD);  /* the program writes through MenuCInfo */
	classic_menus_before();
	return !(replaced == 1 && replaced_words[2] == 0xABCD);
}

/* a menu list with the one menu that is in the menu bar */
static void *bar_of_one(uint8_t **menu_handle)
{
	void *h = classic_menu_NewMenu(200, (const uint8_t *)"\4File");

	*menu_handle = h;
	flag(h);
	bar_menus[0] = &pool[0];
	nbar = 1;
	flag(classic_menu_NewMenu(201, (const uint8_t *)"\3Sub"));
	hier_menu = &pool[1];  /* a submenu */
	return classic_menu_GetMenuBar();
}

static int case_get_menu_bar(void)
{
	uint8_t *mh, *list = bar_of_one(&mh), *d;

	if (list == NULL || mh == NULL)
		return 1;
	d = block_of(list);
	if (!(in_zone(d) && classic_get16(d) == 6 && classic_get32(d + 6) == tb_guest(mh)))
		return 1;
	/* the menu's record has its two items, and the submenu is in the list's second part */
	if (memmem(block_of(mh) + CLASSIC_MENUINFO_DATA, 40, "\4Open", 5) == NULL)  /* the items of the menu are in its record */
		return 1;
	return !(classic_get16(d + 12) == 6 && classic_get32(d + 18) != 0 && classic_get32(d + 18) != tb_guest(mh)
		&& in_zone(tb_host(classic_get32(d + 18))) && classic_get16(block_of(tb_host(classic_get32(d + 18))) + CLASSIC_MENUINFO_ID) == 201);
}

static int case_set_menu_bar(void)
{
	uint8_t *mh, *list = bar_of_one(&mh);

	if (list == NULL)
		return 1;
	flag(list);
	classic_menu_SetMenuBar(list);
	if (inserted != &pool[1])
		return 1;
	return !(seen_list_count == 1 && seen_list_menu == &pool[0]);
}

static int case_get_new_mbar(void)
{
	static const uint8_t mbar[4] = { 0, 1, 0, 200 };
	uint8_t *list, *d;

	tb_add_resource(TYPE('M', 'B', 'A', 'R'), 128, mbar, sizeof mbar);
	list = classic_menu_GetNewMBar(128);
	if (list == NULL)
		return 1;
	d = block_of(list);
	return !(in_zone(d) && classic_get16(d) == 6 && classic_get32(d + 6) != 0 && in_zone(tb_host(classic_get32(d + 6))));
}

static int case_resource_definition(void)
{
	static const uint8_t menu_res[12] = { 0, 200, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0 };  /* the ID of the menu definition function at offset 6 */
	const int zoned = tb.env.base != NULL || tb.addr24;  /* else the 32-bit process with no base: Darling's own handle, of the code resource's size */
	uint8_t *h, *rec;
	uint32_t want_proc, want_at;
	struct point hit = { 0, 0 };
	struct { int16_t top, left, bottom, right; } rect = { 0, 0, 10, 10 };
	int16_t item = 0;

	tb_add_resource(TYPE('M', 'E', 'N', 'U'), 200, menu_res, sizeof menu_res);
	h = classic_menu_GetMenu(200);
	if (h == NULL)
		return 1;
	flag(h);
	rec = block_of(h);
	if (tb.addr24)
		classic_zone_publish(tb.heap.zone);  /* the code's handle was locked by the resolving */
	want_proc = zoned ? tb_guest(classic24_GetResource((int32_t)TYPE('M', 'D', 'E', 'F'), 5)) : tb_resource_handle(TYPE('M', 'D', 'E', 'F'), 5);
	if (classic_get32(rec + CLASSIC_MENUINFO_PROC) != want_proc || want_proc == 0 || definition_proc == NULL)
		return 1;
	tb_churn();  /* the Memory Manager makes room: code that was not locked would be purged or moved */
	((void (*)(int16_t, void *, void *, struct point, int16_t *))definition_proc)(0, &pool[0], &rect, hit, &item);
	want_at = zoned ? zone_code(TYPE('M', 'D', 'E', 'F'), 5) : tb_guest(tb_resource_bytes(TYPE('M', 'D', 'E', 'F'), 5));
	if (ran_at != want_at || ran_at == 0 || memcmp(tb_host(ran_at), mdef_code, sizeof mdef_code) != 0)
		return 1;
	if (zoned)
		return !(in_zone(tb_host(ran_at)) && (classic_zone_get_state(tb.heap.zone, want_proc) & CLASSIC_FLAG_LOCKED) != 0);
	return !tb_resource_locked(TYPE('M', 'D', 'E', 'F'), 5);
}

/* The routines that a PowerPC program imports (classic_menus.c: the SYNCED ones, the forwarded ones of CFM_FORWARDS, Get and SetControlData) take their
   argument words as pointers and handles. In a window a word is a guest address and Carbon needs the host's: each routine must refuse and give Carbon
   nothing, with paramErr from one that returns an OSStatus and 0 from the others (a handle, a count, a selection), never a value that a program would take
   for an address or for success. Without a window the guest's address is the host's and the routines run as before. */
typedef uint32_t (*word_fn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static int refused_as(const char *name, uint32_t want)
{
	word_fn fn = (word_fn)classic_menu_cfm_routine(name, NULL);

	return fn != NULL && fn(0x00012340u, 1, 0x00012350u, 0, 0, 0, 0, 0, 0, 0) == want;
}
static int case_forward_window(void)
{
	const uint32_t param_err = (uint32_t)(int32_t)-50;
	const unsigned made = npool;

	if (classic_menu_cfm_routine("GetMenuID", NULL) == NULL)
		return 1;
	if (tb.env.base == NULL)
		return 0;  /* no window: nothing to refuse */
	return !(refused_as("GetMenuID", 0) && refused_as("CreateNewMenu", param_err) && refused_as("AcquireRootMenu", 0)
		&& refused_as("CountMenuItems", 0) && refused_as("NewMenu", 0) && refused_as("MenuSelect", 0) && refused_as("SetControlData", param_err)
		&& refused_as("GetControlData", param_err) && getid_calls == 0 && npool == made);
}

static const struct { const char *name; int (*run)(void); } cases[] = {
	{ "a new menu: its record is in the program's zone, whatever the host's pointer is", case_new_menu },
	{ "MenuCInfo: an entry is found in the table, in the program's zone", case_mc_entry },
	{ "GetMCInfo: a copy of the table, read through its master pointer", case_mc_get },
	{ "SetMCInfo: the table the program gives goes to Darling", case_mc_set },
	{ "MenuCInfo: what the program wrote goes to Darling before a call", case_mc_push },
	{ "GetMenuBar: the list names the handle of the menu", case_get_menu_bar },
	{ "SetMenuBar: the menu of the list is found", case_set_menu_bar },
	{ "GetNewMBar: the list names a menu", case_get_new_mbar },
	{ "the imports of a PowerPC program in a window: each is refused, with paramErr or 0, and gives Carbon nothing", case_forward_window },
	{ "GetMenu: the definition function is the copy in the program's zone, and runs there", case_resource_definition },
};

int main(void)
{
	size_t i;
	int mode;

	for (mode = 0; mode < 2; mode++) {
		for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
			pid_t pid;
			int status = 0, refused;
			char label[200];

			fflush(stdout);
			if ((pid = fork()) == 0) {
				tb.addr24 = mode;
				tb.host_handles = 1;  /* Darling's handles are the host's size, a 64-bit host also at base 0 */
				if ((refused = tb_open()) != 0)
					_exit(refused);
				setup();
				if (mode)
					classic_zone_publish(tb.heap.zone);  /* the launch does it before 68k code runs: flags in the master pointers */
				refused = cases[i].run();
				fflush(stdout);
				_exit(refused);
			}
			waitpid(pid, &status, 0);
			snprintf(label, sizeof label, "%s (%s addressing)", cases[i].name, mode ? "24-bit" : "32-bit");
			CHECK(label, WIFEXITED(status) && WEXITSTATUS(status) == 0);
		}
	}
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
