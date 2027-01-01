// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_firmware.h"
#include "iigs_hardware.h"

#include <string.h>

/* The usual addresses of the vectors in $E1/00xx are $E1/02xx. */
#define VECTORS 0xe10000u
#define SAVED_VECTORS 0xe10200u
enum { JML = 0x5c };

static iigs_firmware_handler utility, output, missing, gone, unhandled, system_failure, busy_flag;

/* The entries that programs can call or jump to. The manual's lists also have bytes that are data; those are in iigs_firmware_install. */
static const struct iigs_firmware_entry entries[] = {
	/* The serial ports (chapter 5) */
	{0xc100, "serial port 1 initialization", missing}, {0xc105, "serial port 1 input", missing}, {0xc107, "serial port 1 output", missing},
	{0xc200, "serial port 2 initialization", missing}, {0xc205, "serial port 2 input", missing}, {0xc207, "serial port 2 output", missing},
	/* The screen and the keyboard; AUXMOVE and XFER are in appendix D. */
	{FW_VIDEO_START, "80-column firmware initialization", iigs_firmware_screen}, {FW_BASIC_IN, "BASICIN", iigs_firmware_input},
	{FW_BASIC_OUT, "BASICOUT", iigs_firmware_screen}, {0xc311, "AUXMOVE", utility}, {0xc314, "XFER", missing},
	/* The mouse (chapter 10), SmartPort (chapter 7), the Disk II port (chapter 6) and BASIC (chapter 3) */
	{0xc400, "BINITENTRY", missing}, {0xc405, "BASICINPUT", missing}, {0xc407, "BASICOUTPUT", missing},
	{0xc50a, "ProDOS block device", missing}, {0xc50d, "SmartPort", missing},
	{0xc600, "Disk II start", gone}, {0xc65e, "Disk II start", gone},
	{0xe000, "BASIC cold start", gone}, {0xe003, "BASIC warm start", gone},
	/* Appendix C */
	{0xf800, "PLOT", iigs_firmware_graphics}, {0xf80e, "PLOT1", iigs_firmware_graphics}, {0xf819, "HLINE", iigs_firmware_graphics},
	{0xf828, "VLINE", iigs_firmware_graphics}, {0xf832, "CLRSCR", iigs_firmware_graphics}, {0xf836, "CLRTOP", iigs_firmware_graphics},
	{0xf847, "GBASCALC", iigs_firmware_graphics}, {0xf85f, "NXTCOL", iigs_firmware_graphics}, {0xf864, "SETCOL", iigs_firmware_graphics},
	{0xf871, "SCRN", iigs_firmware_graphics}, {0xf88c, "INSDS1.2", missing}, {0xf88e, "INSDS2", missing}, {0xf890, "GET816LEN", utility},
	{0xf8d0, "INSTDSP", missing}, {0xf940, "PRNTYX", output}, {0xf941, "PRNTAX", output}, {0xf944, "PRNTX", output},
	{0xf948, "PRBLNK", output}, {0xf94a, "PRBL2", output}, {0xf953, "PCADJ", utility}, {0xf962, "TEXT2COPY", utility},
	{0xfa40, "OLDIRQ", missing}, {0xfa4c, "BREAK", gone}, {0xfa59, "OLDBRK", gone}, {0xfa62, "RESET", gone}, {0xfaa6, "PWRUP", gone},
	{0xfaba, "SLOOP", gone}, {0xfad7, "REGDSP", missing}, {0xfb1e, "PREAD", utility}, {0xfb21, "PREAD4", utility},
	{0xfb2f, "INIT", iigs_firmware_screen}, {0xfb39, "SETTXT", iigs_firmware_screen}, {0xfb40, "SETGR", iigs_firmware_screen},
	{0xfb4b, "SETWND", iigs_firmware_screen}, {0xfb51, "SETWND2", iigs_firmware_screen}, {0xfb5b, "TABV", iigs_firmware_screen},
	{0xfb60, "APPLEII", iigs_firmware_screen}, {0xfb6f, "SETPWRC", utility}, {0xfb78, "VIDWAIT", output}, {0xfb88, "KBDWAIT", output},
	{0xfbc1, "BASCALC", iigs_firmware_screen}, {0xfbdd, "BELL1", utility}, {0xfbe2, "BELL1.2", utility}, {0xfbe4, "BELL2", utility},
	{0xfbf0, "STORADV", iigs_firmware_screen}, {0xfbf4, "ADVANCE", iigs_firmware_screen}, {0xfbfd, "VIDOUT", iigs_firmware_screen},
	{0xfc10, "BS", iigs_firmware_screen}, {0xfc1a, "UP", iigs_firmware_screen}, {0xfc22, "VTAB", iigs_firmware_screen},
	{0xfc24, "VTABZ", iigs_firmware_screen}, {0xfc42, "CLREOP", iigs_firmware_screen}, {0xfc58, "HOME", iigs_firmware_screen},
	{0xfc62, "CR", iigs_firmware_screen}, {0xfc66, "LF", iigs_firmware_screen}, {0xfc70, "SCROLL", iigs_firmware_screen},
	{0xfc9c, "CLREOL", iigs_firmware_screen}, {0xfc9e, "CLREOLZ", iigs_firmware_screen}, {0xfca8, "WAIT", utility},
	{0xfcb4, "NXTA4", utility}, {0xfcba, "NXTA1", utility}, {0xfcc9, "HEADR", utility},
	{0xfd0c, "RDKEY", iigs_firmware_input}, {0xfd10, "FD10", iigs_firmware_input}, {0xfd18, "RDKEY1", iigs_firmware_input},
	{FW_KEY_IN, "KEYIN", iigs_firmware_input}, {0xfd35, "RDCHAR", iigs_firmware_input}, {0xfd67, "GETLNZ", iigs_firmware_input},
	{0xfd6a, "GETLN", iigs_firmware_input}, {0xfd6c, "GETLN0", iigs_firmware_input}, {0xfd6f, "GETLN1", iigs_firmware_input},
	{0xfd8b, "CROUT1", output}, {0xfd8e, "CROUT", output}, {0xfd92, "PRA1", output}, {0xfdda, "PRBYTE", output}, {0xfde3, "PRHEX", output},
	{0xfded, "COUT", output}, {FW_CHARACTER_OUT, "COUT1", iigs_firmware_screen}, {0xfdf6, "COUTZ", iigs_firmware_screen},
	{0xfe1f, "IDROUTINE", utility}, {0xfe2c, "MOVE", utility}, {0xfe5e, "LIST", gone}, {0xfe80, "SETINV", iigs_firmware_screen},
	{0xfe84, "SETNORM", iigs_firmware_screen}, {0xfe89, "SETKBD", utility}, {0xfe8b, "INPORT", missing}, {0xfe93, "SETVID", utility},
	{0xfe95, "OUTPORT", missing}, {0xfeb6, "GO", missing}, {0xfecd, "WRITE", utility}, {0xfefd, "READ", utility}, {0xff2d, "PRERR", output},
	{0xff3a, "BELL", output}, {0xff3f, "RESTORE", utility}, {0xff4a, "SAVE", utility}, {0xff58, "IORTS", utility}, {0xff59, "OLDRST", gone},
	{0xff65, "MON", gone}, {0xff69, "MONZ", gone}, {0xff6c, "MONZ2", gone}, {0xff70, "MONZ4", gone}, {0xff8a, "DIG", missing},
	{0xffa7, "GETNUM", missing}, {0xffad, "NXTCHR", missing}, {0xffbe, "TOSUB", missing}, {0xffc7, "ZMODE", utility},
	/* Appendix D. Those of the calls of tool sets and of the operating system are the dispatcher's. */
	{0xe10010, "INTMGRV", missing}, {0xe10014, "COPMGRV", gone}, {0xe10018, "ABORTMGRV", gone}, {0xe1001c, "SYSDMGRV", system_failure},
	{0xe10020, "IRQ.APTALK", unhandled}, {0xe10024, "IRQ.SERIAL", unhandled}, {IIGS_VECTOR_SCAN, "IRQ.SCAN", unhandled},
	{0xe1002c, "IRQ.SOUND", unhandled}, {IIGS_VECTOR_BLANK, "IRQ.VBL", unhandled}, {0xe10034, "IRQ.MOUSE", unhandled},
	{0xe10038, "IRQ.QTR", unhandled}, {0xe1003c, "IRQ.KBD", unhandled}, {0xe10040, "IRQ.RESPONSE", unhandled},
	{0xe10044, "IRQ.SRQ", unhandled}, {0xe10048, "IRQ.DSKACC", unhandled}, {0xe1004c, "IRQ.FLUSH", unhandled},
	{0xe10050, "IRQ.MICRO", unhandled}, {0xe10054, "IRQ.1SEC", unhandled}, {0xe10058, "IRQ.EXT", unhandled}, {0xe1005c, "IRQ.OTHER", unhandled},
	{0xe10060, "CUPDATE", missing}, {0xe10064, "INCBUSYFLG", busy_flag}, {0xe10068, "DECBUSYFLG", busy_flag},
	{IIGS_VECTOR_BELL, "BELLVECTOR", unhandled}, {0xe10070, "BREAKVECTOR", unhandled}, {0xe10074, "TRACEVECTOR", unhandled},
	{0xe10078, "STEPVECTOR", unhandled}, {0xe10080, "TOWRITEBR", missing}, {0xe10084, "TOREADBR", missing}, {0xe10088, "TOWRITETIME", missing},
	{0xe1008c, "TOREADTIME", missing}, {0xe10090, "TOCTRL.PANEL", missing}, {0xe10094, "TOBRAMSETUP", missing},
	{0xe10098, "TOPRINTMSG8", missing}, {0xe1009c, "TOPRINTMSG16", missing}, {0xe100a0, "CTRLYVECTOR", missing}, {0xe100a4, "TOTEXTPG2DA", missing},
};

