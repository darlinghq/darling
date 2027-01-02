// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_hardware.h"

#include <string.h>

/* Bits of the shadow register that keep an area from being copied (Hardware Reference, table 2-1) */
enum { NO_TEXT1 = 0x01, NO_HIRES1 = 0x02, NO_HIRES2 = 0x04, NO_SUPER = 0x08, NO_AUX_HIRES = 0x10, NO_TEXT2 = 0x20, NO_IO = 0x40 };
enum { SCAN_BIT = 0x20, SCAN_ON = 0x02 }; /* of $C023 and $C032 */
enum { LINES = 262, FIRST_LINE = 0xfa, BLANK_LINE = 192, BYTES_OF_LINE = 65 };

static bool copied(const struct iigs_hardware *hardware, unsigned bank, unsigned page)
{
	uint8_t off = hardware->shadow;
	if (page >= 0x04 && page < 0x08)
		return !(off & NO_TEXT1);
	if (page >= 0x08 && page < 0x0c)
		return !(off & NO_TEXT2);
	if (page < 0x20 || page >= 0xa0)
		return false;
	if (bank && !(off & NO_SUPER))
		return true;
	if (page >= 0x60 || (bank && (off & NO_AUX_HIRES)))
		return false;
	return !(off & (page < 0x40 ? NO_HIRES1 : NO_HIRES2));
}

/* Hardware Reference, chapter 3, and IIgs Technical Note 30: the bank that a page of bank $00 below $C000 is in */
static unsigned bank_of(const struct iigs_hardware *hardware, unsigned page, bool write)
{
	if (page < 0x02)
		return hardware->aux_zero;
	if (hardware->store80 && ((page >= 0x04 && page < 0x08) || (hardware->hires && page >= 0x20 && page < 0x40)))
		return hardware->page2;
	return write ? hardware->aux_write : hardware->aux_read;
}

/* The pages follow the register, so that memory that is not copied costs nothing. */
static void map(struct iigs_hardware *hardware)
{
	bool rom = (hardware->memory->page[0xff00] & IIGS_PAGE_TRAP) != 0;
	for (unsigned bank = 0; bank < 2; ++bank) {
		uint8_t *pages = hardware->memory->page + (bank << 8);
		for (unsigned page = 0; page < 0xa0; ++page)
			pages[page] = (uint8_t)((pages[page] & ~IIGS_PAGE_SHADOW) | (copied(hardware, bank, page) ? IIGS_PAGE_SHADOW : 0));
		if (!bank)
			for (unsigned page = 0; page < 0xc0; ++page)
				pages[page] = (uint8_t)((pages[page] & ~IIGS_PAGE_IO) |
					(bank_of(hardware, page, false) || bank_of(hardware, page, true) ? IIGS_PAGE_IO : 0));
		pages[0xc0] = (uint8_t)((pages[0xc0] & ~IIGS_PAGE_IO) | (hardware->shadow & NO_IO ? 0 : IIGS_PAGE_IO));
		if (!rom)
			continue;
		/* The language card (Hardware Reference, chapter 3) and bit 6 of the shadow register */
		uint8_t rom_page = IIGS_PAGE_IO | IIGS_PAGE_TRAP | IIGS_PAGE_READONLY;
		for (unsigned page = 0xc1; page <= 0xff; ++page) {
			uint8_t mapping = rom_page;
			if (hardware->shadow & NO_IO)
				mapping = 0;
			else if (page >= 0xd0 && hardware->lc_ram)
				mapping = IIGS_PAGE_IO;
			else if (page >= 0xd0 && hardware->lc_write)
				mapping = IIGS_PAGE_IO | IIGS_PAGE_TRAP;
			pages[page] = (uint8_t)((pages[page] & ~(IIGS_PAGE_TRAP | IIGS_PAGE_READONLY | IIGS_PAGE_IO)) | mapping);
		}
	}
}

