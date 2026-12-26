/* SPDX-License-Identifier: GPL-3.0-only */
/* The per-ABI argument readers of the flat marshaller (see hl_flat.h): the i386 stack, the x86_64 SysV registers
 * (guest pointers are 64-bit) and ppc r3-r10. */
#include "hl_flat.h"

static int i386_arg32(const struct hl_win *w, const void *f, unsigned i, uint32_t *out)
{
	uint64_t a[HL_MAX_ARGS];
	if (hl_read_i386(w, ((const struct hl_i386_frame *)f)->esp, i + 1, a)) return -1;
	*out = (uint32_t)a[i];
	return 0;
}

static int i386_arg_ptr(const struct hl_win *w, const void *f, unsigned i, uint64_t *out)
{
	uint32_t v;
	if (i386_arg32(w, f, i, &v)) return -1;
	*out = v;
	return 0;
}

static void i386_result(void *f, int32_t r) { ((struct hl_i386_frame *)f)->eax = (uint32_t)r; }

static int x64_get(const struct hl_win *w, const struct hl_x64_frame *f, unsigned i, uint64_t *out)
{
	const uint64_t r[HL_X64_REGS] = { f->rdi, f->rsi, f->rdx, f->r10, f->r8, f->r9 };
	if (i < HL_X64_REGS) { *out = r[i]; return 0; }
	uint64_t g = f->rsp + 8 * (i - HL_X64_REGS + 1);
	const uint8_t *s = g < f->rsp ? NULL : hl_g2h(w, g, 8, HL_ACC_R);
	if (!s) return -1;
	*out = 0;
	for (int k = 7; k >= 0; k--) *out = *out << 8 | s[k];
	return 0;
}

static int x64_arg32(const struct hl_win *w, const void *f, unsigned i, uint32_t *out)
{
	uint64_t v;
	if (x64_get(w, f, i, &v)) return -1;
	*out = (uint32_t)v;
	return 0;
}

static int x64_arg_ptr(const struct hl_win *w, const void *f, unsigned i, uint64_t *out)
{
	return x64_get(w, f, i, out);
}

static void x64_result(void *f, int32_t r) { ((struct hl_x64_frame *)f)->rax = (uint32_t)r; }

static int ppc_arg32(const struct hl_win *w, const void *f, unsigned i, uint32_t *out)
{
	(void)w;
	*out = ((const struct hl_ppc_frame *)f)->r[3 + i];
	return 0;
}

static int ppc_arg_ptr(const struct hl_win *w, const void *f, unsigned i, uint64_t *out)
{
	uint32_t v;
	ppc_arg32(w, f, i, &v);
	*out = v;
	return 0;
}

static void ppc_result(void *f, int32_t r) { ((struct hl_ppc_frame *)f)->r[3] = (uint32_t)r; }

const struct hl_abi_ops hl_abi_i386 = { EMU_HL_ABI_I386, i386_arg32, i386_arg_ptr, i386_result };
const struct hl_abi_ops hl_abi_x86_64 = { EMU_HL_ABI_X86_64, x64_arg32, x64_arg_ptr, x64_result };
const struct hl_abi_ops hl_abi_ppc32 = { EMU_HL_ABI_PPC32, ppc_arg32, ppc_arg_ptr, ppc_result };

int32_t hl_dispatch(const struct hl_bound *b, void *fn, const struct hl_win *w, const struct hl_abi_ops *ops,
	void *frame)
{
	uint64_t a[HL_MAX_ARGS] = { 0 };
	int32_t rc = HL_E_FAULT;
	if (b->abi != ops->abi) goto out;
	for (unsigned i = 0; i < b->nargs; i++) {
		uint32_t v32;
		if (b->p[i].kind == HL_P_INT_S || b->p[i].kind == HL_P_INT_U) {
			if (ops->read_arg32(w, frame, i, &v32)) goto out;
			a[i] = v32;
		} else if (ops->read_arg_ptr(w, frame, i, &a[i]))
			goto out;
	}
	rc = hl_call(b, fn, w, a);
out:
	ops->set_result(frame, rc);
	return rc;
}