const struct iigs_firmware_entry *iigs_firmware_entry(size_t index)
{
	return index < sizeof(entries) / sizeof(*entries) ? &entries[index] : NULL;
}

static bool in_rom(uint32_t address)
{
	return (uint16_t)address >= 0xc100 && (address >> 16 == 0 || address >> 16 == 0xff);
}

static const struct iigs_firmware_entry *find(uint32_t address)
{
	/* The ROM is also in bank $FF (Hardware Reference, figure 3-1). */
	if (in_rom(address))
		address = (uint16_t)address;
	size_t lower = 0, upper = sizeof(entries) / sizeof(*entries);
	while (lower < upper) {
		size_t index = lower + (upper - lower) / 2;
		if (entries[index].address == address)
			return &entries[index];
		if (entries[index].address < address)
			lower = index + 1;
		else
			upper = index;
	}
	return NULL;
}

bool iigs_firmware_owns(uint32_t address)
{
	return in_rom(address) || (address >> 8 == VECTORS >> 8 && find(address));
}

/* The vectors that calls of tool sets and of the operating system jump to */
static const uint8_t call_vectors[] = {0x00, 0x04, 0x08, 0x0c, 0xa8, 0xb0};

uint32_t iigs_firmware_saved(uint32_t address)
{
	return address >> 8 == SAVED_VECTORS >> 8 ? VECTORS | (address & 0xff) : address;
}

