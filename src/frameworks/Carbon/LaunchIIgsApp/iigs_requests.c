// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_session.h"

#include <stdio.h>
#include <string.h>

static void refused(struct iigs_requests *requests, const char *what, const char *name)
{
	++requests->refused;
	for (unsigned i = 0; i < requests->names; ++i) {
		if (!strcmp(requests->name[i], name))
			return;
	}
	fprintf(stderr, "LaunchIIgsApp: the program asks for the %s, which is not there%s\n", name, what);
	if (requests->names < IIGS_END_NAMES)
		snprintf(requests->name[requests->names++], IIGS_END_NAME, "%s", name);
}

/* A program that has got this far tells its user itself what is wrong. All that shows a message or waits for a click needs the Event Manager,
 * except the two calls that ask for a volume; and a program of the text screen reads from it, or looks at the keyboard register. */
void iigs_requests_served(struct iigs_session *session)
{
	enum { EVENT_MANAGER = 0x06, EM_START_UP = 0x0206, TASK_MASTER = 0x1d0e, TL_MOUNT_VOLUME = 0x1101, TL_TEXT_MOUNT_VOLUME = 0x1201,
		READ_CHAR = 0x220c, READ_LINE = 0x240c };
	const struct iigs_dispatch_result *call = &session->dispatch.result;
	struct iigs_requests *requests = &session->requests;
	if (call->family != IIGS_CALL_TOOL)
		return;
	bool text = call->number >= READ_CHAR && call->number <= READ_LINE && (call->number & 0xff) == (READ_CHAR & 0xff);
	bool volume = call->number == TL_MOUNT_VOLUME || call->number == TL_TEXT_MOUNT_VOLUME;
	if (text || volume || (call->number == EM_START_UP && !call->error))
		requests->at_work = true;
	if (text || volume || (call->number & 0xff) == EVENT_MANAGER || call->number == TASK_MASTER)
		requests->looked = session->cpu.cycles;
}

void iigs_requests_unserved(void *context, const struct iigs_dispatch_result *call)
{
	struct iigs_session *session = context;
	char name[IIGS_END_NAME];
	snprintf(name, sizeof(name), "GS/OS call $%04X", call->number);
	refused(&session->requests, " and gets an error", name);
}

void iigs_requests_toolset(void *context, uint16_t number)
{
	struct iigs_session *session = context;
	char name[IIGS_END_NAME];
	if (number > 255 || session->requests.toolsets[number])
		return;
	session->requests.toolsets[number] = true;
	snprintf(name, sizeof(name), "tool set $%02X", number);
	refused(&session->requests, "", name);
}

void iigs_requests_register(void *context, uint32_t address, bool write)
{
	(void)context;
	fprintf(stderr, "LaunchIIgsApp: the program %s the register $%06X, which is not there\n", write ? "writes to" : "reads", (unsigned)address);
}

bool iigs_requests_gave_up(const struct iigs_session *session)
{
	return session->requests.refused && !session->requests.at_work;
}
