/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 2: AppleTalk and Ethernet, Slot Manager.
   Darling has no AppleTalk drivers (.MPP, .ATP, .XPP), no .ENET driver and no NuBus slots, so these calls answer as a system without them does.
   The bridge routines (CFM_TOOLBOX_ROUTINE, declared in cfm_pkg2.h, listed in cfm_pkg2_rows.inc) are written from Inside Macintosh: Networking
   (1994) and the Slot Manager chapter of Inside Macintosh: Devices; choices the books leave open are rows of cfm_pkg2_GUESS.tsv.
   The SVersion, SGetBlock, SGetSRsrc, SGetTypeSRsrc and SFindStruct rows are in cfm_bridge.c's own table. */
#include <stdint.h>
#include <string.h>

#include "cfm_pkg2.h"

enum {
	NOT_OPEN_ERR = -28,        /* notOpenErr: the driver is not open (Inside Macintosh: Devices, "Device Manager") */
	PORT_IN_USE = -97,         /* portInUse: what MPPOpen and OpenXPP document for AppleTalk not being available */
	NO_MPP_ERR = -3102,        /* noMPPErr: the .MPP driver is not installed (Inside Macintosh: Networking) */
	SM_EMPTY_SLOT = -300,      /* smEmptySlot: no card in this slot (Inside Macintosh: Devices, "Slot Manager") */
	SM_SLOT_OOB_ERR = -337,    /* smSlotOOBErr: the slot number is out of bounds or the slot does not exist */
	SM_NO_MORE_SRSRCS = -344,  /* smNoMoresRsrcs: the requested sResource was not found */
	SM_BAD_SPTR_ERR = -346     /* smBadsPtrErr: a bad pointer */
};

enum {
	PB_IO_RESULT = 16,  /* ioResult in the header of every parameter block (after qLink, qType, ioTrap, ioCmdAddr and ioCompletion) */
	SP_RESULT = 0,      /* the fields of SpBlock: spResult, spsPointer, spSize, spOffsetData, each a long */
	SP_SPOINTER = 4,
	SP_SIZE = 8,
	SP_OFFSET_DATA = 12
};

/* Stores length zero bytes at the guest address, if it is not NIL and is guest memory */
static void clear(const struct cfm_bridge_env *env, uint32_t address, uint32_t length)
{
	uint8_t *p = address != 0 && env->guest != NULL ? env->guest(env->ctx, address, length) : NULL;

	if (p != NULL)
		memset(p, 0, length);
}

static const char *answer(uint32_t *result, int16_t error)
{
	*result = (uint32_t)(int32_t)error;
	return NULL;
}

/* A parameter block call to a driver that is not there: the error is also the block's ioResult, which a caller of the asynchronous form
   polls; the completion routine is not called (GUESS K2-2) */
static const char *no_driver(const struct cfm_bridge_env *env, uint32_t pb, uint32_t *result, int16_t error)
{
	uint8_t *p = pb != 0 && env->guest != NULL ? env->guest(env->ctx, pb + PB_IO_RESULT, 2) : NULL;

	if (p != NULL) {
		p[0] = (uint8_t)((uint16_t)error >> 8);
		p[1] = (uint8_t)error;
	}
	return answer(result, error);
}

/* ---- AppleTalk ---- */

/* The calls of the .MPP, .ATP and .XPP drivers that take a parameter block: (paramBlock[, async]) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_appletalk_pb)
{
	return no_driver(env, args[0], result, NO_MPP_ERR);
}

/* The calls of the .ENET driver: (paramBlock, async). It is not open (GUESS K2-3) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_ethernet_pb)
{
	return no_driver(env, args[0], result, NOT_OPEN_ERR);
}

/* GetNodeAddress(VAR myNode, myNet: INTEGER): noMPPErr; node and network are 0, so that a caller which ignores the error reads no
   garbage (GUESS K2-1) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_get_node_address)
{
	clear(env, args[0], 2);
	clear(env, args[1], 2);
	return answer(result, NO_MPP_ERR);
}

/* MPPOpen (GUESS K2-4) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_mpp_open)
{
	(void)env; (void)args;
	return answer(result, PORT_IN_USE);
}

/* OpenXPP(VAR xppRefnum): the book gives portInUse for AppleTalk not being open; there is no reference number */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_open_xpp)
{
	clear(env, args[0], 2);
	return answer(result, PORT_IN_USE);
}

/* The AppleTalk Transition Queue and MPPClose: no transition ever happens, so an entry is accepted and never called, a preflight finds no
   routine that objects, and there is nothing to close (GUESS K2-5) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_transition_ok)
{
	(void)env; (void)args;
	return answer(result, 0);
}

/* ATEvent(event, infoPtr) is a procedure and the queue is empty (GUESS K2-5) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_at_event)
{
	(void)env; (void)args; (void)result;
	return NULL;
}

/* ---- Slot Manager: no slot holds a card, so no sResource is found. A call takes the address of its SpBlock; the fields that the book
   lists as outputs only are cleared (GUESS K2-6) ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_no_resource)
{
	(void)env; (void)args;
	return answer(result, SM_NO_MORE_SRSRCS);
}

static const char *no_resource_clearing(const struct cfm_bridge_env *env, uint32_t pb, uint32_t *result, uint32_t field)
{
	if (pb != 0)
		clear(env, pb + field, 4);
	return answer(result, SM_NO_MORE_SRSRCS);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_no_resource_result)
{
	return no_resource_clearing(env, args[0], result, SP_RESULT);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_no_resource_pointer)
{
	return no_resource_clearing(env, args[0], result, SP_SPOINTER);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_no_resource_size)
{
	return no_resource_clearing(env, args[0], result, SP_SIZE);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_no_resource_offset)
{
	return no_resource_clearing(env, args[0], result, SP_OFFSET_DATA);
}

/* The calls about a card in a given slot */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_empty_slot)
{
	(void)env; (void)args;
	return answer(result, SM_EMPTY_SLOT);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_empty_slot_result)
{
	if (args[0] != 0)
		clear(env, args[0] + SP_RESULT, 4);
	return answer(result, SM_EMPTY_SLOT);
}

/* InsertSRTRec: there is no slot to add a record for (GUESS K2-7) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_insert)
{
	(void)env; (void)args;
	return answer(result, SM_SLOT_OOB_ERR);
}

/* SPtrToSlot: no address lies in the declaration ROM space of a card */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_ptr_to_slot)
{
	(void)env; (void)args;
	return answer(result, SM_BAD_SPTR_ERR);
}

/* The start-up calls find no card to initialize, and SIntInstall and SIntRemove (element, slot) document noErr alone: no card ever
   interrupts (GUESS K2-8) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg2_sm_done)
{
	(void)env; (void)args;
	return answer(result, 0);
}
