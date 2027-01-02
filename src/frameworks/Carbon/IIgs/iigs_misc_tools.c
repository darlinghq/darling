// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Miscellaneous Tool Set (Toolbox Reference 1, chapter 14, and 3, chapter 39): battery RAM, clock, vectors, heartbeat tasks, mouse,
// user IDs, queues and packed data

#include "iigs_firmware.h"
#include "iigs_os_internal.h"

#include <stdlib.h>
#include <string.h>

enum {
	BAD_TIME = 0x0031, /* Technical Note 26 */
	BAD_INPUT = 0x0301, NO_DEVICE = 0x0302, TASK_INSTALLED = 0x0303, NO_TASK_SIGNATURE = 0x0304, DAMAGED_QUEUE = 0x0305,
	TASK_NOT_FOUND = 0x0306, DISCONNECTED = 0x0309, NOT_IN_QUEUE = 0x0380, INVALID_QUEUE_TAG = 0x0381, ALREADY_IN_QUEUE = 0x0382,
};

#define VBL_INTERRUPTS 2u /* in the word of GetIRQEnable, figure 14-1 */
#define LINE_INTERRUPTS 0x40u
/* The register of the video chip, where a program can also turn the interrupts of the lines on by itself (Hardware Reference, table 4-1) */
enum { VGC_REGISTER = 0xe0c023, VGC_LINES_ON = 0x02 };

/* Parameters of the battery RAM, table 14-3 */
#define BELL_VOLUME 0x1fu
#define DATE_FORMAT 0x34u
#define TIME_FORMAT 0x35u
#define BATTERY_CHECKSUM 0xfcu

/* GUESS: GetAddr says where these data are (table 14-5), and only their sizes are Apple's. The addresses are ours. */
enum {
	DATA = 0xe10120, TICKS = DATA, VOLUME = DATA + 4, IRQ_ACTIVE = DATA + 5, IRQ_SOUND = DATA + 6,
	INTERRUPT_STATE = DATA + 8, INTERRUPT_STATE_SIZE = 20, EVENT_DATA = DATA + 28, MOUSE_SLOT = DATA + 34,
	MOUSE_CLAMPS = DATA + 35, ABSOLUTE_CLAMPS = DATA + 39, SERIAL_FLAG = DATA + 43, DATA_SIZE = 44,
};

static uint16_t bad_frame(struct iigs_invocation *call)
{
	call->dispatch->result.stop = IIGS_DISPATCH_BAD_FRAME;
	return 0;
}

static uint16_t missing_support(struct iigs_invocation *call)
{
	call->dispatch->result.stop = IIGS_DISPATCH_MISSING;
	return 0;
}

static uint64_t host_ticks(const struct iigs_tools *tools)
{
	return tools->host.ticks ? tools->host.ticks(tools->host.context) : 0;
}

/* Also puts the count where GetAddr says it is. */
static uint32_t publish_ticks(const struct iigs_tools *tools, struct iigs_memory *memory, uint64_t now)
{
	uint32_t count = (uint32_t)(now - tools->tick_origin);
	uint8_t bytes[4];
	iigs_write(bytes, sizeof(bytes), count);
	if (tools->misc_data)
		iigs_guest_write(memory, TICKS, bytes, sizeof(bytes));
	return count;
}

/* Only the low bytes of the limits have room there: least X, least Y, greatest X, greatest Y. */
static void publish_clamps(struct iigs_memory *memory, uint32_t address, const uint16_t *limits)
{
	const uint8_t bytes[] = {(uint8_t)limits[0], (uint8_t)limits[2], (uint8_t)limits[1], (uint8_t)limits[3]};
	iigs_guest_write(memory, address, bytes, sizeof(bytes));
}

void iigs_misc_install(struct iigs_tools *tools, struct iigs_memory *memory)
{
	/* The slot of a mouse that InitMouse has not looked for is negative. */
	const uint8_t data[DATA_SIZE] = {[VOLUME - DATA] = tools->battery[BELL_VOLUME], [MOUSE_SLOT - DATA] = 0xff};
	if (tools->misc_data || !iigs_guest_write(memory, DATA, data, sizeof(data)))
		return;
	tools->misc_data = true;
	publish_clamps(memory, MOUSE_CLAMPS, tools->mouse_clamp);
	publish_clamps(memory, ABSOLUTE_CLAMPS, tools->absolute_clamp);
}

/* Reset forgets the heartbeat tasks and the mouse. */
void iigs_misc_reset(struct iigs_tools *tools, struct iigs_memory *memory)
{
	const uint8_t absent = 0xff;
	tools->heartbeat_count = tools->due_count = tools->due_next = 0;
	tools->events_read_mouse = false;
	if (memory && tools->misc_data)
		iigs_guest_write(memory, MOUSE_SLOT, &absent, 1);
}

void iigs_misc_boot(struct iigs_tools *tools, struct iigs_memory *memory)
{
	/* InitMouse sets the same limits. GUESS: they are also those of an absolute device before SetAbsClamp. */
	static const uint16_t limits[4] = {0, 0x3ff, 0, 0x3ff};
	tools->misc_active = tools->misc_data = false;
	tools->interrupts = 0;
	tools->tick_origin = host_ticks(tools);
	memset(tools->vectors, 0, sizeof(tools->vectors));
	memcpy(tools->mouse_clamp, limits, sizeof(limits));
	memcpy(tools->absolute_clamp, limits, sizeof(limits));
	iigs_misc_reset(tools, NULL);
	if (memory) {
		iigs_firmware_reset_vectors(memory);
		iigs_misc_install(tools, memory);
	}
}

