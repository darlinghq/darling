// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#include "iigs_gamepad.h"
#include "iigs_session.h"

#include <dlfcn.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef void (*row_converter)(void *info, const void *row, uint32_t y, uint32_t *pixels, uint32_t count);

/* The entries of the classic screen and of the display that are private to Darling; they are there in 32 bits only. */
static struct {
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char *, const Pattern *, Boolean);
	OSStatus (*mode)(SInt16, SInt16, SInt16, SInt16);
	void (*square)(Boolean);
	OSStatus (*title)(SInt16), (*menu_bar)(SInt16);
	void (*close)(void (*)(void));
	CGError (*memory)(CGDirectDisplayID, void *, size_t);
	CGError (*converter)(CGDirectDisplayID, row_converter, void *);
} screen;

static bool say(const char *what, const char *detail)
{
	fprintf(stderr, "LaunchIIgsApp: %s%s%s\n", what, detail ? ": " : "", detail ? detail : "");
	return false;
}

#pragma mark The screen

/* A line of the screen as the video hardware shows it (Hardware Reference, "Super Hi-Res Graphics") */
static void show_row(void *info, const void *row, uint32_t y, uint32_t *pixels, uint32_t count)
{
	struct iigs_session *session = info;
	if (session->text_on) {
		iigs_text_line(&session->text, y, pixels, count);
		return;
	}
	if (y >= IIGS_SCREEN_ROWS || !iigs_hardware_super_hires(&session->hardware)) {
		for (uint32_t x = 0; x < count; ++x)
			pixels[x] = 0xff000000u;
		return;
	}
	iigs_screen_line(session->memory.ram + IIGS_SCBS, row, y, pixels, count);
}

void iigs_screen_refresh(struct iigs_session *session)
{
	const uint8_t *now = session->memory.ram + IIGS_SCBS;
	bool on = iigs_hardware_super_hires(&session->hardware), text_on = iigs_text_shown(&session->hardware);
	struct iigs_text_screen text;
	if (!session->screen)
		return;
	if (text_on) {
		/* GUESS: about two flashes in a second */
		iigs_text_read(&text, &session->hardware, TickCount() / 16 & 1);
		if (session->text_on && !memcmp(&text, &session->text, sizeof(text)))
			return;
		session->text = text;
	}
	bool changed = text_on || text_on != session->text_on;
	session->text_on = text_on;
	if (!changed && (on == session->shown_on && !memcmp(session->shown, now, sizeof(session->shown))))
		return;
	memcpy(session->shown, now, sizeof(session->shown));
	session->shown_on = on;
	screen.converter(CGMainDisplayID(), show_row, session);
}

/* The managers draw in the standard colors of the mode, whatever the program puts into the palettes: on the machine they draw pixel
 * values, and those stay the same. A pixel value of 640 mode has another color in every other column; the managers get the one
 * between them. */
static void set_colors(bool mode640)
{
	static const uint16_t between[4] = {0x000, 0x808, 0x8f0, 0xfff};
	ColorSpec colors[16];
	int count = mode640 ? 4 : 16;
	for (int i = 0; i < count; ++i) {
		uint16_t color = mode640 ? between[i] : iigs_standard_colors[0][i];
		colors[i].value = (short)i;
		colors[i].rgb = (RGBColor){(unsigned short)((color >> 8 & 15) * 0x1111), (unsigned short)((color >> 4 & 15) * 0x1111),
			(unsigned short)((color & 15) * 0x1111)};
	}
	SetEntries(0, (short)(count - 1), colors);
}

/* The size and depth of the mode over the guest's screen, whose pixels stay */
static bool set_mode(struct iigs_session *session, bool mode640)
{
	static uint8_t pixels[IIGS_SCREEN_BYTES];
	uint8_t *memory = session->memory.ram + IIGS_SCREEN;
	SInt16 across = (SInt16)(session->scale * (mode640 ? 1 : 2)), down = (SInt16)(2 * session->scale);
	memcpy(pixels, memory, sizeof(pixels));
	bool done = screen.mode(mode640 ? 640 : 320, IIGS_SCREEN_ROWS, across, down) == noErr &&
		screen.memory(CGMainDisplayID(), memory, sizeof(pixels)) == kCGErrorSuccess &&
		SetDepth(GetMainDevice(), mode640 ? 2 : 4, 0, 0) == noErr;
	set_colors(mode640);
	if (done)
		screen.converter(CGMainDisplayID(), show_row, session);
	memcpy(memory, pixels, sizeof(pixels));
	return done;
}