uint8_t iigs_hardware_state(const struct iigs_hardware *hardware)
{
	return (uint8_t)(hardware->aux_zero << 7 | hardware->page2 << 6 | hardware->aux_read << 5 | hardware->aux_write << 4 |
		!hardware->lc_ram << 3 | hardware->lc_bank2 << 2 | hardware->internal_rom);
}

void iigs_hardware_set_state(struct iigs_hardware *hardware, uint8_t state)
{
	if (state == iigs_hardware_state(hardware))
		return;
	hardware->aux_zero = state & 0x80;
	hardware->page2 = state & 0x40;
	hardware->aux_read = state & 0x20;
	hardware->aux_write = state & 0x10;
	hardware->lc_ram = !(state & 0x08);
	hardware->lc_bank2 = state & 0x04;
	hardware->internal_rom = state & 0x01;
	map(hardware);
}

/* Hardware Reference, table 3-1; the second read in a row lets the program write. */
static void language_switch(struct iigs_hardware *hardware, unsigned number, bool write)
{
	unsigned mode = number & 3;
	hardware->lc_bank2 = !(number & 8);
	hardware->lc_ram = mode == 0 || mode == 3;
	if (!(number & 1))
		hardware->lc_write = false;
	else if (!write && hardware->lc_prewrite)
		hardware->lc_write = true;
	hardware->lc_prewrite = !write && (number & 1);
	map(hardware);
}

static uint32_t language_ram(const struct iigs_hardware *hardware, uint32_t address)
{
	uint32_t bank = (address >> 16 & 1) | hardware->aux_zero;
	unsigned offset = (uint16_t)address;
	/* Hardware Reference, figure 3-4: block 1 is the memory at $C000, which the registers cover. */
	if (!hardware->lc_bank2 && offset < 0xe000)
		offset -= 0x1000;
	return bank << 16 | offset;
}

static void shadow_write(void *context, uint32_t address, uint8_t value)
{
	struct iigs_hardware *hardware = context;
	hardware->memory->ram[0xe00000u | (address & 0x1ffffu)] = value;
}

/* IIgs Technical Note 39: 262 lines of 65 counts, of which the first six before line 0 and the 64 after the last lie in the
   vertical blank. The time is that of the processor, so a program that waits for a line sees each of them pass. */
static uint64_t beam_count(const struct iigs_hardware *hardware)
{
	uint64_t micro = hardware->cpu->cycles * 1000 / (iigs_hardware_speed(hardware) / 1000);
	return micro * 100 / 98;
}

static void beam(const struct iigs_hardware *hardware, unsigned *line, unsigned *column)
{
	uint64_t count = beam_count(hardware) % (LINES * BYTES_OF_LINE);
	*line = (unsigned)(count / BYTES_OF_LINE);
	*column = (unsigned)(count % BYTES_OF_LINE);
}

/* Toolbox Reference 2, chapter 16: bit 6 of the control byte of a line. GUESS: the interrupt comes at the beginning of the line. */
uint64_t iigs_hardware_scan(struct iigs_hardware *hardware)
{
	enum { ABOVE = 0x100 - FIRST_LINE, ROWS = 200, BYTES = 0xe19d00, ASKS = 0x40 };
	const uint8_t *bytes = hardware->memory->ram + BYTES;
	uint64_t line = beam_count(hardware) / BYTES_OF_LINE;
	/* A call that took long, or another speed */
	if (hardware->scan_seen > line || !hardware->scan_enabled)
		hardware->scan_seen = line;
	if (line - hardware->scan_seen > LINES)
		hardware->scan_seen = line - LINES;
	while (hardware->scan_seen < line) {
		unsigned y = (unsigned)(++hardware->scan_seen % LINES) - ABOVE;
		hardware->scan_line |= y < ROWS && hardware->new_video & 0x80 && bytes[y] & ASKS;
	}
	uint64_t speed = iigs_hardware_speed(hardware) / 1000, micro = ((line + 1) * BYTES_OF_LINE * 98 + 99) / 100;
	return (micro * speed + 999) / 1000 - hardware->cpu->cycles;
}

static uint8_t flag(bool on)
{
	return on ? 0x80 : 0;
}