uint32_t iigs_firmware_vector(const struct iigs_memory *memory, uint32_t vector)
{
	return iigs_read(memory->ram + vector + 1, 3);
}

void iigs_firmware_set_vector(struct iigs_memory *memory, uint32_t vector, uint32_t target)
{
	memory->ram[vector] = JML;
	iigs_write(memory->ram + vector + 1, 3, target ? target : SAVED_VECTORS | (vector & 0xff));
}

bool iigs_firmware_patched(const struct iigs_memory *memory, uint32_t vector, uint32_t *target)
{
	if (memory->ram[vector] != JML)
		return false;
	*target = iigs_firmware_vector(memory, vector);
	return *target && *target != (SAVED_VECTORS | (vector & 0xff));
}

void iigs_firmware_reset_vectors(struct iigs_memory *memory)
{
	for (size_t i = 0; i < sizeof(call_vectors); ++i)
		iigs_firmware_set_vector(memory, VECTORS | call_vectors[i], 0);
	for (size_t i = 0; i < sizeof(entries) / sizeof(*entries); ++i) {
		if (entries[i].address >= VECTORS)
			iigs_firmware_set_vector(memory, entries[i].address, 0);
	}
}

void iigs_firmware_install(struct iigs_dispatch *dispatch, struct iigs_memory *memory)
{
	uint8_t *ram = memory->ram;
	/* GS/OS Reference, table 2-1: which operating system runs, and which was started */
	ram[0xe100bc] = dispatch->os ? 1 : 0xff;
	ram[0xe100bd] = dispatch->os != NULL;
	if (memory->page[0xff00] & IIGS_PAGE_TRAP)
		return;
	iigs_firmware_reset_vectors(memory);
	memory->page[SAVED_VECTORS >> 8] |= IIGS_PAGE_TRAP;
	for (unsigned page = 0xffc1; page <= 0xffff; ++page)
		memory->page[page] |= IIGS_PAGE_READONLY | IIGS_PAGE_TRAP;
	memory->page[0xff00] |= IIGS_PAGE_TRAP;
	/* Table B-1, the names of the registers at RTBL, and the RTS at IORTS: what programs read there */
	static const uint8_t names[] = {'A' | 0x80, 'X' | 0x80, 'Y' | 0x80, 'P' | 0x80, 'S' | 0x80};
	uint8_t *rom = ram + 0xff0000;
	rom[0xfbb3] = 0x06;
	rom[0xfbbf] = 0x00;
	rom[0xfbc0] = 0xe0;
	rom[0xff58] = 0x60;
	memcpy(rom + 0xfb19, names, sizeof(names));
	if (memory->page[0xe0c0] & IIGS_PAGE_IO) {
		/* With the registers, bank $00 has the ROM or the language card there. They look at bank $FF when they are written to. */
		memory->io_write(memory->context, 0xe0c035, memory->io_read(memory->context, 0xe0c035));
	} else {
		memcpy(ram + 0xc100, rom + 0xc100, 0x3f00);
		for (unsigned page = 0xc1; page <= 0xff; ++page)
			memory->page[page] |= IIGS_PAGE_READONLY | IIGS_PAGE_TRAP;
	}
	/* The full screen as the text window, and the Monitor's routines for input and output */
	ram[FW_WINDOW_WIDTH] = 40;
	ram[FW_WINDOW_BOTTOM] = 24;
	ram[FW_INVERSE] = 0xff;
	iigs_write(ram + FW_BASE, 2, 0x400);
	iigs_write(ram + FW_OUTPUT, 2, FW_CHARACTER_OUT);
	iigs_write(ram + FW_INPUT, 2, FW_KEY_IN);
}