static void screen_mode(void *context, bool mode640)
{
	struct iigs_session *session = context;
	if (session->screen && !set_mode(session, mode640))
		say("the screen does not change its mode", NULL);
	/* QDStartUp turns the Super Hi-Res display on, in one piece of memory. */
	session->hardware.new_video |= 0xc0;
}

static bool mouse(void *context, uint16_t *x, uint16_t *y, bool *down)
{
	struct iigs_session *session = context;
	iigs_event_mouse(&session->managers, x, y, down);
	return true;
}

/* A call that waits for the user runs Darling's run loop until it is over, and the blanks of the launcher, which show new colors, do not come
 * then. So every pass of the run loop looks for them. */
static void before_pass(CFRunLoopObserverRef observer, CFRunLoopActivity activity, void *session)
{
	(void)observer;
	(void)activity;
	iigs_screen_refresh(session);
}

static bool watch_colors(struct iigs_session *session)
{
	CFRunLoopObserverContext context = {.info = session};
	CFRunLoopObserverRef observer = CFRunLoopObserverCreate(NULL, kCFRunLoopBeforeTimers, true, 0, before_pass, &context);
	if (!observer)
		return false;
	CFRunLoopAddObserver(CFRunLoopGetMain(), observer, kCFRunLoopCommonModes);
	CFRelease(observer);
	return true;
}

bool iigs_screen_open(struct iigs_session *session)
{
	const struct { const char *name; void **entry; } entries[] = {
		{"_HIClassicScreenBegin", (void **)&screen.begin}, {"_HIClassicScreenSetMode", (void **)&screen.mode},
		{"_HIClassicScreenSetSquareCorners", (void **)&screen.square},
		{"_HIClassicScreenSetTitleBarHeight", (void **)&screen.title}, {"_HIClassicScreenSetMenuBarHeight", (void **)&screen.menu_bar},
		{"_HIClassicScreenSetCloseHandler", (void **)&screen.close},
		{"_CGSDisplaySetFramebufferMemory", (void **)&screen.memory},
		{"_CGSDisplaySetFramebufferRowConverter", (void **)&screen.converter},
	};
	for (size_t i = 0; i < sizeof(entries) / sizeof(*entries); ++i)
		if (!(*entries[i].entry = dlsym(RTLD_DEFAULT, entries[i].name)))
			return say("this Darling has no", entries[i].name);
	/* What the launcher of classic programs says before its program runs */
	static const char *const switches[] = {"_HIDialogsSetClassicProgram", "_HIMenuSetClassicAppleMenu", "_SndSetNullOutputWhenUnavailable"};
	for (size_t i = 0; i < sizeof(switches) / sizeof(*switches); ++i) {
		void (*set)(Boolean) = (__typeof__(set))dlsym(RTLD_DEFAULT, switches[i]);
		if (set)
			set(true);
	}
	void (*set_look)(SInt32) = (void (*)(SInt32))dlsym(RTLD_DEFAULT, "_HIClassicSetControlLook");
	if (set_look)
		set_look(1); /* kHIClassicControlLookClassic: black and white, as the controls of the IIGS are by default */
	FSRef ref;
	ResFileRefNum file;
	if (FSPathMakeRef((const UInt8 *)"/System/Library/Frameworks/Carbon.framework/Versions/A/Resources/ClassicSystem.rsrc", &ref, NULL) != noErr ||
		FSOpenResourceFile(&ref, 0, NULL, fsRdPerm, &file) != noErr)
		return say("the resources of the classic system are not there", NULL);
	if (screen.begin(320, IIGS_SCREEN_ROWS, (SInt16)(2 * session->scale), session->name, NULL, false) != noErr)
		return say("there is no window for the screen", NULL);
	iigs_alert_begin(session);
	screen.close(iigs_close_requested);
	screen.square(true);
	/* Until the Menu Manager starts, the whole screen is the program's. */
	HideMenuBar();
	/* GUESS: 13 lines, as the menu bar has; programs put their first windows 12 or 13 lines below it. */
	screen.title(13);
	screen.menu_bar(13);
	/* The text screen, which a program finds when it starts, needs the wide one for 80 columns. */
	session->screen = set_mode(session, true);
	return (session->screen && watch_colors(session)) || say("the screen has no mode for the program", NULL);
}