static uint16_t housekeeping(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	switch (call->report->number >> 8) {
	case 0x01: iigs_misc_boot(tools, call->memory); break;
	case 0x02: tools->misc_active = true; break;
	case 0x03: tools->misc_active = false; break;
	case 0x04: call->value = IIGS_MISC_TOOLS_VERSION; break;
	case 0x05: iigs_misc_reset(tools, call->memory); break;
	case 0x06: call->value = tools->misc_active; break;
	}
	return 0;
}

static uint16_t read_battery(struct iigs_invocation *call)
{
	const struct iigs_tools *tools = call->dispatch->tools;
	if (call->report->number == 0x0a03)
		return iigs_guest_write(call->memory, call->arguments[0], tools->battery, sizeof(tools->battery)) ? 0 : bad_frame(call);
	if (call->arguments[0] >= sizeof(tools->battery))
		return bad_frame(call);
	call->value = tools->battery[call->arguments[0]];
	return 0;
}

/* Neither call has an error (Technical Note 26). */
static uint16_t write_battery(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	if (call->report->number == 0x0903) {
		if (!iigs_guest_read(call->memory, call->arguments[0], tools->battery, BATTERY_CHECKSUM))
			return bad_frame(call);
	} else {
		if (call->arguments[1] >= BATTERY_CHECKSUM)
			return bad_frame(call);
		tools->battery[call->arguments[1]] = (uint8_t)call->arguments[0];
	}
	if (tools->host.battery_checksum)
		tools->host.battery_checksum(tools->host.context, tools->battery, tools->battery + BATTERY_CHECKSUM);
	return 0;
}

static uint8_t month_days(uint16_t year, unsigned month)
{
	static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
	if (month < 1 || month > 12)
		return 0;
	if (month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0))
		return 29;
	return days[month - 1];
}

static bool valid_time(const struct iigs_clock_time *time)
{
	return time->year >= 1900 && time->year <= 2155 && time->day &&
		time->day <= month_days(time->year, time->month) &&
		time->hour < 24 && time->minute < 60 && time->second < 60;
}

static uint8_t weekday(uint16_t year, unsigned month, unsigned day)
{
	/* January 1, 1900 was Monday. */
	unsigned elapsed = 1;
	for (unsigned y = 1900; y < year; ++y)
		elapsed += 337u + month_days((uint16_t)y, 2);
	for (unsigned m = 1; m < month; ++m)
		elapsed += month_days(year, m);
	return (uint8_t)((elapsed + day - 1) % 7 + 1);
}

static void decimal_pair(uint8_t *bytes, unsigned value)
{
	bytes[0] = (uint8_t)('0' + value / 10);
	bytes[1] = (uint8_t)('0' + value % 10);
}

/* Table 14-4. GUESS: the day, the month and the hour have two digits too, and a time without AM or PM is filled up at its end. */
static uint16_t ascii_time(struct iigs_invocation *call, const struct iigs_clock_time *time)
{
	const uint8_t *battery = call->dispatch->tools->battery;
	uint8_t text[] = "  /  /     :  :     ";
	unsigned year = time->year % 100u, date[] = {time->month, time->day, year}, hour = time->hour;
	if (battery[DATE_FORMAT] == 1) {
		date[0] = time->day;
		date[1] = time->month;
	} else if (battery[DATE_FORMAT] == 2) {
		date[0] = year;
		date[1] = time->month;
		date[2] = time->day;
	}
	for (unsigned i = 0; i < 3; ++i)
		decimal_pair(text + i * 3, date[i]);
	if (!battery[TIME_FORMAT]) {
		text[18] = hour >= 12 ? 'P' : 'A';
		text[19] = 'M';
		hour = hour % 12 ? hour % 12 : 12;
	}
	decimal_pair(text + 9, hour);
	decimal_pair(text + 12, time->minute);
	decimal_pair(text + 15, time->second);
	for (unsigned i = 0; i < 20; ++i)
		text[i] |= 0x80; /* Technical Note 24 */
	return iigs_guest_write(call->memory, call->arguments[0], text, 20) ? 0 : bad_frame(call);
}

static uint16_t read_time(struct iigs_invocation *call)
{
	const struct iigs_tools_host *host = &call->dispatch->tools->host;
	struct iigs_clock_time time = {0};
	if (!host->read_time || !host->read_time(host->context, &time) || !valid_time(&time))
		return missing_support(call);
	if (call->report->number == 0x0f03)
		return ascii_time(call, &time);
	const uint8_t result[] = {time.second, time.minute, time.hour, (uint8_t)(time.year - 1900), (uint8_t)(time.day - 1),
		(uint8_t)(time.month - 1), 0, weekday(time.year, time.month, time.day)};
	return iigs_tool_result(call, result, sizeof(result)) ? 0 : bad_frame(call);
}

static uint16_t write_time(struct iigs_invocation *call)
{
	const struct iigs_tools_host *host = &call->dispatch->tools->host;
	const uint32_t *words = call->arguments;
	struct iigs_clock_time time = {
		.year = (uint16_t)(1900 + (words[1] >> 8)), .month = (uint8_t)((words[0] >> 8) + 1), .day = (uint8_t)((words[0] & 0xff) + 1),
		.hour = (uint8_t)words[1], .minute = (uint8_t)(words[2] >> 8), .second = (uint8_t)words[2],
	};
	if (!valid_time(&time) || time.year < 1904)
		return BAD_TIME;
	time.weekday = weekday(time.year, time.month, time.day);
	return host->write_time && host->write_time(host->context, &time) ? 0 : BAD_TIME;
}