/* The soft switches of the video that a read or a write moves (table E-5) */
static bool video_switch(struct iigs_hardware *hardware, unsigned number)
{
	switch (number) {
	case 0x50: hardware->text = false; break;
	case 0x51: hardware->text = true; break;
	case 0x52: hardware->mixed = false; break;
	case 0x53: hardware->mixed = true; break;
	case 0x54: hardware->page2 = false; break;
	case 0x55: hardware->page2 = true; break;
	case 0x56: hardware->hires = false; break;
	case 0x57: hardware->hires = true; break;
	default:
		/* The annunciators, to which nothing is connected */
		return number >= 0x58 && number <= 0x5f;
	}
	return true;
}

/* The program looks for a disk. GUESS: a program that finds none gives up within some seconds, so one that goes on for IIGS_DISK_SECONDS of
   the machine's time, without a second's rest and without a look at the keyboard, does so for good. */
static void look_for_disk(struct iigs_hardware *hardware, uint32_t address, bool write)
{
	uint64_t now = hardware->cpu->cycles, second = iigs_hardware_speed(hardware);
	if (!hardware->disk_last || now - hardware->disk_last > second)
		hardware->disk_first = now;
	hardware->disk_last = now ? now : 1;
	if (now - hardware->disk_first < IIGS_DISK_SECONDS * second)
		return;
	hardware->disk_first = now;
	if (hardware->disk)
		hardware->disk(hardware->context, address, write);
}

/* What the head of an empty drive reads. GUESS: noise that makes bytes at the usual rate, 32 microseconds for each (Hardware Reference,
   table 7-6), and never the $D5 that every mark on a disk begins with. Until there is a new byte, bit 7 is clear. */
static uint8_t disk_noise(struct iigs_hardware *hardware)
{
	enum { BYTE_TIME = 32, MARK = 0xd5 };
	uint64_t now = hardware->cpu->cycles;
	uint8_t noise = hardware->disk_noise;
	if ((now - hardware->disk_byte) * 1000000 < (uint64_t)BYTE_TIME * iigs_hardware_speed(hardware))
		return noise & 0x7f;
	hardware->disk_byte = now;
	noise = (uint8_t)(noise * 5 + 0x37);
	hardware->disk_noise = noise;
	return (noise | 0x80) == MARK ? MARK ^ 1 : noise | 0x80;
}

/* The disk port at $C0E0 to $C0EF (Hardware Reference, chapter 7, with the corrections of IIgs Technical Note 30): each access sets a
   switch, and then an even address reads and an odd one writes the register that Q6, Q7 and the drive's switch choose. */
static uint8_t disk_port(struct iigs_hardware *hardware, uint32_t address, bool write, uint8_t value)
{
	enum { DRIVE_ON = 0x20, SENSE = 0x80, READY = 0xff };
	unsigned number = address & 0xf;
	switch (number >> 1) {
	case 4: hardware->drive = number & 1; break;
	case 6: hardware->disk_q6 = number & 1; break;
	case 7: hardware->disk_q7 = number & 1; break;
	default: break; /* the motor of the head, and which drive: both are empty */
	}
	if (hardware->drive && number >= 0xc)
		look_for_disk(hardware, address, write);
	if (write) {
		if (number & 1 && hardware->disk_q6 && hardware->disk_q7 && !hardware->drive)
			hardware->disk_mode = value & 0x1f;
		return 0;
	}
	if (number & 1)
		return 0;
	if (hardware->disk_q7)
		return hardware->disk_q6 ? 0 : READY; /* what is written goes nowhere */
	/* GUESS: the sense line of an empty drive is high, which a program takes for a disk that must not be written to. */
	if (hardware->disk_q6)
		return (uint8_t)(SENSE | (hardware->drive ? DRIVE_ON : 0) | hardware->disk_mode);
	return hardware->drive ? disk_noise(hardware) : 0;
}