#pragma mark What the library asks its embedder

static bool read_time(void *context, struct iigs_clock_time *when)
{
	(void)context;
	time_t now = time(NULL);
	struct tm tm;
	if (!localtime_r(&now, &tm))
		return false;
	*when = (struct iigs_clock_time){(uint16_t)(tm.tm_year + 1900), (uint8_t)(tm.tm_mon + 1), (uint8_t)tm.tm_mday, (uint8_t)tm.tm_hour,
		(uint8_t)tm.tm_min, (uint8_t)(tm.tm_sec > 59 ? 59 : tm.tm_sec), (uint8_t)tm.tm_wday};
	return true;
}

/* GUESS: a sum, as the way that the machine adds up its battery RAM is not in the documents. Nothing here compares it. */
static void battery_checksum(void *context, const uint8_t bytes[252], uint8_t checksum[4])
{
	uint16_t sum = 0;
	(void)context;
	for (unsigned i = 0; i < 252; ++i)
		sum = (uint16_t)(sum + bytes[i]);
	iigs_write(checksum, 2, sum);
	iigs_write(checksum + 2, 2, (uint16_t)~sum);
}

static void beep(void *context)
{
	(void)context;
	SysBeep(30);
}

/* The state is whether the graphics are shown. */
static bool text_state(void *context, bool restore, uint32_t *token)
{
	struct iigs_session *session = context;
	if (restore)
		session->hardware.new_video = (uint8_t)*token;
	else
		*token = session->hardware.new_video;
	return true;
}

/* TLMountVolume and TLTextMountVolume: a sentence in two lines and two buttons, the first for Return. The classic dialogs draw it in the
 * pixels of the screen; an alert of the Dialog Manager would be larger than that. */
static uint16_t mount_volume(void *context, const struct iigs_mount_prompt *prompt)
{
	enum { LINE = 12, WIDTH = 290, HEIGHT = 66, WIDE = 80 };
	struct iigs_session *session = context;
	const Rect places[4] = {{HEIGHT - 26, WIDTH - WIDE - 12, HEIGHT - 12, WIDTH - 12}, {HEIGHT - 26, 12, HEIGHT - 12, 12 + WIDE},
		{8, 12, 8 + LINE, WIDTH - 12}, {8 + LINE, 12, 8 + 2 * LINE, WIDTH - 12}};
	static const uint8_t strings[4] = {2, 3, 0, 1}, kinds[4] = {ctrlItem + btnCtrl, ctrlItem + btnCtrl, statText + itemDisable, statText + itemDisable};
	uint8_t list[2 + 4 * (14 + 256)] = {0, 3}, *at = list + 2;
	for (unsigned i = 0; i < 4; ++i) {
		const uint8_t *text = prompt->strings[strings[i]];
		const short *edges = (const short *)&places[i];
		memset(at, 0, 4);
		for (unsigned edge = 0; edge < 4; ++edge) {
			at[4 + 2 * edge] = (uint8_t)(edges[edge] >> 8);
			at[5 + 2 * edge] = (uint8_t)edges[edge];
		}
		at[12] = kinds[i];
		memcpy(at + 13, text, text[0] + 1u);
		at += 14 + ((text[0] + 1u) & ~1u); /* the next item begins at an even place */
	}
	Handle items = NewHandle(at - list);
	if (!items)
		return 2;
	memcpy(*items, list, (size_t)(at - list));
	Rect screen_box = (**GetMainDevice()).gdRect, box;
	short left = prompt->text ? (short)((screen_box.right - WIDTH) / 2) : (short)prompt->x;
	short top = prompt->text ? (short)((screen_box.bottom - HEIGHT) / 2) : (short)prompt->y;
	left = left < 8 || left > screen_box.right - WIDTH - 8 ? (short)((screen_box.right - WIDTH) / 2) : left;
	top = top < 20 || top > screen_box.bottom - HEIGHT - 8 ? 60 : top;
	SetRect(&box, left, top, (short)(left + WIDTH), (short)(top + HEIGHT));
	CGrafPtr old;
	GDHandle device;
	GetGWorld(&old, &device);
	/* The program may have the graphics switched off, as one that shows text or is between two programs does. */
	uint8_t video = session->hardware.new_video;
	session->hardware.new_video |= 0xc0;
	iigs_screen_refresh(session);
	DialogRef dialog = NewDialog(NULL, &box, "\p", true, dBoxProc, (WindowRef)-1, false, 0, items);
	short item = 2;
	if (dialog) {
		SetDialogDefaultItem(dialog, 1);
		SetDialogCancelItem(dialog, 2);
		InitCursor();
		do
			ModalDialog(NULL, &item);
		while (item != 1 && item != 2);
		DisposeDialog(dialog);
	}
	session->hardware.new_video = video;
	iigs_screen_refresh(session);
	SetGWorld(old, device);
	return item == 1 ? 1 : 2;
}

