/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of the generated glue for each Pascal stack-slot class (plan task G2, Inside Macintosh Vol. I, I-90 and
   I-91), with the traps of glue-classes.tsv: word-pushed Boolean in the high byte, Byte in the low byte, a Boolean
   result, a record of 4 bytes by value, a pointer to a record, a pointer into low memory, NIL. */
#include "glue_test.h"

static struct { const char *fn; intptr_t a[3]; } last;
static int ret_bool;
static uint8_t seen_cursor[8];

void CheckItem(void *menu, int16_t item, uint8_t checked) { last.fn = "CheckItem"; last.a[0] = (intptr_t)menu; last.a[1] = item; last.a[2] = checked; }
void SetItemIcon(void *menu, int16_t item, uint8_t icon) { last.fn = "SetItemIcon"; last.a[0] = (intptr_t)menu; last.a[1] = item; last.a[2] = icon; }
uint8_t GetPixel(int16_t h, int16_t v) { last.fn = "GetPixel"; last.a[0] = h; last.a[1] = v; return (uint8_t)ret_bool; }
uint8_t EqualPt(uint32_t a, uint32_t b) { last.fn = "EqualPt"; last.a[0] = (intptr_t)a; last.a[1] = (intptr_t)b; return (uint8_t)ret_bool; }
void SetCursor(void *c) { last.fn = "SetCursor"; last.a[0] = (intptr_t)c; if (c) memcpy(seen_cursor, c, sizeof seen_cursor); }
void GetKeys(void *keys) { last.fn = "GetKeys"; last.a[0] = (intptr_t)keys; if (keys) memset(keys, 0xA5, 16); }

int main(void)
{
	struct thread t;

	/* CheckItem(menu, item, checked: Boolean): the Boolean is a word whose high byte is the value; the low byte is not read */
	memset(&last, 0, sizeof last);
	thread_init(&t);
	push32(&t, 0x30000);
	push16(&t, 7);
	push16(&t, 0x01AA);
	thread_call(&t);
	CHECK("CheckItem has glue", run_trap(&t, 0xA945) != NULL);
	CHECK("CheckItem: the menu handle is the first argument pushed", last.a[0] == (intptr_t)gm(0x30000));
	CHECK("CheckItem: the item is the second", last.a[1] == 7);
	CHECK("CheckItem: a Boolean is the high byte of its word, and the low byte is not read", last.a[2] == 1);
	CHECK("CheckItem: the callee pops 8 bytes and the return address", cg_a(&t.r, 7) == STACK_TOP && pc_of(&t) == RET_ADDR);

	/* SetItemIcon(menu, item, icon: Byte): a Byte is the low byte of its word; the high byte is not read */
	thread_init(&t);
	push32(&t, 0x30000);
	push16(&t, 0xFFFE);
	push16(&t, 0xAA07);
	thread_call(&t);
	run_trap(&t, 0xA940);
	CHECK("SetItemIcon: a Byte is the low byte of its word", last.a[2] == 7);
	CHECK("SetItemIcon: a negative INTEGER is sign extended", last.a[1] == -2);

	/* GetPixel(h, v): Boolean — the result slot is a word with the value in the high byte */
	ret_bool = 1;
	thread_init(&t);
	push16(&t, 0x9999);
	push16(&t, 10);
	push16(&t, 20);
	thread_call(&t);
	run_trap(&t, 0xA865);
	CHECK("GetPixel: h is pushed first and v last", last.a[0] == 10 && last.a[1] == 20);
	CHECK("GetPixel: a Boolean result is the high byte of its word, the low byte clear", classic_get16(gm(cg_a(&t.r, 7))) == 0x0100);
	CHECK("GetPixel: the result slot is where A7 points", cg_a(&t.r, 7) == STACK_TOP - 2);
	ret_bool = 0;
	thread_init(&t);
	push16(&t, 0x9999);
	push16(&t, 0);
	push16(&t, 0);
	thread_call(&t);
	run_trap(&t, 0xA865);
	CHECK("GetPixel: false", classic_get16(gm(cg_a(&t.r, 7))) == 0);

	/* EqualPt(a, b: Point): a Point is passed by value as its four bytes (v then h), the first argument deepest. The glue
	   hands a Point to Darling as the uint32 with that memory image; the PowerPC ABI passing a 4-byte struct in a general
	   register that way is not verified here (the ppc toolchain is not built yet), the first thing to check in L5. */
	ret_bool = 1;
	thread_init(&t);
	push16(&t, 0);
	push32(&t, 0x00640032);  /* v = 100, h = 50 */
	push32(&t, 0x00070008);
	thread_call(&t);
	run_trap(&t, 0xA881);
	CHECK("EqualPt: the first Point is the first pushed", last.a[0] == 0x00640032 && last.a[1] == 0x00070008);

	/* SetCursor(Cursor *): a pointer to a record, read by the Darling function from guest memory */
	thread_init(&t);
	memcpy(gm(0x31000), "\x01\x02\x03\x04\x05\x06\x07\x08", 8);
	push32(&t, 0x31000);
	thread_call(&t);
	run_trap(&t, 0xA851);
	CHECK("SetCursor: the record is read in place", last.a[0] == (intptr_t)gm(0x31000) && !memcmp(seen_cursor, "\x01\x02\x03\x04\x05\x06\x07\x08", 8));
	thread_init(&t);
	push32(&t, 0);
	thread_call(&t);
	run_trap(&t, 0xA851);
	CHECK("SetCursor(NIL): NULL, not the arena", last.a[0] == 0);

	/* GetKeys(KeyMap): a pointer to the low-memory global at 0x174 */
	memset(lowmem(0x174), 0, 32);
	thread_init(&t);
	push32(&t, 0x174);
	thread_call(&t);
	run_trap(&t, 0xA976);
	CHECK("GetKeys: 0x174 is the low-memory block plus 0x174", last.a[0] == (intptr_t)lowmem(0x174));
	CHECK("GetKeys: the write lands in the block", lowmem(0x174)[0] == 0xA5 && lowmem(0x174)[15] == 0xA5 && lowmem(0x174)[16] == 0);
	thread_init(&t);
	push32(&t, 0xFFFF);
	thread_call(&t);
	run_trap(&t, 0xA976);
	CHECK("GetKeys: the last address below 64 KiB is low memory", last.a[0] == (intptr_t)lowmem(0xFFFF));
	thread_init(&t);
	push32(&t, 0x10000);
	thread_call(&t);
	run_trap(&t, 0xA976);
	CHECK("GetKeys: 0x10000 is ordinary memory", last.a[0] == (intptr_t)gm(0x10000));
	thread_init(&t);
	push32(&t, 0);
	thread_call(&t);
	run_trap(&t, 0xA976);
	CHECK("GetKeys(NIL) stays NIL", last.a[0] == 0);

	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