uint8_t iigs_firmware_get(struct iigs_cpu *cpu, uint32_t address)
{
	const struct iigs_memory *memory = cpu->memory;
	uint8_t page = memory->page[address >> 8];
	if (page & IIGS_PAGE_UNMAPPED)
		return 0;
	return page & IIGS_PAGE_IO ? memory->io_read(memory->context, address) : memory->ram[address];
}

void iigs_firmware_put(struct iigs_cpu *cpu, uint32_t address, uint8_t value)
{
	struct iigs_memory *memory = cpu->memory;
	uint8_t page = memory->page[address >> 8];
	if (page & (IIGS_PAGE_UNMAPPED | IIGS_PAGE_READONLY))
		return;
	if (page & IIGS_PAGE_IO) {
		memory->io_write(memory->context, address, value);
		return;
	}
	memory->ram[address] = value;
	if (page & IIGS_PAGE_SHADOW)
		memory->shadow_write(memory->context, address, value);
}

uint16_t iigs_firmware_word(struct iigs_cpu *cpu, uint16_t address)
{
	uint8_t low = iigs_firmware_get(cpu, address);
	return (uint16_t)(low | iigs_firmware_get(cpu, address + 1u) << 8);
}

void iigs_firmware_put_word(struct iigs_cpu *cpu, uint16_t address, uint16_t value)
{
	iigs_firmware_put(cpu, address, (uint8_t)value);
	iigs_firmware_put(cpu, address + 1u, (uint8_t)(value >> 8));
}

uint8_t iigs_firmware_switch(struct iigs_cpu *cpu, uint16_t address)
{
	return cpu->memory->page[address >> 8] & IIGS_PAGE_IO ? iigs_firmware_get(cpu, address) : 0;
}

void iigs_firmware_set_switch(struct iigs_cpu *cpu, uint16_t address)
{
	if (cpu->memory->page[address >> 8] & IIGS_PAGE_IO)
		iigs_firmware_put(cpu, address, 0);
}

void iigs_firmware_a(struct iigs_cpu *cpu, uint8_t value)
{
	cpu->a = (uint16_t)((cpu->a & 0xff00) | value);
}

/* RTS or RTL */
static bool leave(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, bool rtl)
{
	uint8_t bytes[3];
	unsigned size = rtl ? 3 : 2;
	for (unsigned i = 0; i < size; ++i) {
		cpu->s = (uint16_t)(cpu->e ? 0x100 | ((cpu->s + 1) & 0xff) : cpu->s + 1);
		if (!iigs_guest_read(cpu->memory, cpu->s, bytes + i, 1)) {
			dispatch->result.stop = IIGS_DISPATCH_BAD_FRAME;
			return false;
		}
	}
	cpu->pc = (uint16_t)(iigs_read(bytes, 2) + 1);
	if (rtl)
		cpu->pbr = bytes[2];
	return true;
}

bool iigs_firmware_finish(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, enum iigs_firmware_done done)
{
	static const enum iigs_dispatch_stop stops[] = {
		[FW_WAIT] = IIGS_DISPATCH_TEXT_INPUT, [FW_FAILED] = IIGS_DISPATCH_BAD_FRAME, [FW_MISSING] = IIGS_DISPATCH_MISSING,
		[FW_GONE] = IIGS_DISPATCH_FIRMWARE,
	};
	if (done == FW_SUSPENDED)
		return true;
	if (done == FW_DONE)
		return leave(dispatch, cpu, dispatch->result.vector >= VECTORS && !in_rom(dispatch->result.vector));
	dispatch->firmware.waiting = done == FW_WAIT;
	dispatch->firmware.wait_stack = cpu->s;
	dispatch->firmware.wait_entry = dispatch->result.vector;
	/* A handler that has set a reason keeps it. */
	if (dispatch->result.stop == IIGS_DISPATCH_NONE)
		dispatch->result.stop = stops[done];
	return false;
}