static void report(struct iigs_hardware *hardware, uint32_t address, bool write)
{
	unsigned number = address & 0xff;
	if (!hardware->reported[number] && hardware->unserved)
		hardware->unserved(hardware->context, address, write);
	hardware->reported[number] = true;
}

/* Firmware Reference, Appendix E, MOUSEDATA: the register gives the way to the right and then the way down, each in the low seven bits with
   a sign. IIgs Technical Note 25: bit 7 is set while a button is up, the second one with the way to the right; the mouse has one button.
   GUESS: the sign makes a two's complement, and one step is a pixel. */
static uint8_t mouse_data(struct iigs_hardware *hardware)
{
	enum { FURTHEST = 63 };
	int *way = hardware->mouse_second ? &hardware->mouse_y : &hardware->mouse_x;
	bool down = hardware->mouse_second && hardware->mouse_button;
	int step = *way > FURTHEST ? FURTHEST : *way < -FURTHEST ? -FURTHEST : *way;
	if (hardware->mouse_full) {
		*way -= step;
		if (hardware->mouse_second)
			hardware->mouse_full = hardware->mouse_x || hardware->mouse_y;
		hardware->mouse_second = !hardware->mouse_second;
	} else {
		step = 0;
	}
	return (uint8_t)(flag(!down) | ((unsigned)step & 0x7f));
}

/* Firmware Reference, Appendix E, PTRIG and PADDL0: an access of $C070 starts a timer for each paddle, and bit 7 of the paddle's register is set
   until that one ends. GUESS: 11 microseconds for each step of the position, so 2.8 milliseconds at most; the manuals at hand give no time.
   GUESS: the start of timers that still run starts them again. */
enum { MIDDLE = 128, MOST = 255, STICK_PADDLES = 2 };

/* The paddles are on the side of the machine that runs at 1 MHz: at the fast speed an access waits to get in step with it and then takes
   one of its cycles (Technical Note 68). A loop of a program that counts while a timer runs depends on it: without the wait it is about
   a tenth faster, and the far end of the joystick no longer fits in a byte. GUESS: half a slow cycle for the wait, 3 fast cycles in all. */
static void slow_access(const struct iigs_hardware *hardware)
{
	enum { MORE = 3 };
	if (hardware->speed & 0x80)
		((struct iigs_cpu *)hardware->cpu)->cycles += MORE;
}

static void start_paddles(struct iigs_hardware *hardware)
{
	slow_access(hardware);
	hardware->paddles_started = hardware->cpu->cycles;
	hardware->paddles_used = true;
}

static bool paddle_runs(const struct iigs_hardware *hardware, unsigned paddle)
{
	const struct iigs_pad *pad = &hardware->pad;
	/* Without a second stick the other two have nothing connected, so that their timers never end. */
	if (paddle >= STICK_PADDLES && !(pad->attached && pad->second))
		return true;
	if (!hardware->paddles_used)
		return false;
	unsigned position;
	/* A stick of a controller that is out of the middle wins over the keys. */
	if (paddle >= STICK_PADDLES || (pad->attached && (pad->paddle[0] != MIDDLE || pad->paddle[1] != MIDDLE))) {
		position = pad->paddle[paddle];
	} else {
		int way = paddle ? hardware->stick_y : hardware->stick_x;
		position = way < 0 ? 0 : way ? MOST : MIDDLE;
	}
	uint64_t passed = hardware->cpu->cycles - hardware->paddles_started, speed = iigs_hardware_speed(hardware);
	/* The longest takes much less than a second; that also keeps the product small. */
	return passed < speed && passed * 1000000 < (uint64_t)position * IIGS_PADDLE_STEP * speed;
}

/* The plain key is a button only for a program that has asked for the paddles in the last second. One that looked for a joystick when it
   started and then takes text has to find Command up when the user types that key. */
static bool stick_button(const struct iigs_hardware *hardware)
{
	return hardware->stick_button && hardware->paddles_used &&
		hardware->cpu->cycles - hardware->paddles_started < iigs_hardware_speed(hardware);
}

