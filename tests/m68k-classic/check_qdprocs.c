/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Host test of the bottleneck procedures of a 68k application's port (classic_qdprocs.h). Darling's QuickDraw draws through the record
   a port's grafProcs field points at (Inside Macintosh: Imaging With QuickDraw, "Customizing QuickDraw Operations"); the application
   stores the address of a record of 68k routines there. While a trap runs, the port holds a native record: the fields that
   still hold the standard procedures (the stubs SetStdProcs wrote) name QuickDraw's own, and a field with a routine of the
   application's is a thunk that runs it with the Pascal parameters of the procedure's type. After the trap the application's own address
   is back. The Mixed Mode procInfo of each type is the one Inside Macintosh: PowerPC System Software describes. */
#include <string.h>

#include "classic_callable.h"
#include "classic_callback.h"
#include "classic_grafport.h"
#include "classic_qdprocs.h"
#include "glue_test.h"

#define PORT_AT 0x61000u
#define REC_AT 0x62000u

struct pt { int16_t v, h; };

static int std_called;
static void std_proc(void) { std_called++; }

static struct {
	unsigned calls;
	uint32_t proc, info, args[5], result;
	unsigned nbufs;
	struct classic_cb_buf bufs[4];
} eng;

static const char *call68k(void *ctx, uint32_t proc, uint32_t info, const uint32_t *args, const struct classic_cb_buf *bufs, unsigned nbufs,
	uint32_t *result)
{
	unsigned i;

	(void)ctx;
	eng.calls++;
	eng.proc = proc;
	eng.info = info;
	for (i = 0; i < 5; i++)
		eng.args[i] = args[i];
	eng.nbufs = nbufs;
	for (i = 0; i < nbufs && i < 4; i++)
		eng.bufs[i] = bufs[i];
	*result = eng.result;
	return NULL;
}

static int valid(void *port) { return port != NULL; }

static struct { void *port; const void *const *procs; unsigned calls; } set;
static void set_port_procs(void *port, const void *procs)
{
	set.port = port;
	set.procs = procs;
	set.calls++;
}

static struct classic_glue_env cenv;
static struct classic_grafport gp;

static uint8_t *port(void) { return gm(PORT_AT); }
static uint32_t field(void) { return classic_get32(port() + CLASSIC_GP_GRAFPROCS); }

typedef void (*fn_text)(int16_t, const void *, struct pt, struct pt);
typedef void (*fn_line)(struct pt);
typedef void (*fn_rect)(int8_t, const void *);
typedef void (*fn_rrect)(int8_t, const void *, int16_t, int16_t);
typedef void (*fn_handle)(int8_t, void *);
typedef void (*fn_bits)(const void *, const void *, const void *, int16_t, void *);
typedef void (*fn_comment)(int16_t, int16_t, void *);
typedef int16_t (*fn_txmeas)(int16_t, const void *, struct pt *, struct pt *, void *);
typedef void (*fn_pic)(void *, int16_t);
typedef void (*fn_opcode)(const void *, const void *, uint16_t, int16_t);

static uint32_t custom(unsigned kind) { return 0x00200000u + 0x100u * kind; }

/* The engine's read of guest memory: the arena is mapped, nothing past it is */
static int read_guest(void *ctx, uint32_t address, unsigned size, uint32_t *value)
{
	(void)ctx;
	if (address >= ARENA_SIZE || ARENA_SIZE - address < size)
		return 0;
	*value = size == 4 ? classic_get32(gm(address)) : size == 2 ? classic_get16(gm(address)) : *gm(address);
	return 1;
}