static uint16_t data_address(struct iigs_invocation *call)
{
	static const uint32_t addresses[] = {
		[5] = TICKS, VOLUME, IRQ_ACTIVE, IRQ_SOUND, INTERRUPT_STATE, EVENT_DATA, MOUSE_SLOT, MOUSE_CLAMPS, ABSOLUTE_CLAMPS, SERIAL_FLAG,
	};
	struct iigs_tools *tools = call->dispatch->tools;
	uint32_t number = call->arguments[0];
	if (!tools->misc_data || number >= sizeof(addresses) / sizeof(*addresses) || !addresses[number])
		return BAD_INPUT;
	publish_ticks(tools, call->memory, host_ticks(tools));
	call->value = addresses[number];
	return 0;
}

/* Table 14-9 has the first ones in the order of the vectors in bank $E1, but for those of the operating system. 0 if it is not there. */
static uint32_t firmware_vector(uint32_t number)
{
	return number == 0x2a ? 0xe100a8 : number == 0x2b ? 0xe100b0 : number < 0x2a ? 0xe10000 + number * 4 : 0;
}

/* Table 14-9, and volume 3, 39-3. The other vectors are 0 while the program has not set them. */
static uint16_t vectors(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	uint32_t number = call->arguments[0], vector = firmware_vector(number);
	if (number >= sizeof(tools->vectors) / sizeof(*tools->vectors))
		return bad_frame(call);
	if (call->report->number == 0x1003) {
		if (call->arguments[1] >= IIGS_RAM_SIZE)
			return bad_frame(call);
		if (vector)
			iigs_firmware_set_vector(call->memory, vector, call->arguments[1]);
		else
			tools->vectors[number] = call->arguments[1];
		return 0;
	}
	call->value = vector ? iigs_firmware_vector(call->memory, vector) : tools->vectors[number];
	return 0;
}

static uint16_t firmware_returned(struct iigs_invocation *call)
{
	const struct iigs_guest_registers *registers = &call->returned->registers;
	const uint8_t result[] = {
		(uint8_t)registers->y, 0, (uint8_t)registers->x, 0, (uint8_t)registers->a, 0, 0, registers->p, /* the status is a high byte */
	};
	return iigs_tool_result(call, result, sizeof(result)) ? 0 : bad_frame(call);
}

/* FWEntry (page 14-17): the entry of the firmware runs in emulation mode, with a direct page and a data bank of 0. */
static uint16_t firmware_entry(struct iigs_invocation *call)
{
	const uint32_t *arguments = call->arguments;
	call->guest = (struct iigs_guest_request){
		.target = arguments[3], .resume = firmware_returned, .jsr = true,
		.registers = {(uint8_t)arguments[0], (uint8_t)arguments[1], (uint8_t)arguments[2], 0, 0, call->cpu->p & (uint8_t)~IIGS_P_D},
	};
	return 0;
}

static uint16_t ticks(struct iigs_invocation *call)
{
	const struct iigs_tools *tools = call->dispatch->tools;
	call->value = publish_ticks(tools, call->memory, host_ticks(tools));
	return 0;
}

static uint16_t interrupts_on(struct iigs_invocation *call)
{
	uint16_t lines = iigs_firmware_get(call->cpu, VGC_REGISTER) & VGC_LINES_ON ? LINE_INTERRUPTS : 0;
	call->value = (call->dispatch->tools->interrupts & ~LINE_INTERRUPTS) | lines;
	return 0;
}

void iigs_misc_blanks_on(struct iigs_tools *tools)
{
	if (!(tools->interrupts & VBL_INTERRUPTS))
		tools->heartbeat_tick = host_ticks(tools);
	tools->interrupts |= VBL_INTERRUPTS;
}

/* Table 14-6: an even number turns a source on, the next odd one turns it off. The keyboard needs the vertical blanks, which stay on. */
static uint16_t interrupt_source(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	uint32_t number = call->arguments[0], source = number / 2;
	if (source > 7 || source == 4)
		return 0; /* reserved, and the call has no errors */
	if (1u << source == LINE_INTERRUPTS) {
		uint8_t value = iigs_firmware_get(call->cpu, VGC_REGISTER);
		iigs_firmware_put(call->cpu, VGC_REGISTER, number & 1 ? value & (uint8_t)~VGC_LINES_ON : value | VGC_LINES_ON);
		return 0;
	}
	if (number & 1) {
		tools->interrupts &= (uint16_t)~(1u << source);
		return 0;
	}
	if (source < 2)
		iigs_misc_blanks_on(tools);
	tools->interrupts |= (uint16_t)(1u << source);
	return 0;
}

/* A header of 8 bytes, of a heartbeat task or of an element of a queue: a link, a count or a reserved word, and $A55A, which volume 1
 * prints wrongly (volume 3, 39-2).
 */
static bool read_header(const struct iigs_memory *memory, uint32_t address, uint8_t bytes[8])
{
	return address && iigs_guest_read(memory, address, bytes, 8) && iigs_read(bytes + 6, 2) == 0xa55a;
}

static bool write_link(struct iigs_memory *memory, uint32_t address, uint32_t link)
{
	uint8_t bytes[4];
	iigs_write(bytes, sizeof(bytes), link);
	return iigs_guest_write(memory, address, bytes, sizeof(bytes));
}