bool iigs_firmware_trap(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu)
{
	struct iigs_dispatch_result *report = &dispatch->result;
	const struct iigs_firmware_entry *entry = find(report->vector);
	bool rom = in_rom(report->vector);
	uint8_t bytes[3];
	unsigned size = rom ? 2 : 3;
	for (unsigned i = 0; i < size; ++i) {
		uint16_t at = (uint16_t)(cpu->s + 1 + i);
		if (!iigs_guest_read(cpu->memory, cpu->e ? 0x100 | (at & 0xffu) : at, bytes + i, 1))
			return iigs_firmware_finish(dispatch, cpu, FW_FAILED);
	}
	/* The JSR or JSL. An entry that a program jumps to finds there what it has pushed. */
	report->caller = (rom ? (uint32_t)cpu->pbr : bytes[2]) << 16 | (uint16_t)(iigs_read(bytes, 2) - size);
	if (!entry)
		return iigs_firmware_finish(dispatch, cpu, FW_FAILED);
	report->firmware = entry->name;
	/* A routine in the input or the output link can have left for another part of the program, and taken its return address off the stack.
	 * It does not come back. One that goes on, or jumps to another entry at its end, still has the address. */
	while (rom && cpu->e && dispatch->guest_depth) {
		const struct iigs_guest_frame *frame = &dispatch->guest[dispatch->guest_depth - 1];
		if (!frame->jsr || (cpu->s & 0xff) < (frame->stack & 0xff))
			break;
		--dispatch->guest_depth;
	}
	uint16_t address = (uint16_t)entry->address;
	if (entry->handler == missing || entry->handler == gone)
		return iigs_firmware_finish(dispatch, cpu, entry->handler(dispatch, cpu, address, false));
	/* The warning at the start of appendix C. IDROUTINE also answers in native mode (appendix B), with registers of 16 bits. */
	bool native = address == 0xfe1f && !(cpu->p & (IIGS_P_M | IIGS_P_X));
	if (rom && ((!cpu->e && !native) || cpu->d || cpu->dbr))
		return iigs_firmware_finish(dispatch, cpu, FW_FAILED);
	/* A task of the vertical blanks can have run while the entry waited. */
	bool resumed = dispatch->firmware.waiting && dispatch->firmware.wait_entry == report->vector && dispatch->firmware.wait_stack == cpu->s;
	dispatch->firmware.waiting = false;
	return iigs_firmware_finish(dispatch, cpu, entry->handler(dispatch, cpu, address, resumed));
}

bool iigs_firmware_call(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t target, uint8_t a, iigs_handler resume, uint32_t token)
{
	const struct iigs_guest_request request = {
		.target = target, .resume = resume, .token = token, .jsr = true,
		.registers = {(uint16_t)((cpu->a & 0xff00) | a), cpu->x, cpu->y, cpu->d, cpu->dbr, cpu->p},
	};
	return iigs_guest_enter(dispatch, cpu, &request);
}

static enum iigs_firmware_done missing(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, bool resumed)
{
	(void)dispatch, (void)cpu, (void)address, (void)resumed;
	return FW_MISSING;
}

static enum iigs_firmware_done gone(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, bool resumed)
{
	(void)dispatch, (void)cpu, (void)address, (void)resumed;
	return FW_GONE;
}

/* The usual routine behind the vector of an interrupt or of a debugger: the carry flag says that it has done nothing. */
static enum iigs_firmware_done unhandled(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, bool resumed)
{
	(void)dispatch, (void)resumed;
	cpu->p |= IIGS_P_C;
	if (address == (uint16_t)IIGS_VECTOR_BELL)
		cpu->y = 0;
	return FW_DONE;
}

/* The flag is there for the Scheduler, which is not served, and nothing else looks at it. */
static enum iigs_firmware_done busy_flag(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, bool resumed)
{
	(void)dispatch, (void)cpu, (void)address, (void)resumed;
	return FW_DONE;
}

/* Above the return address are the address of the message and the number of the error. The carry flag means the usual message. */
static enum iigs_firmware_done system_failure(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, bool resumed)
{
	uint8_t bytes[6];
	(void)address, (void)resumed;
	if (cpu->e || cpu->p & (IIGS_P_M | IIGS_P_X))
		return FW_FAILED;
	for (unsigned i = 0; i < sizeof(bytes); ++i) {
		if (!iigs_guest_read(cpu->memory, (uint16_t)(cpu->s + 4 + i), bytes + i, 1))
			return FW_FAILED;
	}
	iigs_misc_failure(dispatch, cpu->memory, (uint16_t)iigs_read(bytes + 4, 2), cpu->p & IIGS_P_C ? 0 : iigs_read(bytes, 4));
	return FW_FAILED; /* the reason is set */
}

/* The lengths of the 65C816's instructions less one, with registers of 8 bits (W65C816S data sheet, addressing modes) */
static const char lengths[16][17] = {
	"1111111101002223", "1111111102002223", "2131111101002223", "1111111102002223",
	"0111211101002223", "1111211102003223", "0121111101002223", "1111111102002223",
	"1121111101002223", "1111111102002223", "1111111101002223", "1111111102002223",
	"1111111101002223", "1111111102002223", "1111111101002223", "1111211102002223",
};