static uint16_t desk_menu(void *context, uint16_t menu, const struct iigs_desk_menu_entry *entries, size_t count)
{
	return iigs_managers_desk_menu(&((struct iigs_session *)context)->managers, menu, entries, count);
}

static uint16_t desk_window(void *context, struct iigs_desk_window_request *request)
{
	return iigs_managers_desk_window(&((struct iigs_session *)context)->managers, request);
}

#pragma mark The program

static uint8_t *read_file(const char *path, size_t *size)
{
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	struct stat info;
	uint8_t *bytes = NULL;
	*size = 0;
	if (fd < 0)
		return NULL;
	if (!fstat(fd, &info) && S_ISREG(info.st_mode) && info.st_size > 0 && info.st_size < (off_t)IIGS_RAM_SIZE &&
		(bytes = malloc((size_t)info.st_size)) != NULL) {
		ssize_t got;
		while (*size < (size_t)info.st_size && (got = read(fd, bytes + *size, (size_t)info.st_size - *size)) > 0)
			*size += (size_t)got;
		if (*size != (size_t)info.st_size) {
			free(bytes);
			bytes = NULL;
		}
	}
	close(fd);
	return bytes;
}

/* The path of a host file on a volume that is the folder, without the type that a name may carry (os_visible) */
static bool guest_path(const char *folder, const char *volume, const char *path, char *result, size_t size)
{
	char full[PATH_MAX];
	size_t length = strlen(folder);
	if (!realpath(path, full) || strncmp(full, folder, length) || full[length] != '/')
		return false;
	if ((size_t)snprintf(result, size, ":%s:", volume) >= size)
		return false;
	size_t at = strlen(result);
	for (const char *from = full + length + 1; *from && at + 1 < size; ++from)
		result[at++] = *from == '/' ? ':' : *from == ':' ? '/' : *from;
	result[at] = 0;
	char *comma = strrchr(result, ',');
	if (comma && strlen(comma) == 7 && strspn(comma + 1, "0123456789ABCDEFabcdef") == 6 && !strchr(comma, ':'))
		*comma = 0;
	return at + 1 < size;
}

/* A volume of the machine has a name of letters, digits and periods that starts with a letter, of at most 15 (GS/OS Reference,
 * ProDOS file system). */
static void volume_name(const char *folder, char name[16])
{
	const char *leaf = strrchr(folder, '/');
	size_t count = 0;
	for (leaf = leaf ? leaf + 1 : folder; *leaf && count < 15; ++leaf) {
		char c = *leaf;
		bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
		if (letter || (count && ((c >= '0' && c <= '9') || c == '.')))
			name[count++] = c;
	}
	name[count] = 0;
	if (!count)
		strcpy(name, "Disk");
}

/* The system disk. A program's own disk is it when it has a SYSTEM folder, as on the disks that start the machine. For the others it
 * is a folder of the user's, next to the System Folder of the classic programs, which is made when it is first needed. */