static bool pad_button(const struct iigs_hardware *hardware, unsigned button)
{
	return hardware->pad.attached && hardware->pad.buttons >> button & 1;
}

static uint8_t io_read(void *context, uint32_t address)
{
	struct iigs_hardware *hardware = context;
	if ((uint16_t)address >= 0xc100)
		return hardware->memory->ram[(uint16_t)address >= 0xd000 && hardware->lc_ram ? language_ram(hardware, address) :
			0xff0000u | (uint16_t)address];
	if ((uint16_t)address < 0xc000)
		return hardware->memory->ram[bank_of(hardware, address >> 8, false) << 16 | (uint16_t)address];
	unsigned number = address & 0xff, line, column;
	if (number < 0x10) {
		hardware->disk_last = 0;
		if (!(hardware->key & 0x80) && hardware->want_key)
			hardware->want_key(hardware->context);
		return hardware->key;
	}
	if (video_switch(hardware, number)) {
		if (hardware->store80)
			map(hardware);
		return 0;
	}
	if (number >= 0x80 && number <= 0x8f) {
		language_switch(hardware, number, false);
		return 0;
	}
	if (number >= 0xe0 && number <= 0xef)
		return disk_port(hardware, address, false, 0);
	switch (number) {
	case 0x10:
		hardware->key &= 0x7f;
		return (uint8_t)(flag(hardware->key_down) | hardware->key);
	case 0x11: return flag(hardware->lc_bank2);
	case 0x12: return flag(hardware->lc_ram);
	case 0x13: return flag(hardware->aux_read);
	case 0x14: return flag(hardware->aux_write);
	case 0x15: return flag(hardware->internal_rom);
	case 0x16: return flag(hardware->aux_zero);
	case 0x17: return flag(hardware->slot3_rom);
	case 0x18: return flag(hardware->store80);
	case 0x19:
		beam(hardware, &line, &column);
		/* The blank starts at line 192 in every mode (Technical Note 39), and bit 7 is set outside of it. */
		return flag(line >= 0x100 - FIRST_LINE && line < 0x100 - FIRST_LINE + BLANK_LINE);
	case 0x1a: return flag(hardware->text);
	case 0x1b: return flag(hardware->mixed);
	case 0x1c: return flag(hardware->page2);
	case 0x1d: return flag(hardware->hires);
	case 0x1e: return flag(hardware->alternate_charset);
	case 0x1f: return flag(hardware->column80);
	case 0x21: return hardware->monochrome;
	case 0x22: return hardware->text_color;
	/* Hardware Reference, table 4-1. The interrupts of other sources do not show here. */
	case 0x23:
		return (uint8_t)(flag(hardware->scan_line && hardware->scan_enabled) | (hardware->scan_line ? SCAN_BIT : 0) |
			(hardware->scan_enabled ? SCAN_ON : 0));
	case 0x24: return mouse_data(hardware);
	case 0x25: return hardware->modifiers;
	/* KMSTATUS in the same appendix; the interrupts that it could enable are off. */
	case 0x27: return (uint8_t)(flag(hardware->mouse_full) | (hardware->mouse_second ? 2 : 0));
	case 0x29: return hardware->new_video;
	case 0x2b: return hardware->language;
	case 0x2e:
		beam(hardware, &line, &column);
		return (uint8_t)((line + FIRST_LINE) >> 1);
	case 0x2f:
		beam(hardware, &line, &column);
		return (uint8_t)(((line + FIRST_LINE) & 1) << 7 | (column ? 0x3f + column : 0));
	case 0x30:
		if (hardware->speaker)
			hardware->speaker(hardware->context);
		return 0;
	case 0x34: return hardware->border;
	case 0x35: return hardware->shadow;
	case 0x36: return hardware->speed;
	case 0x37: return hardware->dma_bank;
	case 0x3c: case 0x3d: case 0x3e: case 0x3f: return iigs_doc_read(&hardware->doc, number - 0x3c);
	case 0x61: return flag(hardware->button || (hardware->modifiers & IIGS_KEY_COMMAND) || stick_button(hardware) || pad_button(hardware, 0));
	case 0x62: return flag((hardware->modifiers & IIGS_KEY_OPTION) || pad_button(hardware, 1));
	case 0x31: return hardware->disk_interface;
	case 0x32: return 0;
	case 0x68: return iigs_hardware_state(hardware);
	/* Firmware Reference, appendix D: switches 2 and 3. The joystick has two buttons, and a second one brings the third. */
	case 0x60: return 0;
	case 0x63: return flag(hardware->pad.second && pad_button(hardware, 2));
	case 0x64: case 0x65: case 0x66: case 0x67:
		slow_access(hardware);
		return flag(paddle_runs(hardware, number - 0x64));
	case 0x70:
		start_paddles(hardware);
		return 0;
	default:
		report(hardware, address, false);
		return 0;
	}
}