static uint32_t clock_rate(struct iigs_cpu *cpu)
{
	return cpu->memory->page[0xc0] & IIGS_PAGE_IO && !(iigs_firmware_switch(cpu, 0xc036) & 0x80) ? IIGS_CYCLES_SLOW : IIGS_CYCLES_FAST;
}

/* How many steps the timer of a paddle still runs, at most 255. The time of the machine goes on meanwhile. */
static uint8_t paddle_steps(struct iigs_cpu *cpu, unsigned paddle)
{
	uint64_t start = cpu->cycles;
	unsigned steps = 0;
	while (steps < 255 && iigs_firmware_switch(cpu, (uint16_t)(0xc064 + paddle)) & 0x80)
		cpu->cycles = start + (++steps * (uint64_t)IIGS_PADDLE_STEP * clock_rate(cpu) + 999999) / 1000000;
	return (uint8_t)steps;
}

static void move(struct iigs_cpu *cpu, uint32_t from, uint32_t to, unsigned offset)
{
	uint16_t first = iigs_firmware_word(cpu, FW_A1), target = iigs_firmware_word(cpu, FW_A4);
	unsigned count = (uint16_t)(iigs_firmware_word(cpu, FW_A2) - first) + 1u;
	for (unsigned i = 0; i < count; ++i)
		iigs_firmware_put(cpu, to | (uint16_t)(target + offset + i), iigs_firmware_get(cpu, from | (uint16_t)(first + offset + i)));
	iigs_firmware_put_word(cpu, FW_A1, (uint16_t)(first + count));
	iigs_firmware_put_word(cpu, FW_A4, (uint16_t)(target + count));
}

/* NXTA1. GUESS: the manual says that the addresses are compared, not where the answer is. The carry flag is set when A1 has reached A2. */
static void next_address(struct iigs_cpu *cpu)
{
	uint16_t first = iigs_firmware_word(cpu, FW_A1), last = iigs_firmware_word(cpu, FW_A2);
	cpu->p = (uint8_t)((cpu->p & ~IIGS_P_C) | (first >= last ? IIGS_P_C : 0));
	iigs_firmware_put_word(cpu, FW_A1, (uint16_t)(first + 1));
}