static bool open_system_disk(struct iigs_session *session, const char *program_disk)
{
	static const char *const folders[] = {"", "/SYSTEM", "/SYSTEM/DESK.ACCS", "/SYSTEM/DRIVERS", "/SYSTEM/FONTS", "/SYSTEM/LIBS",
		"/SYSTEM/SYSTEM.SETUP", "/SYSTEM/TOOLS"};
	char path[PATH_MAX];
	struct stat info;
	snprintf(path, sizeof(path), "%s/SYSTEM", program_disk);
	const char *home = getenv("HOME");
	if ((!stat(path, &info) && S_ISDIR(info.st_mode)) || !home || *home != '/')
		return true;
	snprintf(path, sizeof(path), "%s/Library", home);
	mkdir(path, 0755);
	snprintf(path, sizeof(path), "%s/Library/Classic", home);
	mkdir(path, 0755);
	for (size_t i = 0; i < sizeof(folders) / sizeof(*folders); ++i) {
		snprintf(path, sizeof(path), "%s/Library/Classic/System Disk%s", home, folders[i]);
		mkdir(path, 0755);
	}
	/* A program may look for the file that the machine boots from (GS/OS Technical Note 1). GUESS: an empty one will do. */
	snprintf(path, sizeof(path), "%s/Library/Classic/System Disk/ProDOS", home);
	int file = open(path, O_WRONLY | O_CREAT | O_EXCL, 0644);
	if (file >= 0)
		close(file);
	snprintf(path, sizeof(path), "%s/Library/Classic/System Disk", home);
	return !iigs_os_register_volume(session->dispatch.os, "System.Disk", path, false) || say("the system disk cannot be opened", path);
}

static bool open_volume(struct iigs_session *session, const struct iigs_launch_options *options, char *program, size_t size)
{
	char full[PATH_MAX], folder[PATH_MAX], name[16];
	if (!realpath(options->program, full))
		return say("no such program", options->program);
	if (options->volume) {
		if (!realpath(options->volume, folder))
			return say("no such folder", options->volume);
	} else {
		strcpy(folder, full);
		*strrchr(folder, '/') = 0;
		if (!*folder)
			return say("a program must be in a folder", full);
	}
	if (!open_system_disk(session, folder))
		return false;
	volume_name(folder, name);
	uint16_t error = iigs_os_register_volume(session->dispatch.os, name, folder, false);
	if (error)
		return say("the folder cannot be the program's disk", folder);
	for (size_t i = 0; i < options->disk_count; ++i) {
		char other[PATH_MAX], disk[16];
		if (!realpath(options->disks[i], other))
			return say("no such folder", options->disks[i]);
		volume_name(other, disk);
		if (iigs_os_register_volume(session->dispatch.os, disk, other, false))
			return say("the folder cannot be a disk, or two disks have one name", other);
	}
	if (!guest_path(folder, name, full, program, size) || iigs_os_set_program(session->dispatch.os, program))
		return say("the program is not on its disk", full);
	/* GUESS: prefix 0 is the program's disk, as when the machine started from it. GS/OS leaves it at the system disk, which most
	 * programs came on (GS/OS Technical Note 10). */
	char root[20];
	snprintf(root, sizeof(root), ":%s:", name);
	iigs_os_set_prefix(session->dispatch.os, 0, root);
	const char **paths = calloc(options->document_count + 1, sizeof(*paths));
	char (*names)[256] = calloc(options->document_count + 1, sizeof(*names));
	bool done = paths && names;
	for (size_t i = 0; done && i < options->document_count; ++i) {
		paths[i] = names[i];
		/* A document elsewhere is on a disk of its own. */
		if (!guest_path(folder, name, options->documents[i], names[i], sizeof(names[i]))) {
			char other[PATH_MAX], disk[24];
			snprintf(disk, sizeof(disk), "Documents%u", (unsigned)i + 1);
			done = realpath(options->documents[i], other) != NULL;
			if (done) {
				*strrchr(other, '/') = 0;
				done = *other && !iigs_os_register_volume(session->dispatch.os, disk, other, false) &&
					guest_path(other, disk, options->documents[i], names[i], sizeof(names[i]));
			}
			if (!done)
				say("the document cannot be opened", options->documents[i]);
		}
	}
	if (done && options->document_count)
		done = iigs_tools_open_files(session->dispatch.tools, paths, options->document_count, options->print) ||
			say("the documents have names that are too long", NULL);
	free(paths);
	free(names);
	return done;
}