static void io_write(void *context, uint32_t address, uint8_t value)
{
	struct iigs_hardware *hardware = context;
	if ((uint16_t)address >= 0xc100) {
		if ((uint16_t)address >= 0xd000 && hardware->lc_write)
			hardware->memory->ram[language_ram(hardware, address)] = value;
		return;
	}
	if ((uint16_t)address < 0xc000) {
		address = bank_of(hardware, address >> 8, true) << 16 | (uint16_t)address;
		hardware->memory->ram[address] = value;
		if (hardware->memory->page[address >> 8] & IIGS_PAGE_SHADOW)
			shadow_write(hardware, address, value);
		return;
	}
	unsigned number = address & 0xff;
	if (number >= 0x80 && number <= 0x8f) {
		language_switch(hardware, number, true);
		return;
	}
	if (video_switch(hardware, number)) {
		if (hardware->store80)
			map(hardware);
		return;
	}
	if (number >= 0xe0 && number <= 0xef) {
		(void)disk_port(hardware, address, true, value);
		return;
	}
	if (number >= 0x10 && number < 0x20) {
		hardware->key &= 0x7f;
		return;
	}
	switch (number) {
	case 0x00: case 0x01:
		hardware->store80 = number & 1;
		map(hardware);
		break;
	case 0x02: case 0x03:
		hardware->aux_read = number & 1;
		map(hardware);
		break;
	case 0x04: case 0x05:
		hardware->aux_write = number & 1;
		map(hardware);
		break;
	/* Native code answers for the ROM of a slot whichever is chosen. */
	case 0x06: case 0x07: hardware->internal_rom = number & 1; break;
	case 0x08: case 0x09:
		hardware->aux_zero = number & 1;
		map(hardware);
		break;
	case 0x0a: case 0x0b: hardware->slot3_rom = number & 1; break;
	case 0x0c: hardware->column80 = false; break;
	case 0x0d: hardware->column80 = true; break;
	/* Firmware Reference, Appendix E, alternate character set switches. */
	case 0x0e: hardware->alternate_charset = false; break;
	case 0x0f: hardware->alternate_charset = true; break;
	case 0x21: hardware->monochrome = value; break;
	case 0x22: hardware->text_color = value; break;
	case 0x23:
		(void)iigs_hardware_scan(hardware); /* the lines up to here count with the old state */
		hardware->scan_enabled = value & SCAN_ON;
		break;
	case 0x29: hardware->new_video = value; break;
	case 0x2b: hardware->language = value; break;
	case 0x30:
		if (hardware->speaker)
			hardware->speaker(hardware->context);
		break;
	case 0x34: hardware->border = value; break;
	case 0x35:
		hardware->shadow = value;
		map(hardware);
		break;
	case 0x36: hardware->speed = value; break;
	/* Hardware Reference, table 7-2: the other bits read as zero. */
	case 0x31: hardware->disk_interface = value & 0xc0; break;
	/* SCANINT in the same appendix: a zero in bit 5 ends the interrupt of a line. */
	case 0x32:
		if (!(value & SCAN_BIT))
			hardware->scan_line = hardware->scan_served = false;
		break;
	case 0x68: iigs_hardware_set_state(hardware, value); break;
	case 0x70: start_paddles(hardware); break;
	/* The bank of cards that access the memory themselves, of which there are none */
	case 0x37: hardware->dma_bank = value; break;
	case 0x3c: case 0x3d: case 0x3e: case 0x3f: iigs_doc_write(&hardware->doc, number - 0x3c, value); break;
	default: report(hardware, address, true); break;
	}
}