static enum iigs_firmware_done utility(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, bool resumed)
{
	uint8_t a = (uint8_t)cpu->a, value;
	uint16_t next;
	(void)resumed;
	switch (address) {
	case 0xc311: {
		/* Appendix D: each of the two areas has 48 KB. */
		uint32_t from = cpu->p & IIGS_P_C ? 0 : 0x10000, first = iigs_firmware_word(cpu, FW_A1), last = iigs_firmware_word(cpu, FW_A2);
		if (last < first || last >= 0xc000 || iigs_firmware_word(cpu, FW_A4) + (last - first) >= 0xc000)
			return FW_FAILED;
		move(cpu, from, from ^ 0x10000, 0);
		break;
	}
	case 0xf890:
		/* The manual prints "instruction length 1", without the minus sign; PCADJ adds one to the same byte. */
		iigs_firmware_put(cpu, FW_LENGTH, (uint8_t)(lengths[a >> 4][a & 15] - '0'));
		cpu->y = 0;
		break;
	case 0xf953:
		next = (uint16_t)(iigs_firmware_word(cpu, FW_PROGRAM) + (iigs_firmware_get(cpu, FW_LENGTH) & 3) + 1);
		iigs_firmware_a(cpu, (uint8_t)next);
		cpu->y = next >> 8;
		break;
	case 0xf962:
		if (!dispatch->tools)
			return FW_FAILED;
		dispatch->firmware.text_copy = !dispatch->firmware.text_copy;
		iigs_misc_blanks_on(dispatch->tools);
		break;
	case 0xfb1e: case 0xfb21:
		if (cpu->x > 3)
			return FW_FAILED;
		if (!(cpu->memory->page[0xc0] & IIGS_PAGE_IO)) {
			cpu->y = 255;
			break;
		}
		if (address == 0xfb21) /* A timer that still runs ends first. */
			paddle_steps(cpu, cpu->x);
		iigs_firmware_switch(cpu, 0xc070);
		cpu->y = paddle_steps(cpu, cpu->x);
		break;
	case 0xfb6f:
		value = iigs_firmware_get(cpu, 0x3f3) ^ 0xa5;
		iigs_firmware_put(cpu, 0x3f4, value);
		iigs_firmware_a(cpu, value);
		break;
	case 0xfbdd: case 0xfbe2: case 0xfbe4:
		return iigs_firmware_bell(dispatch, cpu, true);
	case 0xfca8:
		/* The least delay is (26 + 27 A + 5 A^2) / 2 * 14 / 14.31818 microseconds. */
		cpu->cycles += ((26u + 27u * a + 5u * a * a) * 7 * (uint64_t)clock_rate(cpu) + 14318179) / 14318180;
		iigs_firmware_a(cpu, 0);
		break;
	case 0xfcb4:
		iigs_firmware_put_word(cpu, FW_A4, (uint16_t)(iigs_firmware_word(cpu, FW_A4) + 1));
		next_address(cpu);
		break;
	case 0xfcba:
		next_address(cpu);
		break;
	case 0xfe1f:
		/* Table B-2 as Technical Note 25 corrects it: the features, and the machine and the version of its ROM in Y.
		 * GUESS: version 1, which System 6 needs at least. Version 3 is a machine with more registers than ours. */
		cpu->a = (uint16_t)((cpu->e ? cpu->a & 0xff00 : 0) | 0x7f);
		cpu->y = 1;
		cpu->x = 0;
		cpu->p &= (uint8_t)~IIGS_P_C;
		break;
	case 0xfe2c:
		move(cpu, 0, 0, cpu->y & 0xffu);
		break;
	/* GUESS: with the 80-column firmware on, the keyboard and the screen are its routines (chapter 4, table 4-1). */
	case 0xfe89: iigs_firmware_put_word(cpu, FW_INPUT, dispatch->firmware.enhanced ? FW_BASIC_IN : FW_KEY_IN); break;
	case 0xfe93: iigs_firmware_put_word(cpu, FW_OUTPUT, dispatch->firmware.enhanced ? FW_BASIC_OUT : FW_CHARACTER_OUT); break;
	case 0xff3f:
		iigs_firmware_a(cpu, iigs_firmware_get(cpu, FW_REGISTERS));
		cpu->x = iigs_firmware_get(cpu, FW_REGISTERS + 1);
		cpu->y = iigs_firmware_get(cpu, FW_REGISTERS + 2);
		cpu->p = iigs_firmware_get(cpu, FW_REGISTERS + 3) | IIGS_P_M | IIGS_P_X;
		break;
	case 0xff4a:
		iigs_firmware_put(cpu, FW_REGISTERS, a);
		iigs_firmware_put(cpu, FW_REGISTERS + 1, (uint8_t)cpu->x);
		iigs_firmware_put(cpu, FW_REGISTERS + 2, (uint8_t)cpu->y);
		iigs_firmware_put(cpu, FW_REGISTERS + 3, cpu->p);
		/* "Stack pointer 2" has lost its minus sign too: it is the value with SAVE's own return address on the stack. */
		iigs_firmware_put(cpu, FW_REGISTERS + 4, (uint8_t)cpu->s);
		cpu->p &= (uint8_t)~IIGS_P_D;
		break;
	case 0xffc7:
		iigs_firmware_put(cpu, FW_MONITOR_MODE, 0);
		cpu->y = 0;
		break;
	default: /* the routines for cassettes, and IORTS, are only an RTS */
		break;
	}
	return FW_DONE;
}

static void beep(const struct iigs_dispatch *dispatch, struct iigs_cpu *cpu)
{
	const struct iigs_tools *tools = dispatch->tools;
	if (tools && tools->host.beep)
		tools->host.beep(tools->host.context);
	else
		iigs_firmware_switch(cpu, 0xc030); /* a click of the speaker */
}

static uint16_t bell_returned(struct iigs_invocation *call)
{
	if (call->returned->registers.p & IIGS_P_C)
		beep(call->dispatch, call->cpu);
	if (call->returned->token)
		call->cpu->y = 0;
	iigs_firmware_finish(call->dispatch, call->cpu, FW_DONE);
	return 0;
}

enum iigs_firmware_done iigs_firmware_bell(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, bool y)
{
	/* Appendix D, BELLVECTOR: with the carry flag set the routine wants the usual sound. */
	struct iigs_guest_request request = {
		.resume = bell_returned, .token = y, .native = true,
		.registers = {cpu->a, cpu->x, cpu->y, 0, 0, (uint8_t)(cpu->p | IIGS_P_M | IIGS_P_X)},
	};
	if (iigs_firmware_patched(cpu->memory, IIGS_VECTOR_BELL, &request.target))
		return iigs_guest_enter(dispatch, cpu, &request) ? FW_SUSPENDED : FW_FAILED;
	beep(dispatch, cpu);
	if (y)
		cpu->y = 0;
	return FW_DONE;
}