/* Volume 3, 39-3: without tasks the vertical blanks are turned off, unless the program has its own handler for them. */
static void heartbeat_removed(struct iigs_dispatch *dispatch, const struct iigs_memory *memory)
{
	struct iigs_tools *tools = dispatch->tools;
	uint32_t handler;
	if (!tools->heartbeat_count && !dispatch->firmware.text_copy && !iigs_firmware_patched(memory, IIGS_VECTOR_BLANK, &handler))
		tools->interrupts &= (uint16_t)~VBL_INTERRUPTS;
}

static uint16_t clear_heartbeat(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	tools->heartbeat_count = tools->due_count = tools->due_next = 0;
	heartbeat_removed(call->dispatch, call->memory);
	return 0;
}

/* SetHeartBeat and DelHeartBeat. The program can see the links, so they have to agree with our list. */
static uint16_t heartbeat(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	struct iigs_memory *memory = call->memory;
	uint32_t address = call->arguments[0];
	size_t index = 0;
	uint8_t header[8];
	for (; index < tools->heartbeat_count; ++index) {
		uint32_t next = index + 1 < tools->heartbeat_count ? tools->heartbeat[index + 1] : 0;
		if (!read_header(memory, tools->heartbeat[index], header) || iigs_read(header, 4) != next)
			return DAMAGED_QUEUE;
		if (tools->heartbeat[index] == address)
			break;
	}
	bool found = index < tools->heartbeat_count;
	const uint32_t *previous = index ? &tools->heartbeat[index - 1] : NULL;
	if (call->report->number == 0x1303) {
		if (!found)
			return TASK_NOT_FOUND;
		if (previous && !write_link(memory, *previous, iigs_read(header, 4)))
			return DAMAGED_QUEUE;
		--tools->heartbeat_count;
		memmove(&tools->heartbeat[index], &tools->heartbeat[index + 1], (tools->heartbeat_count - index) * sizeof(*tools->heartbeat));
		heartbeat_removed(call->dispatch, call->memory);
		return 0;
	}
	if (found)
		return TASK_INSTALLED;
	if (!read_header(memory, address, header) || !iigs_tool_target(memory, address + 8))
		return NO_TASK_SIGNATURE;
	if (index == IIGS_HEARTBEAT_TASKS || !iigs_guest_range(memory, address, 6, true) || (previous && !write_link(memory, *previous, address)))
		return DAMAGED_QUEUE;
	write_link(memory, address, 0);
	tools->heartbeat[tools->heartbeat_count++] = address;
	if (!index)
		tools->heartbeat_tick = host_ticks(tools);
	return 0;
}

static uint16_t task_returned(struct iigs_invocation *call)
{
	(void)call;
	return 0;
}

/* Count down the tasks; those that reach zero are due. A count of zero is left alone. */
static void count_heartbeat(struct iigs_tools *tools, struct iigs_memory *memory)
{
	tools->due_count = tools->due_next = 0;
	for (size_t i = 0; i < tools->heartbeat_count; ++i) {
		uint32_t address = tools->heartbeat[i];
		uint8_t header[8];
		uint32_t count = read_header(memory, address, header) ? iigs_read(header + 4, 2) : 0;
		if (!count)
			continue;
		iigs_write(header + 4, 2, count - 1);
		if (iigs_guest_write(memory, address + 4, header + 4, 2) && count == 1)
			tools->due[tools->due_count++] = address;
	}
}

/* TEXT2COPY (Firmware Reference, appendix C). GUESS: the manual names page 2 but gives the addresses of page 1, $0400 to $07FF. Page 1 is
 * shadowed anyway, so page 2 is what a program needs the copies for. */
static void copy_text(struct iigs_memory *memory)
{
	enum { TEXT_PAGE_2 = 0x800, TEXT_PAGE_SIZE = 0x400 };
	memcpy(memory->ram + 0xe00000 + TEXT_PAGE_2, memory->ram + TEXT_PAGE_2, TEXT_PAGE_SIZE);
}

/* The active Event Manager reads the mouse with the firmware (Firmware Reference, chapter 10, mouse interrupts), and that leaves the place
 * and the button in the screen holes of slot 4 (table 10-3, figure 10-1), where programs look from their heartbeat tasks.
 * GUESS: the holes of bank $E0; the manual gives them without a bank.
 */
static void publish_mouse_holes(const struct iigs_tools *tools, struct iigs_memory *memory)
{
	uint8_t *holes = memory->ram + 0xe00000;
	uint16_t x = 0, y = 0;
	bool down = false;
	if (!tools->host.mouse || !tools->host.mouse(tools->host.context, &x, &y, &down))
		return;
	x = iigs_mouse_between(x, tools->mouse_clamp);
	y = iigs_mouse_between(y, tools->mouse_clamp + 2);
	bool moved = x != (holes[0x47c] | holes[0x57c] << 8) || y != (holes[0x4fc] | holes[0x5fc] << 8);
	holes[0x77c] = (uint8_t)((down ? 0x80u : 0) | (holes[0x77c] & 0x80u) >> 1 | (moved ? 0x20u : 0));
	holes[0x47c] = (uint8_t)x;
	holes[0x57c] = (uint8_t)(x >> 8);
	holes[0x4fc] = (uint8_t)y;
	holes[0x5fc] = (uint8_t)(y >> 8);
}

/* Have the guest run a routine between two instructions of the program. */
static bool interrupt(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, struct iigs_guest_request request)
{
	request.resume = task_returned;
	request.native = true;
	request.registers.p = (uint8_t)(cpu->p | IIGS_P_M | IIGS_P_X | IIGS_P_I);
	dispatch->result = (struct iigs_dispatch_result){0};
	if (iigs_guest_enter(dispatch, cpu, &request))
		return true;
	dispatch->result.stop = IIGS_DISPATCH_BAD_FRAME;
	return false;
}