int main(void)
{
	struct classic_qdprocs_host host = { .port_valid = valid, .set_port_procs = set_port_procs };
	const void *const *rec;
	unsigned k;
	uint8_t *procs = gm(REC_AT);

	cenv = env;
	cenv.call68k = call68k;
	classic_callable_begin(&cenv);
	gp.env = &cenv;
	classic_grafport_install(&gp);
	for (k = 0; k < CLASSIC_QDPROC_COUNT; k++)
		host.std[k] = (void *)std_proc;

	/* SetStdProcs and SetStdCProcs: the fields get the addresses of the Std* traps' stubs, from the Toolbox trap table */
	{
		static const uint16_t words[CLASSIC_QDPROC_COUNT - 1] = { 0xA882, 0xA890, 0xA8A0, 0xA8AF, 0xA8B6, 0xA8BD, 0xA8C5, 0xA8D1, 0xA8EB,
			0xA8F1, 0xA8ED, 0xA8EE, 0xA8F0 };
		int ok = 1;

		for (k = 0; k < 13; k++)
			classic_put32(lowmem(CLASSIC_TOOLBOX_TABLE + 4 * (words[k] & 0x3FFu)), 0x00A00000u + 0x10u * k);
		memset(procs, 0xEE, 80);
		classic_SetStdProcs(procs);
		for (k = 0; k < 13; k++)
			ok = ok && classic_get32(procs + 4 * k) == 0x00A00000u + 0x10u * k;
		CHECK("SetStdProcs: the thirteen fields hold the stubs of the standard procedures", ok);
		CHECK("SetStdProcs: the record has no more than 52 bytes", procs[52] == 0xEE);
		classic_SetStdCProcs(procs);
		ok = 1;
		for (k = 0; k < 13; k++)
			ok = ok && classic_get32(procs + 4 * k) == 0x00A00000u + 0x10u * k;
		CHECK("SetStdCProcs: the same thirteen fields", ok);
		CHECK("SetStdCProcs: the opcode procedure and the reserved fields are NIL (QuickDraw's own, which has no trap)",
			classic_get32(procs + 52) == 0 && classic_get32(procs + 76) == 0);
		classic_SetStdProcs(NULL);
	}

	/* before the host is installed nothing happens to a port */
	classic_put16(port() + CLASSIC_CGP_PORTVERSION, 0xC000);
	classic_put32(port() + CLASSIC_GP_GRAFPROCS, REC_AT);
	classic_qdprocs_enter(&cenv, port());
	CHECK("no host installed: the port keeps the application's address", field() == REC_AT);
	classic_qdprocs_leave();

	classic_qdprocs_install(&host);

	/* the port behind a record in the program's own storage draws through the native record; a field of $FFFFFFFF is no routine */
	{
		static int carbon;

		classic_SetStdCProcs(procs);
		classic_put32(procs + 4 * CLASSIC_QDPROC_TEXT, custom(CLASSIC_QDPROC_TEXT));
		classic_put32(procs + 4 * CLASSIC_QDPROC_LINE, 0xFFFFFFFFu);
		classic_qdprocs_port(&cenv, &carbon, REC_AT, 1);
		CHECK("the port behind a program's record gets the native record of its procedures", set.port == &carbon && set.procs != NULL
			&& set.procs[CLASSIC_QDPROC_TEXT] != (void *)std_proc && set.procs[CLASSIC_QDPROC_LINE] == (void *)std_proc);
		classic_qdprocs_port(&cenv, &carbon, 0, 1);
		CHECK("... and the standard procedures again for a record without any", set.procs == NULL);
	}

	/* a record of the standard procedures with the rectangle procedure replaced */
	classic_SetStdCProcs(procs);
	classic_put32(procs + 4 * CLASSIC_QDPROC_RECT, custom(CLASSIC_QDPROC_RECT));
	classic_qdprocs_enter(&cenv, port());
	rec = classic_qdprocs_native_record(REC_AT);
	CHECK("a port with procedures gets a native record, which its field names while the trap runs", rec != NULL && field() != REC_AT && field() != 0);
	CHECK("fields that hold the standard procedures name QuickDraw's own", rec && rec[CLASSIC_QDPROC_TEXT] == (void *)std_proc
		&& rec[CLASSIC_QDPROC_LINE] == (void *)std_proc && rec[CLASSIC_QDPROC_BITS] == (void *)std_proc && rec[CLASSIC_QDPROC_TXMEAS] == (void *)std_proc);
	CHECK("a NIL opcode procedure is the standard one", rec && rec[CLASSIC_QDPROC_OPCODE] == (void *)std_proc);
	CHECK("a field with the application's routine is a thunk", rec && rec[CLASSIC_QDPROC_RECT] != (void *)std_proc && rec[CLASSIC_QDPROC_RECT] != NULL);
	classic_qdprocs_leave();
	CHECK("after the trap the application's address is back", field() == REC_AT);

	/* nesting: a routine called back from QuickDraw makes traps of its own, which must not take the native record away */
	classic_qdprocs_enter(&cenv, port());
	{
		uint32_t native = field();

		classic_qdprocs_enter(&cenv, port());
		CHECK("a nested trap finds the native record in place", field() == native);
		classic_qdprocs_leave();
		CHECK("the end of the nested trap leaves it", field() == native);
	}
	classic_qdprocs_leave();
	CHECK("the end of the outermost trap puts the application's address back", field() == REC_AT);

	/* the port stays known: a trap that draws into it without it being current (DrawDialog) finds the record translated */
	classic_qdprocs_enter(&cenv, NULL);
	CHECK("a port seen with procedures is translated at every trap, current or not", field() != REC_AT);
	classic_qdprocs_leave();
	CHECK("... and given back", field() == REC_AT);

	/* the application stores NIL: the standard drawing again */
	classic_put32(port() + CLASSIC_GP_GRAFPROCS, 0);
	classic_qdprocs_enter(&cenv, port());
	CHECK("a NIL grafProcs stays NIL", field() == 0);
	classic_qdprocs_leave();
	classic_put32(port() + CLASSIC_GP_GRAFPROCS, REC_AT);

	/* each kind of procedure: the thunk runs the application's routine with the parameters its Pascal type has */
	for (k = 0; k < CLASSIC_QDPROC_COUNT; k++)
		classic_put32(procs + 4 * k, custom(k));
	classic_qdprocs_enter(&cenv, port());
	rec = classic_qdprocs_native_record(REC_AT);
	{
		struct pt p1 = { 1, 2 }, p2 = { 3, 4 }, nu = { 5, 6 }, de = { 7, 8 };

		eng.calls = 0;
		((fn_text)rec[CLASSIC_QDPROC_TEXT])(3, gm(0x63000), p1, p2);
		CHECK("StdText type: procInfo and parameters, the characters as a buffer of byteCount bytes", eng.proc == custom(CLASSIC_QDPROC_TEXT)
			&& eng.info == 0x3F80u && eng.args[0] == 3 && eng.args[1] == 0x63000u && eng.args[2] == 0x00010002u && eng.args[3] == 0x00030004u
			&& eng.nbufs == 1 && eng.bufs[0].arg == 1 && eng.bufs[0].size == 3 && eng.bufs[0].read_only);
		((fn_line)rec[CLASSIC_QDPROC_LINE])(p2);
		CHECK("StdLine type: the point is a long", eng.proc == custom(CLASSIC_QDPROC_LINE) && eng.info == 0xC0u && eng.args[0] == 0x00030004u);
		((fn_rect)rec[CLASSIC_QDPROC_RECT])(-1, gm(0x63100));
		CHECK("StdRect type: the verb and the rectangle, which is a read-only copy of 8 bytes", eng.proc == custom(CLASSIC_QDPROC_RECT)
			&& eng.info == 0x340u && eng.args[0] == 0xFFu && eng.args[1] == 0x63100u && eng.nbufs == 1 && eng.bufs[0].size == 8 && eng.bufs[0].read_only);
		((fn_rrect)rec[CLASSIC_QDPROC_RRECT])(2, gm(0x63100), 10, 12);
		CHECK("StdRRect type: the oval width and height follow", eng.proc == custom(CLASSIC_QDPROC_RRECT) && eng.info == 0x2B40u
			&& eng.args[0] == 2 && eng.args[2] == 10 && eng.args[3] == 12);
		((fn_rect)rec[CLASSIC_QDPROC_OVAL])(3, gm(0x63100));
		CHECK("StdOval type is the rectangle's", eng.proc == custom(CLASSIC_QDPROC_OVAL) && eng.info == 0x340u && eng.args[0] == 3);
		((fn_rrect)rec[CLASSIC_QDPROC_ARC])(1, gm(0x63100), 30, 90);
		CHECK("StdArc type: the start angle and the arc angle", eng.proc == custom(CLASSIC_QDPROC_ARC) && eng.info == 0x2B40u && eng.args[2] == 30
			&& eng.args[3] == 90);
		((fn_handle)rec[CLASSIC_QDPROC_POLY])(1, gm(0x63200));
		CHECK("StdPoly type: the polygon handle is passed as the address it has", eng.proc == custom(CLASSIC_QDPROC_POLY) && eng.info == 0x340u
			&& eng.args[1] == 0x63200u && eng.nbufs == 0);
		((fn_handle)rec[CLASSIC_QDPROC_RGN])(0, gm(0x63200));
		CHECK("StdRgn type: the region handle likewise", eng.proc == custom(CLASSIC_QDPROC_RGN) && eng.info == 0x340u && eng.args[1] == 0x63200u);
		((fn_bits)rec[CLASSIC_QDPROC_BITS])(gm(0x63300), gm(0x63400), gm(0x63410), 1, gm(0x63500));
		CHECK("StdBits type: the bit map (14 bytes) and the two rectangles are copies, the mask region is a handle", eng.proc == custom(CLASSIC_QDPROC_BITS)
			&& eng.info == 0xEFC0u && eng.args[3] == 1 && eng.args[4] == 0x63500u && eng.nbufs == 3 && eng.bufs[0].size == 14 && eng.bufs[1].size == 8
			&& eng.bufs[2].size == 8);
		classic_put16(gm(0x63300) + 4, 0x8000u | 64u);  /* rowBytes with the high bit: a PixMap */
		((fn_bits)rec[CLASSIC_QDPROC_BITS])(gm(0x63300), gm(0x63400), gm(0x63410), 1, gm(0x63500));
		CHECK("... and a PixMap source is copied whole (50 bytes): StdBits, to which the procedure passes it, reads all of it",
			eng.nbufs == 3 && eng.bufs[0].size == 50 && eng.bufs[0].read_only);
		classic_put16(gm(0x63300) + 4, 0xC000u);  /* the portBits of a CGrafPort: a BitMap's 14 bytes hold the PixMap's handle */
		((fn_bits)rec[CLASSIC_QDPROC_BITS])(gm(0x63300), gm(0x63400), gm(0x63410), 1, gm(0x63500));
		CHECK("... and a color port's portBits is the 14 bytes of a BitMap", eng.nbufs == 3 && eng.bufs[0].size == 14);
		classic_put16(gm(0x63300) + 4, 0);
		((fn_comment)rec[CLASSIC_QDPROC_COMMENT])(100, 4, gm(0x63600));
		CHECK("StdComment type: kind, size and the data handle", eng.proc == custom(CLASSIC_QDPROC_COMMENT) && eng.info == 0xE80u && eng.args[0] == 100
			&& eng.args[1] == 4 && eng.args[2] == 0x63600u);
		eng.result = 9;
		CHECK("StdTxMeas type: the width is the routine's result", ((fn_txmeas)rec[CLASSIC_QDPROC_TXMEAS])(2, gm(0x63000), &nu, &de, gm(0x63700)) == 9);
		CHECK("StdTxMeas type: procInfo of a function with five parameters, the text read-only and the scale and the font info written back",
			eng.proc == custom(CLASSIC_QDPROC_TXMEAS) && eng.info == 0xFFA0u && eng.nbufs == 4 && eng.bufs[0].read_only && !eng.bufs[1].read_only
			&& eng.bufs[1].size == 4 && eng.bufs[2].size == 4 && !eng.bufs[3].read_only && eng.bufs[3].size == 8);
		((fn_pic)rec[CLASSIC_QDPROC_GETPIC])(gm(0x63800), 6);
		CHECK("StdGetPic type: the data is a buffer the routine fills", eng.proc == custom(CLASSIC_QDPROC_GETPIC) && eng.info == 0x2C0u
			&& eng.nbufs == 1 && !eng.bufs[0].read_only && eng.bufs[0].size == 6);
		((fn_pic)rec[CLASSIC_QDPROC_PUTPIC])(gm(0x63800), 6);
		CHECK("StdPutPic type: the data is read-only", eng.proc == custom(CLASSIC_QDPROC_PUTPIC) && eng.info == 0x2C0u && eng.bufs[0].read_only);
		((fn_opcode)rec[CLASSIC_QDPROC_OPCODE])(gm(0x63100), gm(0x63110), 0x0C00, 0x02FF);
		CHECK("the opcode procedure of a CGrafPort: two rectangles, the opcode and the version", eng.proc == custom(CLASSIC_QDPROC_OPCODE)
			&& eng.info == 0x2BC0u && eng.args[2] == 0x0C00u && eng.args[3] == 0x02FFu && eng.nbufs == 2);
		CHECK("every one of the fourteen kinds called its own routine (the bits one three times)", eng.calls == 16);
	}
	classic_qdprocs_leave();

	/* a GrafPort has the thirteen of QDProcs: it has no opcode procedure, whatever follows the record */
	classic_put16(port() + CLASSIC_CGP_PORTVERSION, 0);
	classic_qdprocs_enter(&cenv, port());
	rec = classic_qdprocs_native_record(REC_AT);
	CHECK("a classic GrafPort: the opcode procedure is QuickDraw's own", rec && rec[CLASSIC_QDPROC_OPCODE] == (void *)std_proc
		&& rec[CLASSIC_QDPROC_PUTPIC] != (void *)std_proc);
	classic_qdprocs_leave();
	classic_put16(port() + CLASSIC_CGP_PORTVERSION, 0xC000);

	/* 24-bit addressing: the flag bits of a routine's address are not part of it */
	cenv.addr_mask = 0x00FFFFFFu;
	classic_put32(procs + 4 * CLASSIC_QDPROC_RECT, 0xA5200000u);
	classic_qdprocs_enter(&cenv, port());
	rec = classic_qdprocs_native_record(REC_AT);
	eng.proc = 0;
	((fn_rect)rec[CLASSIC_QDPROC_RECT])(0, gm(0x63100));
	CHECK("24-bit addressing: the routine runs at its address with the high byte cleared", eng.proc == 0x00200000u);
	classic_qdprocs_leave();
	cenv.addr_mask = 0;

	/* the grafProcs field of a port record the program left behind (a local variable, or a freed block) holds whatever the memory now holds:
	   one that is not the address of readable memory stands for no record, and is not read */
	cenv.read_guest = read_guest;
	{
		static int carbon;
		const uint32_t stray = 0x74696F6Eu;  /* text ("tion") where the field was */

		classic_SetStdCProcs(procs);
		classic_put32(procs + 4 * CLASSIC_QDPROC_TEXT, custom(CLASSIC_QDPROC_TEXT));
		classic_qdprocs_port(&cenv, &carbon, REC_AT, 1);
		CHECK("with the engine's read: a readable record still gives the port its procedures", set.port == &carbon && set.procs != NULL
			&& set.procs[CLASSIC_QDPROC_TEXT] != (void *)std_proc);
		classic_qdprocs_port(&cenv, &carbon, stray, 1);
		CHECK("a grafProcs that is not readable memory: the port draws with the standard procedures", set.port == &carbon && set.procs == NULL);
		classic_qdprocs_port(&cenv, &carbon, ARENA_SIZE - 8u, 1);
		CHECK("... and so does one whose record runs past the end of readable memory", set.procs == NULL);
		classic_put32(port() + CLASSIC_GP_GRAFPROCS, stray);
		classic_qdprocs_enter(&cenv, port());
		CHECK("the field of the current port is left as it was", field() == stray);
		classic_qdprocs_leave();
		CHECK("... and after the trap", field() == stray);
		classic_put32(port() + CLASSIC_GP_GRAFPROCS, REC_AT);
	}
	cenv.read_guest = NULL;

	/* a port that was disposed of is not touched */
	host.port_valid = NULL;
	printf("%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