bool iigs_session_start(struct iigs_session *session, const struct iigs_launch_options *options)
{
	struct iigs_omf_error error = {0};
	size_t size;
	uint16_t owner;
	char program[1024];
	const char *leaf = strrchr(options->program, '/');
	memset(session, 0, sizeof(*session));
	session->scale = options->scale;
	iigs_clock_start(&session->clock, TickCount());
	snprintf(session->name, sizeof(session->name), "%s", leaf ? leaf + 1 : options->program);
	session->name[strcspn(session->name, ",")] = 0;
	session->bytes = read_file(options->program, &size);
	if (!session->bytes)
		return say("the program cannot be read", options->program);
	if (iigs_end_launch(&session->end, leaf ? leaf + 1 : options->program, session->bytes, size))
		return false;
	session->file = iigs_omf_parse(session->bytes, size, &error);
	if (!session->file)
		return say("not a program for the Apple IIgs", error.message);

	const struct iigs_tools_host host = {.context = session, .missing_toolset = iigs_requests_toolset, .mount_volume = mount_volume,
		.read_time = read_time, .ticks = iigs_run_ticks, .beep = beep, .mouse = mouse,
		.battery_checksum = battery_checksum, .text_state = text_state,
		.desk_window = desk_window, .desk_menu = desk_menu};
	if (!iigs_memory_init(&session->memory) || !(session->dispatch.mm = iigs_mm_create(&session->memory)) ||
		!(session->dispatch.tools = iigs_tools_create(host, NULL)) || !(session->dispatch.os = iigs_os_create()) ||
		iigs_id_new(session->dispatch.mm, 0x1000, &owner))
		return say("there is not enough memory", NULL);
	session->dispatch.unserved = iigs_requests_unserved;
	session->dispatch.unserved_context = session;
	/* The screen comes before anything makes a graphics world, so that it is QuickDraw's main device. */
	if (!iigs_screen_open(session))
		return false;
	session->audio.memory = &session->memory;
	session->sound = (struct iigs_sound){.memory = &session->memory, .doc = &session->hardware.doc, .audio = &session->audio};
	if (!iigs_qd_create(&session->qd, &session->memory, session->dispatch.mm))
		return say("QuickDraw does not start", NULL);
	iigs_managers_create(&session->managers, &session->qd);
	if (!iigs_qd_register(&session->qd, &session->dispatch) ||
		!iigs_managers_register(&session->managers, &session->dispatch) || !iigs_midi_port_create(&session->audio.port) ||
		!iigs_audio_register(&session->audio, &session->dispatch) || !iigs_sound_register(&session->sound, &session->dispatch) ||
		!iigs_arithmetic_register(&session->math, &session->sane, &session->dispatch) || !(session->output = iigs_output_create(&session->sound)))
		return say("the tool sets do not start", NULL);
	session->qd.screen_mode = screen_mode;
	session->qd.screen_context = session;

	iigs_cpu_reset(&session->cpu, &session->memory);
	session->hardware = (struct iigs_hardware){.context = session, .want_key = iigs_run_want_key, .unserved = iigs_requests_register,
		.disk = iigs_run_disk};
	iigs_hardware_install(&session->hardware, &session->memory, &session->cpu);
	iigs_gamepad_open(&session->hardware);
	iigs_text_clear(&session->memory);
	iigs_end_watch(&session->memory);
	if (!open_volume(session, options, program, sizeof(program)))
		return false;
	/* GS/OS Reference, table 2-3: what a program finds in the registers. The stack before its own is the system's. */
	session->cpu.e = false;
	session->cpu.p = IIGS_P_M | IIGS_P_X;
	session->cpu.s = 0x01ff;
	if (!iigs_dispatch_launch(&session->dispatch, &session->cpu, session->file, owner, &session->image, &error))
		return say("the program cannot be loaded", error.message);
	return true;
}

void iigs_session_end(struct iigs_session *session)
{
	iigs_gamepad_close();
	iigs_output_close(session->output);
	iigs_sound_close(&session->sound);
	iigs_audio_close(&session->audio);
	iigs_midi_port_destroy(&session->audio.port);
	iigs_managers_destroy(&session->managers);
	iigs_qd_destroy(&session->qd);
	iigs_loader_clear(&session->dispatch);
	iigs_tools_destroy(session->dispatch.tools);
	iigs_os_destroy(session->dispatch.os);
	iigs_mm_destroy(session->dispatch.mm);
	iigs_memory_free(&session->memory);
	iigs_omf_free(session->file);
	free(session->bytes);
}