/* A blank for each call, so that a machine which stood still for long does not run only tasks. The interrupt disable flag of the processor
 * does not hold the tasks back.
 */
bool iigs_tools_poll(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu)
{
	struct iigs_tools *tools = dispatch->tools;
	if (!tools)
		return true;
	uint64_t now = host_ticks(tools);
	publish_ticks(tools, cpu->memory, now);
	if (!(tools->interrupts & VBL_INTERRUPTS) || dispatch->guest_depth || dispatch->launch.active || dispatch->oom.active)
		return true;
	if (tools->due_next == tools->due_count && now > tools->heartbeat_tick) {
		++tools->heartbeat_tick;
		count_heartbeat(tools, cpu->memory);
		if (dispatch->firmware.text_copy)
			copy_text(cpu->memory);
		if (tools->events_read_mouse)
			publish_mouse_holes(tools, cpu->memory);
		/* The program's own handler, with the registers that appendix D gives. The tasks that are due come with the next calls. */
		struct iigs_guest_request request = {.registers = {.a = cpu->a, .x = cpu->x, .y = cpu->y}};
		if (iigs_firmware_patched(cpu->memory, IIGS_VECTOR_BLANK, &request.target))
			return interrupt(dispatch, cpu, request);
	}
	while (tools->due_next < tools->due_count) {
		uint32_t address = tools->due[tools->due_next++];
		uint8_t header[8];
		bool queued = false;
		for (size_t i = 0; i < tools->heartbeat_count; ++i)
			queued |= tools->heartbeat[i] == address;
		/* A task that ran before it can have removed it. */
		if (!queued || !read_header(cpu->memory, address, header) || !iigs_tool_target(cpu->memory, address + 8))
			continue;
		return interrupt(dispatch, cpu, (struct iigs_guest_request){
			.target = address + 8, .registers = {cpu->a, cpu->x, cpu->y, cpu->d, cpu->dbr, 0},
		});
	}
	return true;
}

/* AddToQueue and DeleteFromQueue (volume 3, 39-3). The first element is the caller's, and is never the one to add or to delete. */
static uint16_t queue(struct iigs_invocation *call)
{
	uint32_t address = call->arguments[0], current = call->arguments[1];
	bool add = call->report->number == 0x2e03;
	uint8_t element[8], header[8];
	if (!read_header(call->memory, address, element))
		return INVALID_QUEUE_TAG;
	/* A queue in a circle has more elements than there is room for. */
	for (unsigned i = 0; i < IIGS_RAM_SIZE / sizeof(header); ++i) {
		if (add && current == address)
			return ALREADY_IN_QUEUE;
		if (!read_header(call->memory, current, header))
			return INVALID_QUEUE_TAG;
		uint32_t next = iigs_read(header, 4);
		if (next == address) {
			if (add)
				return ALREADY_IN_QUEUE;
			return write_link(call->memory, current, iigs_read(element, 4)) ? 0 : INVALID_QUEUE_TAG;
		}
		if (!next) {
			if (!add)
				return NOT_IN_QUEUE;
			return iigs_guest_range(call->memory, address, 4, true) && write_link(call->memory, current, address) &&
				write_link(call->memory, address, 0) ? 0 : INVALID_QUEUE_TAG;
		}
		current = next;
	}
	return INVALID_QUEUE_TAG;
}

/* The limits have signs, except a least one that is positive with a greatest one that is negative (Technical Note 26). */
uint16_t iigs_mouse_between(uint16_t place, const uint16_t *limits)
{
	int32_t low = (int16_t)limits[0], high = (int16_t)limits[1], at = (int16_t)place;
	if (low >= 0 && high < 0) {
		high = limits[1];
		at = place;
	}
	return (uint16_t)(at < low ? low : at > high ? high : at);
}

static void clamp(struct iigs_tools *tools, struct iigs_memory *memory, bool absolute, const uint16_t limits[4])
{
	memcpy(absolute ? tools->absolute_clamp : tools->mouse_clamp, limits, sizeof(tools->mouse_clamp));
	if (tools->misc_data)
		publish_clamps(memory, absolute ? ABSOLUTE_CLAMPS : MOUSE_CLAMPS, limits);
}

/* GUESS: the interrupt that runs the heartbeat is on from then on. GetTick (Toolbox Reference 1, chapter 14) only says that the heartbeat
 * handler is there while the Event Manager is active.
 */
void iigs_misc_start_events(struct iigs_tools *tools, struct iigs_memory *memory, const uint16_t limits[4])
{
	clamp(tools, memory, false, limits);
	clamp(tools, memory, true, limits);
	tools->events_read_mouse = true;
	if (!(tools->interrupts & VBL_INTERRUPTS)) {
		tools->interrupts |= VBL_INTERRUPTS;
		tools->heartbeat_tick = host_ticks(tools);
	}
}

void iigs_misc_stop_events(struct iigs_tools *tools)
{
	tools->events_read_mouse = false;
}