uint32_t iigs_hardware_speed(const struct iigs_hardware *hardware)
{
	return hardware->speed & 0x80 ? IIGS_CYCLES_FAST : IIGS_CYCLES_SLOW;
}

void iigs_hardware_key(struct iigs_hardware *hardware, uint8_t character)
{
	hardware->key = character | 0x80;
}

void iigs_hardware_mouse(struct iigs_hardware *hardware, int x, int y, bool down)
{
	enum { FAR = 1024 };
	if (!x && !y && down == hardware->mouse_button)
		return;
	/* A program that does not look at the register is not told of all the way since its start later on. */
	x += hardware->mouse_x;
	y += hardware->mouse_y;
	hardware->mouse_x = x > FAR ? FAR : x < -FAR ? -FAR : x;
	hardware->mouse_y = y > FAR ? FAR : y < -FAR ? -FAR : y;
	hardware->mouse_button = down;
	hardware->mouse_full = true;
}

void iigs_hardware_stick(struct iigs_hardware *hardware, int x, int y, bool button)
{
	hardware->stick_x = x;
	hardware->stick_y = y;
	hardware->stick_button = button;
}

void iigs_hardware_pad(struct iigs_hardware *hardware, const struct iigs_pad *pad)
{
	hardware->pad = *pad;
}

void iigs_hardware_install(struct iigs_hardware *hardware, struct iigs_memory *memory, const struct iigs_cpu *cpu)
{
	hardware->memory = memory;
	hardware->cpu = cpu;
	hardware->key = hardware->modifiers = 0;
	hardware->key_down = hardware->button = false;
	hardware->scan_enabled = hardware->scan_line = hardware->scan_served = false;
	hardware->scan_seen = 0;
	hardware->mouse_x = hardware->mouse_y = 0;
	hardware->mouse_full = hardware->mouse_second = hardware->mouse_button = false;
	hardware->stick_x = hardware->stick_y = 0;
	hardware->stick_button = hardware->paddles_used = false;
	memset(&hardware->pad, 0, sizeof(hardware->pad));
	hardware->text = true;
	/* GUESS: white on black; the user of the machine chooses the colors in its Control Panel. */
	hardware->text_color = 0xf0;
	hardware->aux_read = hardware->aux_write = hardware->aux_zero = hardware->internal_rom = hardware->slot3_rom = false;
	/* Hardware Reference, chapter 3: a reset leaves the second bank, with the ROM for reading and the memory for writing. */
	hardware->lc_ram = hardware->lc_prewrite = false;
	hardware->lc_bank2 = hardware->lc_write = true;
	/* What a program finds when GS/OS starts it. GUESS: the fast speed, memory in one piece without the old video pages copied,
	   and the bank latch off; the manuals give the meaning of the bits and not these values. */
	hardware->speed = 0x80;
	hardware->new_video = 0x01;
	hardware->shadow = NO_HIRES1 | NO_HIRES2 | NO_AUX_HIRES | NO_SUPER;
	iigs_doc_start(&hardware->doc);
	hardware->drive = hardware->disk_q6 = hardware->disk_q7 = false;
	hardware->disk_interface = hardware->disk_mode = hardware->disk_noise = 0;
	hardware->disk_byte = hardware->disk_first = hardware->disk_last = 0;
	memset(hardware->reported, 0, sizeof(hardware->reported));
	memory->context = hardware;
	memory->io_read = io_read;
	memory->io_write = io_write;
	memory->shadow_write = shadow_write;
	memory->page[0xe0c0] |= IIGS_PAGE_IO;
	memory->page[0xe1c0] |= IIGS_PAGE_IO;
	map(hardware);
}
