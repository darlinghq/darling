/* SPDX-License-Identifier: GPL-3.0-only */
/* Host-only unit driver of hl_bind: one inline table case for every reason bind refuses a function, and the shape
 * bind gives the functions it accepts. Build and run: see hl_flat_test.c (this one needs no provider or argument). */
#include "../../../../src/startup/mldr/macos/hostlib/hl_flat.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

extern const struct emu_hl_library emu_hl_lib_trivial;

static int checks, bad;
#define CHECK(c) do { checks++; if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static struct emu_hl_type types[128];
static struct emu_hl_field fields[32];
static uint16_t params[160];
static struct emu_hl_ann anns[64];
static struct emu_hl_func funcs[64];
static char strings[2048] = "";
static size_t nt, nf, np, na, nfn, ns = 1;
static const char *want[64];

static unsigned T(unsigned kind, unsigned flags, unsigned ref, unsigned first, unsigned count, unsigned sz)
{
	types[nt] = (struct emu_hl_type){ kind, (uint8_t)flags, (uint16_t)ref, first, count, { sz, sz, sz }, { 4, 4, 4 }, 0 };
	return (unsigned)nt++;
}
static unsigned P(unsigned ref, unsigned flags) { return T(EMU_HL_POINTER, flags, ref, 0, 0, 4); }
static void FLD(unsigned type, unsigned bits, unsigned ann, unsigned off386, unsigned off64)
{
	fields[nf++] = (struct emu_hl_field){ (uint16_t)type, (uint8_t)bits, (uint8_t)ann, 0, { off386, off64, off386 }, 0 };
}
/* A function named name with result res and n parameters; anns follow with A(); why is a piece of the refusal. */
static void F(const char *name, unsigned res, unsigned fflags, const char *why, unsigned n, ...)
{
	va_list ap;
	va_start(ap, n);
	unsigned first = (unsigned)np;
	for (unsigned i = 0; i < n; i++) params[np++] = (uint16_t)va_arg(ap, unsigned);
	va_end(ap);
	unsigned ft = T(EMU_HL_FUNCTION, fflags, res, first, n, 0);
	funcs[nfn] = (struct emu_hl_func){ (uint32_t)ns, (uint16_t)ft, (uint16_t)na, 0 };
	want[nfn++] = why;
	ns += (size_t)snprintf(strings + ns, sizeof strings - ns, "%s", name) + 1;
}
static void A(unsigned arg, unsigned kind, unsigned value)
{
	anns[na++] = (struct emu_hl_ann){ (uint8_t)arg, (uint8_t)kind, value };
	funcs[nfn - 1].ann_count++;
}