/* The bits of figure 14-2: the button, the button at the last reading, and a movement since then. No interrupt comes from the mouse. */
static uint16_t read_mouse(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	bool serve = call->report->number == 0x1f03, down = false;
	uint16_t x = 0, y = 0;
	if (!tools->host.mouse || !tools->host.mouse(tools->host.context, &x, &y, &down))
		return serve ? 0 : DISCONNECTED;
	x = iigs_mouse_between(x, tools->mouse_clamp);
	y = iigs_mouse_between(y, tools->mouse_clamp + 2);
	unsigned status = (down ? 0x80u : 0) | (tools->mouse.down ? 0x40u : 0) | (x != tools->mouse.x || y != tools->mouse.y ? 0x20u : 0);
	if (serve) {
		call->value = status;
		return 0;
	}
	tools->mouse.x = x;
	tools->mouse.y = y;
	tools->mouse.down = down;
	/* GUESS: the status is the high byte, because the diagram of the stack has it on the left. */
	uint8_t result[6];
	iigs_write(result, 2, status << 8 | tools->mouse.mode);
	iigs_write(result + 2, 2, y);
	iigs_write(result + 4, 2, x);
	return iigs_tool_result(call, result, sizeof(result)) ? 0 : bad_frame(call);
}

static uint16_t init_mouse(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	uint16_t x, y;
	bool down;
	if (!tools->host.mouse || !tools->host.mouse(tools->host.context, &x, &y, &down))
		return NO_DEVICE;
	clamp(tools, call->memory, false, (const uint16_t[]){0, 0x3ff, 0, 0x3ff});
	tools->mouse.mode = 0;
	tools->mouse.down = false;
	return 0;
}

static uint16_t set_mouse(struct iigs_invocation *call)
{
	call->dispatch->tools->mouse.mode = call->arguments[0] & 0xff;
	return 0;
}

/* The pointer of the host is where the user has it, so HomeMouse, ClearMouse and PosMouse, which would move it, do nothing. */
static uint16_t place_mouse(struct iigs_invocation *call)
{
	(void)call;
	return 0;
}

static uint16_t set_clamp(struct iigs_invocation *call)
{
	const uint32_t *words = call->arguments;
	clamp(call->dispatch->tools, call->memory, call->report->number == 0x2a03,
		(const uint16_t[]){(uint16_t)words[0], (uint16_t)words[1], (uint16_t)words[2], (uint16_t)words[3]});
	return 0;
}

static uint16_t get_clamp(struct iigs_invocation *call)
{
	const struct iigs_tools *tools = call->dispatch->tools;
	const uint16_t *limits = call->report->number == 0x2b03 ? tools->absolute_clamp : tools->mouse_clamp;
	uint8_t result[8];
	for (unsigned i = 0; i < 4; ++i)
		iigs_write(result + 2 * i, 2, limits[3 - i]);
	return iigs_tool_result(call, result, sizeof(result)) ? 0 : bad_frame(call);
}

static void beep(const struct iigs_tools *tools)
{
	if (tools->host.beep)
		tools->host.beep(tools->host.context);
}

/* IIGS Firmware Reference, appendix D, bell vector: a routine that returns with the carry flag set wants the usual sound. */
static uint16_t bell_returned(struct iigs_invocation *call)
{
	if (call->returned->registers.p & IIGS_P_C)
		beep(call->dispatch->tools);
	return 0;
}

static uint16_t system_beep(struct iigs_invocation *call)
{
	if (!iigs_firmware_patched(call->memory, IIGS_VECTOR_BELL, &call->guest.target)) {
		beep(call->dispatch->tools);
		return 0;
	}
	call->guest.resume = bell_returned;
	call->guest.native = true;
	call->guest.registers.p |= IIGS_P_M | IIGS_P_X;
	return 0;
}

void iigs_misc_failure(struct iigs_dispatch *dispatch, const struct iigs_memory *memory, uint16_t error, uint32_t text)
{
	struct iigs_dispatch_result *report = &dispatch->result;
	uint8_t length;
	report->stop = text && (!iigs_guest_read(memory, text, &length, 1) || !iigs_guest_range(memory, text, length + 1u, false)) ?
		IIGS_DISPATCH_BAD_FRAME : IIGS_DISPATCH_SYSTEM_FAILURE;
	report->error = error;
	report->parameter_block = text;
}

static uint16_t system_failure(struct iigs_invocation *call)
{
	iigs_misc_failure(call->dispatch, call->memory, (uint16_t)call->arguments[0], call->arguments[1]);
	return call->report->error;
}

/* Volume 3, figure 39-2. A program can move only the beginning of the record. */
static uint16_t interrupt_state(struct iigs_invocation *call)
{
	bool set = call->report->number == 0x3003;
	uint32_t address = call->arguments[0], size = call->arguments[1] < INTERRUPT_STATE_SIZE ? call->arguments[1] : INTERRUPT_STATE_SIZE;
	uint8_t bytes[INTERRUPT_STATE_SIZE];
	if (!size)
		return 0;
	return iigs_guest_read(call->memory, set ? address : INTERRUPT_STATE, bytes, size) &&
		iigs_guest_write(call->memory, set ? INTERRUPT_STATE : address, bytes, size) ? 0 : bad_frame(call);
}

static uint16_t interrupt_state_size(struct iigs_invocation *call)
{
	call->value = INTERRUPT_STATE_SIZE;
	return 0;
}

static uint16_t new_id(struct iigs_invocation *call)
{
	uint16_t id = 0, error = iigs_id_new(call->dispatch->mm, (uint16_t)call->arguments[0], &id);
	call->value = id;
	return error;
}

static uint16_t delete_id(struct iigs_invocation *call)
{
	iigs_id_delete(call->dispatch->mm, (uint16_t)call->arguments[0]);
	return 0;
}

static uint16_t status_id(struct iigs_invocation *call)
{
	return iigs_id_status(call->dispatch->mm, (uint16_t)call->arguments[0]);
}