enum iigs_firmware_done iigs_firmware_pause(struct iigs_cpu *cpu, bool resumed, bool wanted)
{
	enum { STOP = 0x93, INTERRUPT = 0x83 }; /* Control-S and Control-C */
	uint8_t key = iigs_firmware_switch(cpu, 0xc000);
	if (!resumed && !wanted) {
		if (key != STOP)
			return FW_DONE;
		iigs_firmware_set_switch(cpu, 0xc010);
		return FW_WAIT;
	}
	if (!(key & 0x80))
		return FW_WAIT;
	if (key != INTERRUPT)
		iigs_firmware_set_switch(cpu, 0xc010);
	return FW_DONE;
}

bool iigs_firmware_print(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint8_t character)
{
	uint32_t bell;
	if (iigs_firmware_word(cpu, FW_OUTPUT) != FW_CHARACTER_OUT || !(cpu->memory->page[FW_CHARACTER_OUT >> 8] & IIGS_PAGE_TRAP))
		return false;
	if (character == 0x87 && !dispatch->firmware.cursor_follows) {
		if (iigs_firmware_patched(cpu->memory, IIGS_VECTOR_BELL, &bell))
			return false;
		beep(dispatch, cpu);
		return true;
	}
	iigs_firmware_character(dispatch, cpu, character, true);
	return true;
}

static uint8_t *hexadecimal(uint8_t *bytes, uint8_t value)
{
	static const char digits[] = "0123456789ABCDEF";
	*bytes++ = (uint8_t)digits[value >> 4] | 0x80;
	*bytes++ = (uint8_t)digits[value & 15] | 0x80;
	return bytes;
}

static uint16_t printed(struct iigs_invocation *call);

/* The routines that print through the output link. first is the number of characters which are out already. */
static enum iigs_firmware_done print(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, unsigned first)
{
	uint8_t bytes[6], *end = bytes, a = (uint8_t)cpu->a, x = (uint8_t)cpu->x;
	unsigned blanks = 0;
	switch (address) {
	case 0xf940: end = hexadecimal(hexadecimal(end, (uint8_t)cpu->y), x); break;
	case 0xf941: end = hexadecimal(hexadecimal(end, a), x); break;
	case 0xf944: end = hexadecimal(end, x); break;
	case 0xf948: blanks = 3; break;
	case 0xf94a: blanks = x ? x : 256; break;
	case 0xfd8b: case 0xfd8e: *end++ = 0x8d; break;
	case 0xfd92:
		*end++ = 0x8d;
		end = hexadecimal(hexadecimal(end, iigs_firmware_get(cpu, FW_A1 + 1)), iigs_firmware_get(cpu, FW_A1));
		*end++ = ':' | 0x80;
		break;
	case 0xfdda: end = hexadecimal(end, a); break;
	case 0xfde3:
		hexadecimal(bytes, (uint8_t)(a << 4));
		end = bytes + 1;
		break;
	case 0xfded: *end++ = a; break;
	case 0xff2d: *end++ = 'E' | 0x80; *end++ = 'R' | 0x80; *end++ = 'R' | 0x80; *end++ = 0x87; break;
	case 0xff3a: *end++ = 0x87; break;
	}
	if (address == 0xfd8b && !first)
		iigs_firmware_clear_line(cpu);
	unsigned count = blanks ? blanks : (unsigned)(end - bytes);
	uint8_t last = blanks ? 0xa0 : bytes[count - 1];
	for (unsigned i = first; i < count; ++i) {
		uint8_t character = blanks ? last : bytes[i];
		if (!iigs_firmware_print(dispatch, cpu, character))
			return iigs_firmware_call(dispatch, cpu, iigs_firmware_word(cpu, FW_OUTPUT), character, printed, i + 1) ? FW_SUSPENDED : FW_FAILED;
	}
	/* Those whose description gives A as a result have the last character in it. */
	if (blanks || address == 0xfd8b || address == 0xfd8e || address == 0xfd92 || address == 0xff2d || address == 0xff3a)
		iigs_firmware_a(cpu, last);
	if (blanks)
		cpu->x = 0;
	if (address == 0xfd92)
		cpu->y = 0;
	return FW_DONE;
}

static uint16_t printed(struct iigs_invocation *call)
{
	struct iigs_cpu *cpu = call->cpu;
	iigs_firmware_finish(call->dispatch, cpu, print(call->dispatch, cpu, cpu->pc, call->returned->token));
	return 0;
}

static enum iigs_firmware_done output(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, bool resumed)
{
	if (address != 0xfb78 && address != 0xfb88)
		return print(dispatch, cpu, address, 0);
	/* VIDWAIT, which looks for Control-S only when a line ends, and KBDWAIT */
	if (address == 0xfb88 || (uint8_t)cpu->a == 0x8d) {
		enum iigs_firmware_done done = iigs_firmware_pause(cpu, resumed, address == 0xfb88);
		if (done != FW_DONE)
			return done;
	}
	return iigs_firmware_screen(dispatch, cpu, 0xfbfd, false);
}