int main(void)
{
	T(EMU_HL_SINT, 0, 0, 0, 0, 4);
	unsigned I = 0, U = T(EMU_HL_UINT, 0, 0, 0, 0, 4), L = T(EMU_HL_SINT, 0, 0, 0, 0, 8);
	unsigned FL = T(EMU_HL_FLOAT, 0, 0, 0, 0, 4);
	unsigned C = T(EMU_HL_SINT, EMU_HL_F_CHAR, 0, 0, 0, 1), V = T(EMU_HL_VOID, 0, 0, 0, 0, 0);
	unsigned S2 = T(EMU_HL_SINT, 0, 0, 0, 0, 2), S3 = T(EMU_HL_UINT, 0, 0, 0, 0, 3);
	unsigned PC = P(C, 0), PCC = P(C, EMU_HL_F_CONST), PV = P(V, 0), PVC = P(V, EMU_HL_F_CONST), PI = P(I, 0);
	unsigned FN = T(EMU_HL_FUNCTION, 0, V, 0, 0, 0), PFN = P(FN, 0), PPI = P(PI, 0);
	/* structs: each has one flaw (and a good int field first) */
	unsigned sbits = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 4); FLD(I, 3, 0, 0, 0);
	unsigned sann = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 4); FLD(I, 0, EMU_HL_FA_STRING, 0, 0);
	unsigned soff = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 2, 8); FLD(I, 0, 0, 0, 0); FLD(I, 0, 0, 32, 64);
	unsigned s8 = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 8); FLD(L, 0, 0, 0, 0);
	unsigned sptr = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 4); FLD(PI, 0, 0, 0, 0);
	unsigned s3 = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 4); FLD(S3, 0, 0, 0, 0);
	unsigned sbig = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 70000); FLD(I, 0, 0, 0, 0);
	unsigned ssz = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 8); FLD(I, 0, 0, 0, 0);
	types[ssz].size[EMU_HL_ABI_X86_64] = 12;
	unsigned ARR = T(EMU_HL_ARRAY, 0, S2, 0, 2, 4);
	unsigned sarr = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 4); FLD(ARR, 0, 0, 0, 0);
	/* arrays in a struct: only bytes and 32-bit integers, of a known length */
	unsigned A8 = T(EMU_HL_ARRAY, 0, L, 0, 2, 16), AA = T(EMU_HL_ARRAY, 0, ARR, 0, 2, 8), A0 = T(EMU_HL_ARRAY, 0, I, 0, 0, 0);
	unsigned AC0 = T(EMU_HL_ARRAY, 0, C, 0, 0, 0), A3 = T(EMU_HL_ARRAY, 0, S3, 0, 2, 6);
	unsigned sa8 = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 16); FLD(A8, 0, 0, 0, 0);
	unsigned saa = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 8); FLD(AA, 0, 0, 0, 0);
	unsigned sa0 = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 4); FLD(A0, 0, 0, 0, 0);
	unsigned sac0 = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 4); FLD(AC0, 0, 0, 0, 0);
	unsigned sa3 = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 6); FLD(A3, 0, 0, 0, 0);
	unsigned AI = T(EMU_HL_ARRAY, 0, I, 0, 3, 12), AU = T(EMU_HL_ARRAY, 0, U, 0, 2, 8), AB = T(EMU_HL_ARRAY, 0, C, 0, 4, 4);
	unsigned sai = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 3, 24); FLD(AI, 0, 0, 0, 0); FLD(AU, 0, 0, 96, 96); FLD(AB, 0, 0, 160, 160);
	unsigned sempty = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 0, 0);
	unsigned s257 = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 1, 257); FLD(I, 0, 0, 0, 0);
	unsigned sok = T(EMU_HL_STRUCT, 0, 0, (unsigned)nf, 2, 8); FLD(I, 0, 0, 0, 0); FLD(S2, 0, 0, 32, 32);

	/* refused: the reason is a piece of the message */
	F("r_notfn", I, 0, "not a function", 0);
	types[funcs[0].type].kind = EMU_HL_SINT;
	F("r_variadic", I, EMU_HL_F_VARIADIC, "variadic", 0);
	F("r_res64", L, 0, "result is not", 0);
	F("r_nine", I, 0, "more than 8", 9, I, I, I, I, I, I, I, I, I);
	F("r_ann", I, 0, "annotation the bridge", 1, PC); A(1, EMU_HL_A_KEEP, 0);
	F("r_float", I, 0, "float argument", 1, FL);
	F("r_arg64", I, 0, "argument is not", 1, L);
	F("r_fnptr", I, 0, "function pointer", 1, PFN);
	F("r_product", I, 0, "product of counts", 3, PV, U, U); A(1, EMU_HL_A_COUNT_ARG, 2); A(1, EMU_HL_A_COUNT_ARG, 3);
	F("r_strnc", I, 0, "string must be", 1, PC); A(1, EMU_HL_A_STRING, 0);
	F("r_strout", I, 0, "string must be", 1, PCC); A(1, EMU_HL_A_STRING, 0); A(1, EMU_HL_A_OUT, 0);
	F("r_strvoid", I, 0, "string must be", 1, PVC); A(1, EMU_HL_A_STRING, 0);
	F("r_strin", I, 0, "string must be", 1, PC); A(1, EMU_HL_A_IN, 0); A(1, EMU_HL_A_STRING, 0);
	F("r_str2", I, 0, "more than one string", 2, PCC, PCC); A(1, EMU_HL_A_STRING, 0); A(2, EMU_HL_A_STRING, 0);
	F("r_nolen", I, 0, "without a uint32 length", 1, PC);
	F("r_selflen", I, 0, "without a uint32 length", 2, PC, U); A(1, EMU_HL_A_COUNT_ARG, 1);
	F("r_len0", I, 0, "without a uint32 length", 2, PC, U); A(1, EMU_HL_A_COUNT_ARG, 0);
	F("r_lenfar", I, 0, "without a uint32 length", 2, PC, U); A(1, EMU_HL_A_COUNT_ARG, 3);
	F("r_lensint", I, 0, "without a uint32 length", 2, PC, I); A(1, EMU_HL_A_COUNT_ARG, 2);
	F("r_intarr", I, 0, "integer array", 2, PI, U); A(1, EMU_HL_A_COUNT_ARG, 2);
	F("r_structarr", I, 0, "input only", 2, P(sok, 0), U); A(1, EMU_HL_A_COUNT_ARG, 2);
	F("r_sout", I, 0, "input only", 2, P(sok, EMU_HL_F_CONST), U); A(1, EMU_HL_A_COUNT_ARG, 2); A(1, EMU_HL_A_OUT, 0);
	F("r_sinout", I, 0, "input only", 2, P(sok, 0), U); A(1, EMU_HL_A_COUNT_ARG, 2); A(1, EMU_HL_A_INOUT, 0);
	F("r_sempty", I, 0, "empty structs", 2, P(sempty, EMU_HL_F_CONST), U); A(1, EMU_HL_A_COUNT_ARG, 2);
	F("r_s257", I, 0, "over 256 bytes", 2, P(s257, EMU_HL_F_CONST), U); A(1, EMU_HL_A_COUNT_ARG, 2);
	F("r_scnt0", I, 0, "count argument", 2, P(sok, EMU_HL_F_CONST), U); A(1, EMU_HL_A_COUNT_ARG, 0);
	F("r_scntfar", I, 0, "count argument", 2, P(sok, EMU_HL_F_CONST), U); A(1, EMU_HL_A_COUNT_ARG, 3);
	/* the argument just past the last is a valid uint32 here (the next function's first): still refused */
	F("r_scntpast", I, 0, "count argument", 2, P(sok, EMU_HL_F_CONST), U); A(1, EMU_HL_A_COUNT_ARG, 3);
	F("r_ufirst", I, 0, "argument is not", 2, U, L);
	F("r_scntsint", I, 0, "count argument", 2, P(sok, EMU_HL_F_CONST), I); A(1, EMU_HL_A_COUNT_ARG, 2);
	F("r_sbufs", I, 0, "4 copied", 6, P(sok, EMU_HL_F_CONST), U, PI, PI, PI, PI); A(1, EMU_HL_A_COUNT_ARG, 2); A(3, EMU_HL_A_OUT, 0); A(4, EMU_HL_A_OUT, 0); A(5, EMU_HL_A_OUT, 0); A(6, EMU_HL_A_OUT, 0);
	F("r_bits", I, 0, "bitfield", 1, P(sbits, 0));
	F("r_fann", I, 0, "bitfield or annotated", 1, P(sann, 0));
	F("r_offs", I, 0, "offset differs", 1, P(soff, 0));
	F("r_size", I, 0, "struct size differs", 1, P(ssz, 0));
	F("r_f8", I, 0, "8-byte field", 1, P(s8, 0));
	F("r_arr16", I, 0, "array element is not", 1, P(sarr, 0));
	F("r_arr8", I, 0, "array element is not", 1, P(sa8, 0));
	F("r_arr3", I, 0, "array element is not", 1, P(sa3, 0));
	F("r_arrarr", I, 0, "array element is not", 1, P(saa, 0));
	F("r_arr0", I, 0, "unknown length", 1, P(sa0, 0));
	F("r_arrc0", I, 0, "unknown length", 1, P(sac0, 0));
	F("r_fptr", I, 0, "not an integer", 1, P(sptr, 0));
	F("r_f3", I, 0, "1, 2 or 4", 1, P(s3, 0));
	F("r_big", I, 0, "too large", 1, P(sbig, 0));
	F("r_pp", I, 0, "not flat", 1, PPI);
	size_t nrefused = nfn;
	/* accepted */
	F("a_void_in", I, 0, 0, 2, PVC, U); A(1, EMU_HL_A_COUNT_ARG, 2);
	F("a_void_out", I, 0, 0, 2, PV, U); A(1, EMU_HL_A_COUNT_ARG, 2); A(1, EMU_HL_A_OUT, 0);
	F("a_void_rw", I, 0, 0, 2, PV, U); A(1, EMU_HL_A_COUNT_ARG, 2);
	F("a_str", I, 0, 0, 1, PCC); A(1, EMU_HL_A_STRING, 0);
	F("a_ints", U, 0, 0, 3, I, U, PI); A(3, EMU_HL_A_OUT, 0);
	F("a_rec", I, 0, 0, 1, P(sok, 0));
	F("a_recarr", I, 0, 0, 1, P(sai, 0));
	F("a_recs", I, 0, 0, 2, P(sok, EMU_HL_F_CONST), U); A(1, EMU_HL_A_COUNT_ARG, 2);
	F("a_recs4", I, 0, 0, 5, P(sok, EMU_HL_F_CONST), U, PI, PI, PI); A(1, EMU_HL_A_COUNT_ARG, 2); A(3, EMU_HL_A_OUT, 0); A(4, EMU_HL_A_OUT, 0); A(5, EMU_HL_A_OUT, 0);

	const struct emu_hl_library lib = { .name = "bad", .soname = "bad", .strings = strings, .types = types, .ntypes = nt,
		.fields = fields, .params = params, .anns = anns, .funcs = funcs, .nfuncs = nfn };
	for (size_t i = 0; i < nrefused; i++) {
		struct hl_bound b;
		char err[160] = "";
		const char *n = emu_hl_name(&lib, funcs[i].name);
		CHECK(hl_bind(&lib, i, EMU_HL_ABI_I386, &b, err, sizeof err) == -1);
		CHECK(!strncmp(err, n, strlen(n)) && err[strlen(n)] == ':' && strstr(err, want[i]));
		if (strstr(err, want[i]) == NULL) printf("  %s: got \"%s\", wanted \"%s\"\n", n, err, want[i]);
	}
	struct hl_bound b;
	char err[160];
	CHECK(hl_bind(&lib, 0, -1, &b, err, sizeof err) == -1 && strstr(err, "ABI"));
	CHECK(hl_bind(&lib, nrefused, EMU_HL_ABI_COUNT, &b, err, sizeof err) == -1);
	CHECK(hl_bind(&lib, nrefused, EMU_HL_ABI_X86_64, &b, err, sizeof err) == 0);
	const struct { unsigned i, n; struct hl_param p[3]; } ok[] = {
		{ 0, 2, { { HL_P_BUF, HL_ACC_R, 1, 0 }, { HL_P_INT_U, 0, 0, 0 } } },
		{ 1, 2, { { HL_P_BUF, HL_ACC_W, 1, 0 }, { HL_P_INT_U, 0, 0, 0 } } },
		{ 2, 2, { { HL_P_BUF, HL_ACC_R | HL_ACC_W, 1, 0 }, { HL_P_INT_U, 0, 0, 0 } } },
		{ 3, 1, { { HL_P_STR, HL_ACC_R, 0, 0 } } },
		{ 4, 3, { { HL_P_INT_S, 0, 0, 0 }, { HL_P_INT_U, 0, 0, 0 }, { HL_P_ONE, HL_ACC_W, 0, 4 } } },
		{ 5, 1, { { HL_P_REC, HL_ACC_R | HL_ACC_W, 0, 8 } } },
		{ 6, 1, { { HL_P_REC, HL_ACC_R | HL_ACC_W, 0, 24 } } },
		{ 7, 2, { { HL_P_RECS, HL_ACC_R, 1, 8 }, { HL_P_INT_U, 0, 0, 0 } } },
	};
	for (size_t k = 0; k < sizeof ok / sizeof *ok; k++) {
		CHECK(hl_bind(&lib, nrefused + ok[k].i, EMU_HL_ABI_I386, &b, err, sizeof err) == 0 && b.nargs == ok[k].n);
		for (unsigned j = 0; j < ok[k].n; j++) {
			const struct hl_param *e = &ok[k].p[j];
			CHECK(b.p[j].kind == e->kind && b.p[j].acc == e->acc && b.p[j].len_arg == e->len_arg && b.p[j].size == e->size);
		}
	}
	for (int abi = 0; abi < 3; abi++) /* a struct with arrays, and a counted array, bind on every guest ABI */
		CHECK(hl_bind(&lib, nrefused + 6, abi, &b, err, sizeof err) == 0 && hl_bind(&lib, nrefused + 7, abi, &b, err, sizeof err) == 0
			&& hl_bind(&lib, nrefused + 8, abi, &b, err, sizeof err) == 0); /* the array is the fourth copy: allowed */
	/* the trivial provider's functions: the shape of the ones with a length, a string, a struct and out values */
	const struct { const char *n; unsigned j; struct hl_param p; } tv[] = {
		{ "th_sum", 0, { HL_P_BUF, HL_ACC_R, 1, 0 } }, { "th_sum", 2, { HL_P_ONE, HL_ACC_W, 0, 4 } },
		{ "th_ring_read", 1, { HL_P_BUF, HL_ACC_W, 2, 0 } }, { "th_ring_write", 1, { HL_P_BUF, HL_ACC_R, 2, 0 } },
		{ "th_fill", 0, { HL_P_REC, HL_ACC_W, 0, 16 } }, { "th_scale", 0, { HL_P_REC, HL_ACC_R | HL_ACC_W, 0, 16 } },
		{ "th_scale", 1, { HL_P_INT_S, 0, 0, 0 } }, { "th_strlen", 0, { HL_P_STR, HL_ACC_R, 0, 0 } },
		{ "th_add", 2, { HL_P_ONE, HL_ACC_W, 0, 4 } }, { "th_open", 0, { HL_P_INT_S, 0, 0, 0 } },
		{ "th_wait", 1, { HL_P_INT_U, 0, 0, 0 } }, { "th_planes", 0, { HL_P_REC, HL_ACC_R | HL_ACC_W, 0, 28 } },
		{ "th_rects", 0, { HL_P_RECS, HL_ACC_R, 1, 16 } },
	};
	for (size_t k = 0; k < sizeof tv / sizeof *tv; k++) {
		int fi = hl_find(&emu_hl_lib_trivial, tv[k].n);
		CHECK(fi >= 0 && hl_bind(&emu_hl_lib_trivial, (size_t)fi, EMU_HL_ABI_I386, &b, err, sizeof err) == 0);
		CHECK(b.p[tv[k].j].kind == tv[k].p.kind && b.p[tv[k].j].acc == tv[k].p.acc
			&& b.p[tv[k].j].len_arg == tv[k].p.len_arg && b.p[tv[k].j].size == tv[k].p.size);
	}
	for (size_t i = 0; i < emu_hl_lib_trivial.nfuncs; i++)
		for (int abi = 0; abi < 3; abi++)
			CHECK(hl_bind(&emu_hl_lib_trivial, i, abi, &b, err, sizeof err) == 0);
	printf("hl_flat_bind_test: %d checks, %d failed\n", checks, bad);
	return bad != 0;
}