static unsigned repeat_bytes(const uint8_t *input, unsigned size, unsigned width)
{
	if (size < width)
		return 0;
	unsigned count = 1;
	while (count < 64 && (count + 1) * width <= size &&
		!memcmp(input, input + count * width, width))
		++count;
	return count;
}

/* The packets of 14-39. This makes only those that the manual lists. */
static unsigned pack_packet(const uint8_t *input, unsigned size, uint8_t *output,
	unsigned space, unsigned *consumed)
{
	if (space < 2)
		return 0;
	unsigned same = repeat_bytes(input, size, 1);
	if (same >= 4) {
		unsigned groups = same / 4;
		while (groups < 64 && (groups + 1) * 4 <= size &&
			input[groups * 4] == input[0] && input[groups * 4 + 1] == input[0] &&
			input[groups * 4 + 2] == input[0] && input[groups * 4 + 3] == input[0])
			++groups;
		output[0] = (uint8_t)(0xc0 | (groups - 1));
		output[1] = input[0];
		*consumed = groups * 4;
		return 2;
	}
	if (same == 3) {
		output[0] = 0x42;
		output[1] = input[0];
		*consumed = same;
		return 2;
	}
	unsigned groups = repeat_bytes(input, size, 4);
	if (groups >= 2 && space >= 5) {
		output[0] = (uint8_t)(0x80 | (groups - 1));
		memcpy(output + 1, input, 4);
		*consumed = groups * 4;
		return 5;
	}
	unsigned literals = 1;
	while (literals < size && literals < 64 && literals + 1 < space &&
		repeat_bytes(input + literals, size - literals, 1) < 3 &&
		repeat_bytes(input + literals, size - literals, 4) < 2)
		++literals;
	output[0] = (uint8_t)(literals - 1);
	memcpy(output + 1, input, literals);
	*consumed = literals;
	return literals + 1;
}

/* A packet that does not fit in full is left (Technical Note 94). */
static unsigned unpack_packet(const uint8_t *input, unsigned size, uint8_t *output,
	unsigned space, unsigned *consumed)
{
	unsigned tag = input[0] >> 6, count = (input[0] & 63u) + 1;
	unsigned length = tag >= 2 ? count * 4 : count;
	unsigned packet = tag == 0 ? count + 1 : tag == 2 ? 5 : 2;
	/* QUIRK: every count of the flag %01 is unpacked, also those that the manual does not list.
	 * Toolbox Reference 1, PackBytes, gives only 3, 5, 6 and 7 repeats for it. Evidence: data files of the time that are unpacked with
	 * this call have packets of 8 repeats, thousands of them; observed in the files, not on the original. The other counts are an
	 * inference from the six bits of the count.
	 * OS versions: not known. Test: iigs_tools_packing.
	 */
	if (packet > size || length > space)
		return 0;
	switch (tag) {
	case 0: memcpy(output, input + 1, length); break;
	case 2:
		for (unsigned i = 0; i < length; i += 4)
			memcpy(output + i, input + 1, 4);
		break;
	default: memset(output, input[1], length); break;
	}
	*consumed = packet;
	return length;
}

static uint16_t pack_call(struct iigs_invocation *call)
{
	bool pack = call->report->number == 0x2603;
	uint32_t cursor = call->arguments[pack ? 0 : 2];
	uint32_t remaining = call->arguments[pack ? 1 : 3];
	uint32_t buffer = call->arguments[pack ? 2 : 0], capacity = call->arguments[pack ? 3 : 1];
	uint8_t pointer[4], length[2];
	if (!iigs_guest_range(call->memory, cursor, sizeof(pointer), true) ||
		!iigs_guest_range(call->memory, remaining, sizeof(length), true) ||
		!iigs_guest_read(call->memory, cursor, pointer, sizeof(pointer)) ||
		!iigs_guest_read(call->memory, remaining, length, sizeof(length)))
		return bad_frame(call);
	uint32_t data = iigs_read(pointer, sizeof(pointer)), left = iigs_read(length, sizeof(length));
	uint32_t src = pack ? data : buffer, dst = pack ? buffer : data;
	unsigned size = pack ? left : capacity, room = pack ? capacity : left;
	if (!iigs_guest_range(call->memory, src, size, false) || !iigs_guest_range(call->memory, dst, room, true))
		return bad_frame(call);
	if (!size || !room)
		return 0;
	uint8_t *output = malloc(room);
	if (!output)
		return 0;
	const uint8_t *input = call->memory->ram + src;
	unsigned in = 0, out = 0;
	while (in < size && out < room) {
		unsigned used = 0;
		unsigned produced = pack ?
			pack_packet(input + in, size - in, output + out, room - out, &used) :
			unpack_packet(input + in, size - in, output + out, room - out, &used);
		if (!produced)
			break;
		out += produced;
		in += used;
	}
	bool written = iigs_guest_write(call->memory, dst, output, out);
	free(output);
	if (!written)
		return bad_frame(call);
	unsigned moved = pack ? in : out;
	iigs_write(pointer, sizeof(pointer), data + moved);
	iigs_write(length, sizeof(length), left - moved);
	if (!iigs_guest_write(call->memory, cursor, pointer, sizeof(pointer)) ||
		!iigs_guest_write(call->memory, remaining, length, sizeof(length)))
		return bad_frame(call);
	call->value = pack ? out : in;
	return 0;
}

static unsigned match_offset(const uint8_t *data, unsigned size, const uint8_t *needle, unsigned length)
{
	if (!length)
		return 0;
	if (size < length)
		return !memcmp(data, needle, size) ? 0 : size + 1;
	/* A prefix table keeps repeated prefixes from multiplying the search time. */
	uint16_t *prefix = malloc(length * sizeof(*prefix));
	if (!prefix)
		return size + 1;
	prefix[0] = 0;
	for (unsigned i = 1, matched = 0; i < length; ++i) {
		while (matched && needle[i] != needle[matched])
			matched = prefix[matched - 1];
		if (needle[i] == needle[matched])
			++matched;
		prefix[i] = (uint16_t)matched;
	}
	unsigned offset = size + 1;
	for (unsigned i = 0, matched = 0; i < size; ++i) {
		while (matched && data[i] != needle[matched])
			matched = prefix[matched - 1];
		if (data[i] == needle[matched] && ++matched == length) {
			offset = i + 1 - length;
			break;
		}
	}
	free(prefix);
	return offset;
}

/* 14-45. The length of the text does not change. */
static uint16_t munger(struct iigs_invocation *call)
{
	uint32_t cursor = call->arguments[0], remaining = call->arguments[1];
	uint32_t target = call->arguments[2], replacement = call->arguments[4];
	unsigned old_length = call->arguments[3], new_length = call->arguments[5];
	uint8_t pointer[4], length[2];
	if (!iigs_guest_read(call->memory, cursor, pointer, sizeof(pointer)) ||
		!iigs_guest_read(call->memory, remaining, length, sizeof(length)))
		return bad_frame(call);
	uint32_t dst = iigs_read(pointer, sizeof(pointer));
	unsigned size = iigs_read(length, sizeof(length));
	if (!iigs_guest_range(call->memory, dst, size, replacement != 0) ||
		(target && !iigs_guest_range(call->memory, target, old_length, false)) ||
		(replacement && !iigs_guest_range(call->memory, replacement, new_length, false)))
		return bad_frame(call);
	const uint8_t *data = call->memory->ram + dst;
	unsigned offset = target ? match_offset(data, size, call->memory->ram + target, old_length) : 0;
	if (offset > size) {
		/* GUESS: the manual says negative, and not which number. */
		call->value = 0xffff;
		return 0;
	}
	unsigned matched = old_length < size - offset ? old_length : size - offset;
	unsigned end = offset + matched;
	if (!replacement) {
		iigs_write(pointer, sizeof(pointer), dst + end);
		return iigs_guest_write(call->memory, cursor, pointer, sizeof(pointer)) ? 0 : bad_frame(call);
	}
	if (!size) {
		call->value = new_length;
		return 0;
	}
	uint8_t *output = malloc(size);
	if (!output) {
		call->value = 0xffff;
		return 0;
	}
	memcpy(output, data, offset);
	unsigned copied = new_length < size - offset ? new_length : size - offset;
	memcpy(output + offset, call->memory->ram + replacement, copied);
	unsigned rest = size - offset - copied;
	unsigned tail = size - end < rest ? size - end : rest;
	memcpy(output + offset + copied, data + end, tail);
	if (tail < rest) {
		uint8_t pad;
		if (!iigs_guest_read(call->memory, call->arguments[6], &pad, 1)) {
			free(output);
			return bad_frame(call);
		}
		memset(output + offset + copied + tail, pad, rest - tail);
	}
	bool written = iigs_guest_write(call->memory, dst, output, size);
	free(output);
	if (!written)
		return bad_frame(call);
	call->value = new_length >= matched ? new_length - matched : matched - new_length;
	return 0;
}

/* System 6 Programmer's Reference, p. 16. The bits are those of the call SetSysPrefs of GS/OS. */
static uint16_t system_preferences(struct iigs_invocation *call)
{
	struct iigs_os *os = call->dispatch->os;
	if (!os)
		return BAD_INPUT;
	call->value = os->preferences;
	os->preferences = (uint16_t)(((os->preferences & ~call->arguments[0]) | call->arguments[1]) & 0xe000u);
	return 0;
}

static const iigs_handler handlers[] = {
	[0x01] = housekeeping, [0x02] = housekeeping, [0x03] = housekeeping, [0x04] = housekeeping, [0x05] = housekeeping, [0x06] = housekeeping,
	[0x09] = write_battery, [0x0a] = read_battery, [0x0b] = write_battery, [0x0c] = read_battery,
	[0x0d] = read_time, [0x0e] = write_time, [0x0f] = read_time,
	[0x10] = vectors, [0x11] = vectors, [0x12] = heartbeat, [0x13] = heartbeat, [0x14] = clear_heartbeat,
	[0x15] = system_failure, [0x16] = data_address,
	[0x17] = read_mouse, [0x18] = init_mouse, [0x19] = set_mouse, [0x1a] = place_mouse, [0x1b] = place_mouse,
	[0x1c] = set_clamp, [0x1d] = get_clamp, [0x1e] = place_mouse, [0x1f] = read_mouse,
	[0x20] = new_id, [0x21] = delete_id, [0x22] = status_id,
	[0x23] = interrupt_source, [0x24] = firmware_entry, [0x25] = ticks, [0x26] = pack_call, [0x27] = pack_call, [0x28] = munger, [0x29] = interrupts_on,
	[0x2a] = set_clamp, [0x2b] = get_clamp, [0x2c] = system_beep, [0x2e] = queue, [0x2f] = queue,
	[0x30] = interrupt_state, [0x31] = interrupt_state, [0x32] = interrupt_state_size, [0x33] = read_mouse,
	[0x3f] = system_preferences,
};
const struct iigs_handler_table iigs_misc_handlers = IIGS_HANDLER_TABLE(handlers);
